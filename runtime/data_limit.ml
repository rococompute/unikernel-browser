(* Linux RLIMIT_DATA charges the heap and private writable, non-executable
   mappings. Keep uncharged private ranges too: mprotect can turn them into
   data mappings without another mmap. File-backed MAP_PRIVATE counts. *)
module Browser_data = struct
  let ret = Lwt.return
  module Members = Browser_userns.Members
  type span = { lo:int; hi:int; charged:bool; readonly:bool; stack_guard:bool }
  type view = { start:int; stop:int; backing:int; writable:bool }
  (* Forks share this sorted array. Updates allocate a new array, so a child
     retains its snapshot. Overlapping ELF ranges require a linear lookup. *)
  type spans = { items:span array; disjoint:bool; charged_bytes:int }
  let contribution s = if s.charged then s.hi - s.lo else 0

  let of_list list =
    let items = Array.of_list list in
    Array.stable_sort (fun a b -> Int.compare a.lo b.lo) items;
    let previous_end = ref min_int in
    let disjoint = Array.for_all (fun s ->
      let separated = !previous_end <= s.lo && s.lo < s.hi in
      previous_end := s.hi;
      separated) items in
    let charged_bytes = Array.fold_left (fun total s -> total + contribution s) 0 items in
    {items; disjoint; charged_bytes}

  let lower_bound items pred =
    let rec search lo hi =
      if lo = hi then lo else
        let mid = lo + (hi - lo) / 2 in
        if pred items.(mid) then search lo mid else search (mid + 1) hi in
    search 0 (Array.length items)

  let splice spans first last replacement =
    let n = Array.length replacement and items = spans.items in
    let old_len = Array.length items in
    let length = old_len - (last - first) + n in
    let out = if length = 0 then [||] else
      Array.make length (if n > 0 then replacement.(0) else items.(0)) in
    Array.blit items 0 out 0 first;
    Array.blit replacement 0 out first n;
    Array.blit items last out (first + n) (old_len - last);
    let total = ref spans.charged_bytes in
    for i = first to last - 1 do
      total := !total - contribution items.(i)
    done;
    Array.iter (fun s -> total := !total + contribution s) replacement;
    {items=out; disjoint=spans.disjoint; charged_bytes= !total}

  let add_span s spans =
    let items = spans.items in
    let i = lower_bound items (fun r -> r.lo >= s.lo) in
    let disjoint = spans.disjoint && s.lo < s.hi &&
      (i = 0 || items.(i - 1).hi <= s.lo) &&
      (i = Array.length items || s.hi <= items.(i).lo) in
    { (splice spans i i [|s|]) with disjoint }

  let matches spans addr pred =
    if spans.disjoint then
      let i = lower_bound spans.items (fun s -> s.hi > addr) in
      i < Array.length spans.items && spans.items.(i).lo <= addr && pred spans.items.(i)
    else Array.exists (fun s -> s.lo <= addr && addr < s.hi && pred s) spans.items

  type vm = { mutable views:view list; mutable spans:spans;
              lock:Lwt_mutex.t }
  type limits = { mutable soft:int64; mutable hard:int64; mutable vm:vm }
  let new_vm ?(views=[]) spans = {views; spans; lock=Lwt_mutex.create ()}
  let table = Members.create 16
  let get p = match Members.find_opt table p with
    | Some state -> state
    | None ->
      let state = {soft=Int64.minus_one; hard=Int64.minus_one; vm=new_vm (of_list [])} in
      Members.add table p state; state
  let sharing = Lwt.new_key ()
  let child ?parent () =
    let p = new_proc ?parent () in
    Option.iter (fun owner ->
      let state = get owner in
      let shared = match Lwt.get sharing with Some creator -> creator == owner | None -> false in
      Members.replace table p {state with vm=(if shared then state.vm else new_vm ~views:state.vm.views state.vm.spans)}) parent;
    p

  let down n = n land (lnot 4095)
  let up = Mem.round_up
  let checked_end lo length =
    if lo < 0 || length <= 0 || length > max_int - lo - 4095 then raise (Vfs.Err 22);
    lo + up length
  let charged prot = prot land 6 = 2
  let cut spans lo hi middle =
    let replace s =
      let l = max s.lo lo and h = min s.hi hi in
      (if s.lo < l then [{s with hi=l}] else []) @ middle {s with lo=l; hi=h} @
      (if h < s.hi then [{s with lo=h}] else []) in
    if spans.disjoint then begin
      let start = lower_bound spans.items (fun s -> s.hi > lo) in
      let stop = lower_bound spans.items (fun s -> s.lo >= hi) in
      if stop <= start then spans else
      let parts = ref [] in
      for i = stop - 1 downto start do
        parts := replace spans.items.(i) @ !parts
      done;
      splice spans start stop (Array.of_list !parts)
    end else
      of_list (Array.fold_right (fun s rest ->
        if s.lo < hi && lo < s.hi then replace s @ rest else s::rest) spans.items [])
  let remove spans lo hi = cut spans lo hi (fun _ -> [])
  let writable p addr = matches (get p).vm.spans addr (fun s -> s.charged)
  let readonly p addr = matches (get p).vm.spans addr (fun s -> s.readonly)
  let stack_guard p addr = matches (get p).vm.spans addr (fun s -> s.stack_guard)
  let heap p = let s = p.process_state in max 0 (up s.Process.proc_brk - s.Process.proc_brk_lo)
  let fits state used delta =
    delta <= 0 || Int64.unsigned_compare (Int64.add (Int64.of_int used) (Int64.of_int delta)) state.soft <= 0

  external map_shared_page : int -> int -> int -> bool -> bool = "browser_map_shared_page"

  let view_page p addr =
    if addr < Guest.high_base then None else
    match Members.find_opt table p with None -> None | Some state ->
    match List.find_opt (fun v -> addr >= v.start && addr < v.stop) state.vm.views with
    | None -> None
    | Some v ->
      let page = down addr in
      let frame = v.backing + page-v.start in
      if not (map_shared_page p.process_state.Process.proc_space page frame v.writable)
      then raise Guest.Fault;
      Some frame

  let () = Kernel_shared_maps.file_page := view_page

  let reserve_high p length =
    let high = ensure_hvm p in
    let ranges = high.high_state.Memory.space_resv in
    let next = up high.high_state.Memory.space_next_va in
    let stop = checked_end next length in
    let start =
      if List.exists (fun (lo,size) -> lo < stop && next < lo+size) ranges then
        List.fold_left (fun pos (lo,size) ->
          if lo < checked_end pos length && pos < lo + size then lo + size else pos)
          next (List.sort compare ranges)
      else next in
    let stop = checked_end start length in
    if stop > Guest.high_top then raise (Vfs.Err 12);
    high.high_state <- Memory.space_with_resv high.high_state ((start,stop-start)::ranges);
    high.high_state <- Memory.space_with_next_va high.high_state stop;
    start

  let file_view p backing length writable =
    let start = reserve_high p length in
    let stop = checked_end start length and vm = (get p).vm in
    vm.views <- {start;stop;backing;writable}::vm.views;
    start

  let remove_views p lo hi =
    let vm = (get p).vm in
    vm.views <- List.concat_map (fun v ->
      if v.stop <= lo || v.start >= hi then [v] else begin
        let first = max lo v.start and last = min hi v.stop in
        for n = 0 to (last-first)/4096-1 do
          Guest.space_unmap p.process_state.Process.proc_space (first+4096*n)
        done;
        (if first > v.start then [{v with stop=first}] else []) @
        (if last < v.stop then [{v with start=last; backing=v.backing+last-v.start}] else [])
      end) vm.views

  let read_limits ptr =
    let raw = Bytes.of_string (Guest.peek ptr 16) in
    Bytes.get_int64_le raw 0, Bytes.get_int64_le raw 8
  let limit_call th nr =
    let a = reg th in
    if nr = 261 && a 0 <> 0 && a 0 <> (Browser_userns.ids th.proc).local then ret (-1)
    else let input = if nr = 261 then a 2 else if nr = 164 then a 1 else 0
    and output = if nr = 261 then a 3 else if nr = 163 then a 1 else 0 in
    let state = get th.proc in
    if nr <> 261 && a 1 = 0 then ret (-14) else
    let soft,hard = if input = 0 then state.soft,state.hard else read_limits input in
    if Int64.unsigned_compare soft hard > 0 then ret (-22)
    else if Int64.unsigned_compare hard state.hard > 0 then ret (-1)
    else begin
      if output <> 0 then begin
        let raw = Bytes.create 16 in
        Bytes.set_int64_le raw 0 state.soft; Bytes.set_int64_le raw 8 state.hard;
        Guest.poke output (Bytes.to_string raw)
      end;
      state.soft <- soft; state.hard <- hard; ret 0
    end

  let elf_ranges bias headers =
    List.filter_map (fun (h:Elf.phdr) ->
      if h.typ <> 1 || h.memsz = 0 then None else
      let start = bias+h.vaddr in
      Some {lo=down start; hi=up (start+h.memsz); charged=h.flags land 3 = 2; readonly=false; stack_guard=false}) headers

  external exec_disk : int -> int -> int -> int -> bool -> bool = "browser_exec_disk"

  let large_segment flags (h:Elf.phdr) =
    h.typ = 1 && h.flags = flags && h.filesz > 32 * 1024 * 1024
  let install_segment ~deferred ?previous p node bias (headers:Elf.phdr list) (h:Elf.phdr) =
    let valid_segment (h:Elf.phdr) =
      bias >= 0 && bias <= !Mem.hi && h.vaddr >= 0 && h.vaddr <= !Mem.hi - bias &&
      h.memsz >= 0 && h.memsz <= !Mem.hi - bias - h.vaddr in
    match node.Vfs.kind with
    | Vfs.File {data=Vfs.Disk {off; size}} when valid_segment h &&
        off >= 0 && size >= h.filesz && off <= max_int - size && h.off >= 0 &&
        h.off <= size - h.filesz && h.memsz >= h.filesz ->
      let base = bias + h.vaddr in
      let lo = up base and hi = down (base + h.filesz) in
      let conflicts (other:Elf.phdr) = other != h && other.typ = 1 && other.memsz <> 0 &&
        (not (valid_segment other) ||
         (bias + other.vaddr < hi && bias + other.vaddr + other.memsz > lo)) in
      if lo >= Mem.lo && lo < hi && not (List.exists conflicts headers) then begin
        ignore (ensure_hvm p);
        let state = p.process_state in
        match state.Process.proc_gspace with
        | Some g when g.Guest.lo = g.hi &&
            (g.cow_lo = g.cow_hi || previous = Some (g.cow_lo,g.cow_hi)) &&
            exec_disk state.proc_space lo hi (off + h.off + (lo - base)) deferred ->
          if !trace then Logs.info (fun m -> m "disk-backed ELF %s: %d full pages"
            (if h.flags = 5 then "text" else "rodata") ((hi-lo)/4096));
          (* Guest translation has one CoW window. Inside the gap between
             the two segments, preserve the original identity translation. *)
          let cow_lo,cow_hi,page = match previous with
            | None -> lo,hi,g.page
            | Some (a,b) ->
              let gap_lo,gap_hi = if b <= lo then b,lo else hi,a in
              let page addr = if gap_lo <= addr && addr < gap_hi then down addr else g.page addr in
              min a lo,max b hi,page in
          p.process_state <- Process.with_gspace state (Some {g with Guest.cow_lo; cow_hi; page});
          Some (lo, hi)
        | _ -> None
      end else None
    | _ -> None

  external inherit_text : int -> int -> bool = "browser_inherit_text"

  let discard_fork child =
    (* The clone factory has copied descriptors and allocated an address
       space, but has not scheduled the child or published a vfork waiter. *)
    drop_space child;
    let state = child.process_state in
    Hashtbl.iter (fun _ fd -> obj_close fd.obj) state.Process.proc_fds;
    Hashtbl.clear state.proc_fds;
    Hashtbl.remove procs state.proc_pid;
    raise (Vfs.Err 12)

  let copy_space ~parent child =
    if not (make_cow_child ~parent child) then false
    else if inherit_text parent.process_state.Process.proc_space child.process_state.Process.proc_space
    then begin
      let state = child.process_state in
      Option.iter (fun high ->
        Hashtbl.replace Guest_abi_bindings.Guest_abi_native.fork_ranges
          state.Process.proc_space high.high_state.Memory.space_resv) state.Process.proc_hvm;
      true
    end else discard_fork child

  let providers loader lookup stack claim =
    let load,setup = Kernel_exec_elf.providers loader lookup stack claim in
    let load p node = Lwt.bind (Elf.parse node) (fun (etype,entry,_,_,headers) ->
      let attempted = ref false in
      (* The segment reader receives file offsets, not a program header.
         Require an unambiguous match before using its virtual address. *)
      let eligible flags =
        List.find_opt (fun h -> large_segment flags h && not (List.exists (fun (other:Elf.phdr) ->
            other != h && other.typ = 1 && other.off = h.off && other.filesz = h.filesz) headers)) headers in
      let candidates = ref (if etype = 3 then List.filter_map eligible [4;5] else []) in
      let previous = ref None in
      let fresh_image bias = match !previous with
        | Some (first_bias,_) -> bias = first_bias
        | None -> p.process_state.Process.proc_space = 0 && p.process_state.proc_hvm = None in
      let read file off addr len =
        let ordinary () = Vfs.pread_guest file off addr len in
        match List.find_opt (fun (h:Elf.phdr) -> off = h.off && len = h.filesz) !candidates with
        | Some h when file == node && addr >= h.vaddr && Guest.current_space () = None &&
            fresh_image (addr-h.vaddr) ->
          attempted := true;
          candidates := List.filter ((!=) h) !candidates;
          (match install_segment ~deferred:true ?previous:(Option.map snd !previous)
                   p node (addr-h.vaddr) headers h with
           | None -> ordinary ()
           | Some (lo,hi) ->
             previous := Some (addr-h.vaddr, (lo,hi));
             Lwt.bind (Vfs.pread_guest file off addr (lo-addr)) (fun head ->
               Lwt.map (fun tail -> head + hi-lo + tail)
                 (Vfs.pread_guest file (off+hi-addr) hi (addr+len-hi))))
        | _ -> ordinary () in
      let load_image () = Lwt.with_value Elf.segment_reader (Some read) (fun () -> load p node) in
      let failed exn =
        (* An invalid interpreter can fail after the main segment was read.
           Only the early path creates a root in this previously empty space. *)
        if !attempted then drop_space p;
        Lwt.fail exn in
      Lwt.bind (Lwt.catch load_image failed) (fun image ->
        let main = elf_ranges (image.Elf.prog_entry-entry) headers in
        let interp = List.find_opt (fun (h:Elf.phdr) -> h.typ = 3) headers in
        let ranges = match interp with
          | None -> Lwt.return []
          | Some h ->
            Lwt.bind (Elf.head node (h.off+h.filesz)) (fun raw ->
              let name = String.sub raw h.off (h.filesz-1) in
              match Vfs.lookup ~cwd:"/" name with
              | None -> Lwt.fail (Vfs.Err 2)
              | Some n -> Lwt.map (fun (_,_,_,_,ph) -> elf_ranges image.Elf.interp_base ph) (Elf.parse n)) in
        Lwt.map (fun other -> (get p).vm <- new_vm (of_list (main @ other));
          if !previous = None then Option.iter (fun h ->
            ignore (install_segment ~deferred:false p node (image.Elf.prog_entry-entry) headers h))
            (List.find_opt (large_segment 5) headers);
          image) ranges)) in
    load,setup

  let forget_inheritance proc lo hi =
    if lo >= Guest.high_base then begin
      let root = proc.process_state.Process.proc_space in
      let inherited = Guest_abi_bindings.Guest_abi_native.fork_ranges in
      match Hashtbl.find_opt inherited root with
      | Some ranges when List.exists (fun (start,size) -> start < hi && lo < start+size) ranges ->
        Hashtbl.replace inherited root (Kernel_policy.remove_ranges lo (hi-lo) ranges)
      | _ -> ()
    end

  let mapping fallback th nr =
    let a = reg th and state = get th.proc in
    let vm = state.vm in
    Lwt_mutex.with_lock vm.lock (fun () ->
      let old = vm.spans in
      let finite = state.soft <> Int64.minus_one in
      let delta spans = if finite && spans != old then spans.charged_bytes - old.charged_bytes else 0 in
      let fits_delta delta = delta <= 0 || not finite ||
        fits state (old.charged_bytes + heap th.proc) delta in
      let commit delta update =
        if not (fits_delta delta) then ret (-12)
        else Lwt.map (fun rc ->
          if rc >= 0 then vm.spans <- update rc;
          rc) (fallback th nr) in
      match nr with
      | 214 ->
        let current = th.proc.process_state.Process.proc_brk in
        if a 0 > max_int-4095 || not (fits_delta (up (a 0) - up current)) then ret current
        else fallback th nr
      | 222 ->
        let addr = a 0 and len = checked_end 0 (a 1) in
        let fixed = a 3 land 0x100010 <> 0 in
        let eligible = a 3 land 3 = 2 && a 3 land 0x100 = 0 in
        let stack_reservation = a 3 = 0x20022 && a 2 = 0 in
        let data = eligible && charged (a 2) in
        let rest = if fixed then remove old addr (checked_end addr len) else old in
        commit ((if data then len else 0) + delta rest) (fun result ->
          let hi = result+len in
          if eligible && a 3 land 32 <> 0 then forget_inheritance th.proc result hi;
          if eligible && a 3 land 32 <> 0 && result >= Mem.lo && hi <= !Mem.hi then
            Guest.memset result 0 len;
          if fixed then remove_views th.proc addr (addr+len);
          let rest = if fixed && result = addr then rest else remove old result hi in
          let stack_guard = stack_reservation && result >= Guest.high_base in
          if eligible then add_span {lo=result; hi; charged=data; readonly=false; stack_guard} rest else rest)
      | 215 ->
        let lo = down (a 0) in
        let rest = remove old lo (checked_end lo (a 1)) in
        commit 0 (fun _ ->
          let hi = checked_end lo (a 1) in
          forget_inheritance th.proc lo hi; remove_views th.proc lo hi; rest)
      | 226 ->
        if a 1 = 0 then fallback th nr else
        let updated = cut old (a 0) (checked_end (a 0) (a 1))
            (fun s -> [{s with charged=charged (a 2); readonly=a 2 = 1; stack_guard=s.stack_guard && a 2 = 0}]) in
        commit (delta updated) (fun _ -> updated)
      | _ -> (* mremap needs one mapping with the same attributes throughout. *)
        let addr = a 0 and old_end = checked_end (a 0) (a 1) and len = checked_end 0 (a 2) in
        let parts = Array.fold_right (fun s rest -> if s.lo < old_end && addr < s.hi then s::rest else rest) old.items [] in
        match parts with
        | [] -> fallback th nr
        | [s] when s.lo <= addr && s.hi >= old_end ->
          let rest = remove old addr old_end in
          commit (if s.charged then len-(old_end-addr) else 0)
            (fun result -> add_span {s with lo=result;hi=result+len} rest)
        | _ -> ret (-14))

  let handle fallback th nr = match nr with
    | 163 | 164 when reg th 0 = 2 -> limit_call th nr
    | 261 when reg th 1 = 2 -> limit_call th nr
    | 214 | 215 | 216 | 222 | 226 -> mapping fallback th nr
    | 220 when reg th 0 land 256 <> 0 ->
      Lwt.with_value sharing (Some th.proc) (fun () -> fallback th nr)
    | _ -> fallback th nr
end

let new_proc = Browser_data.child
