module Browser_credentials = struct
  open Browser_userns
  type control = Uid | Gid | Groups
  module Handles = Ephemeron.K1.Make(struct
    type t = obj
    let equal = (==)
    let hash _ = 0
  end)
  let controls = Handles.create 8
  let proc_dir = lazy (Vfs.mk (Vfs.Dir (Hashtbl.create 0)) 0o40555)
  let root_groups = lazy (Vfs.new_file ~mode:0o100444 "allow\n")
  let path th path =
    let a = reg th in
    let cwd = if not (Filename.is_relative path) || s32 (a 0) = -100 then
        th.proc.process_state.Process.proc_cwd
      else match get_fd th.proc (s32 (a 0)) with
        | Some { obj = { k = Dirh _; opath; _ }; _ } -> opath
        | _ -> raise (Vfs.Err 9) in
    Vfs.normalize ~cwd path

  let field = function
    | "/proc/self/uid_map" -> Some Uid | "/proc/self/gid_map" -> Some Gid
    | "/proc/self/setgroups" -> Some Groups | _ -> None

  let content ns = function
    | Groups -> if ns.deny_groups then "deny\n" else "allow\n"
    | Uid | Gid as key ->
      let inside, outside = if key = Uid then ns.uid, ns.parent_uid else ns.gid, ns.parent_gid in
      match inside with None -> "" | Some id -> Printf.sprintf "%d %d 1\n" id outside

  let install_map ns key text =
    let mapping, parent, capability =
      if key = Uid then ns.uid, ns.parent_uid, setuid else ns.gid, ns.parent_gid, setgid in
    if mapping <> None || ns.effective land capability = 0 || (key = Gid && not ns.deny_groups)
    then -1 else
    let words = String.split_on_char ' ' (String.trim text) |> List.filter ((<>) "") in
    let decimal s = s <> "" && String.for_all (fun c -> c >= '0' && c <= '9') s in
    match words with
    | [a; b; "1"] when decimal a && decimal b ->
      (match int_of_string_opt a, int_of_string_opt b with
       | Some id, Some outside when id < 0xffffffff && outside = parent ->
         (if key = Uid then ns.uid <- Some id else ns.gid <- Some id); String.length text
       | _ -> -1)
    | _ -> -22

  let control_io th ns nr file key =
    let a = reg th in
    let size = a 2 in
    if nr = 63 then
      if file.fl land 3 = 1 then -9 else
      let text = content ns key in
      let count = min size (max 0 (String.length text - file.pos)) in
      if count < 0 then -22 else begin
        if count > 0 then Guest.poke (a 1) (String.sub text file.pos count);
        file.pos <- file.pos + count; count
      end
    else if file.fl land 3 = 0 then -9
    else if file.pos <> 0 || size <= 0 || size > 4095 then -22 else
    let text = Guest.peek (a 1) size in
    let result = match key with
      | Groups when String.trim text <> "deny" -> -22
      | Groups when ns.gid <> None || ns.effective land setgid = 0 -> -1
      | Groups -> ns.deny_groups <- true; size
      | Uid | Gid -> install_map ns key text in
    if result > 0 then file.pos <- result;
    result

  let capability th member nr =
    let a = reg th in
    let hdr = a 0 and data = a 1 in
    if Guest.get_u32 hdr <> 0x20080522 then
      (Guest.set_u32 hdr 0x20080522; -22)
    else if Guest.get_u32 (hdr + 4) <> 0 && Guest.get_u32 (hdr + 4) <> thread_id th then -1
    else if nr = 90 then begin
      Guest.memset data 0 24;
      Option.iter (fun ns -> Guest.set_u32 data ns.effective; Guest.set_u32 (data + 4) ns.permitted) member; 0
    end else
      let e = Guest.get_u32 data and p = Guest.get_u32 (data + 4) in
      let available = match member with None -> 0 | Some ns -> ns.permitted in
      if !trace then Logs.info (fun m -> m
        "userns[%d] capset effective=%#x permitted=%#x available=%#x"
        th.tid e p available);
      if Guest.peek (data + 8) 16 <> String.make 16 '\000' ||
         p land (lnot available) <> 0 || e land (lnot p) <> 0 then -1
      else (Option.iter (fun ns -> ns.effective <- e; ns.permitted <- p) member; 0)

  let fd_for th path flags kind =
    let f = mkobj ~fl:(flags land 3) kind in
    f.opath <- path;
    f, install_fd ~cloexec:(flags land 0x80000 <> 0) th.proc f

  let readable_file th fd =
    match get_fd th.proc fd with
    | Some { obj = { k = Reg node; fl; _ }; _ } ->
      fl land 3 = 0 && (match node.kind with Vfs.File _ -> true | _ -> false)
    | _ -> false

  let owns_mapping th address size =
    let state = th.proc.process_state in
    let limit, mappings =
      if address >= Guest.high_base then Guest.high_top,
        (match state.Process.proc_hvm with
         | None -> [] | Some h -> Kernel_memory.reservations h.high_state)
      else !Mem.hi, state.Process.proc_maps in
    if address < Mem.lo || address land 4095 <> 0 || size <= 0 ||
       address > limit || size > limit - address then false else
    let stop = address + Mem.round_up size in
    let rec advance cursor = function
      | [] -> cursor
      | (base,len)::rest ->
        let next = if base <= cursor then max cursor (base + len) else cursor in
        if next >= stop then stop else advance next rest in
    (* A stalled first pass means no range covers the first page. Only a
       partially covered request can need an ordered pass over adjacent ranges. *)
    let cursor = advance address mappings in
    cursor >= stop || (cursor > address &&
      advance cursor (List.sort (fun (a,_) (b,_) -> Int.compare a b) mappings) >= stop)

  (* A held proc directory is a capability. After chroot, allow only the
     operations used to audit the caller's own descriptors through that fd.
     Absolute paths and AT_FDCWD are always rooted in the new empty directory. *)
  let proc_fd_path th raw =
    let a = reg th in
    if not (Filename.is_relative raw) || List.mem ".." (String.split_on_char '/' raw)
    then None else match get_fd th.proc (s32 (a 0)) with
    | Some {obj={k=Dirh _; opath=("/proc" | "/proc/self/fd" as cwd); _}; _} ->
      Some (Vfs.normalize ~cwd raw)
    | _ -> None

  let sealed_path nr proc_fd =
    match nr, proc_fd with
    | 56, Some "/proc/self/fd" | 79, Some "/proc/self/task" -> true
    | 79, Some name when Filename.dirname name = "/proc/self/fd" -> true
    | _ -> false

  let with_reg th index value f =
    let old = reg th index in
    Fun.protect ~finally:(fun () -> set_reg th index old)
      (fun () -> set_reg th index value; f ())

  external clone_page_attrs : int -> int -> int -> bool = "browser_clone_page_attrs"

  external explicit_readonly : int -> int -> bool = "browser_explicit_readonly"

  external protect_private_pages : int -> (int * int) array -> bool -> bool = "browser_protect_private_pages"

  let demand_page proc addr =
    let root = proc.process_state.Process.proc_space in
    if explicit_readonly root addr || (addr >= Guest.high_base && Browser_data.stack_guard proc addr) then raise Guest.Fault;
    let frame = hvm_page proc addr in
    if addr >= Guest.high_base && lookup proc <> None && Browser_data.readonly proc addr &&
       not (protect_private_pages root [|addr land (lnot 4095), frame|] false)
    then raise Guest.Fault;
    frame

  external free_frame_chunks : unit -> int = "browser_free_frame_chunks"

  external snapshot_page : int -> int -> int -> int -> int = "browser_snapshot_page"

  external matches_snapshot : int -> int -> int -> bool = "browser_matches_snapshot"

  external snapshot_run : int -> int -> int -> int -> int = "browser_snapshot_run"
  external low_snapshot : int -> int -> int = "browser_low_snapshot"
  external low_count : int -> int = "browser_low_count" [@@noalloc]
  external low_run : int -> int -> (int * int) option = "browser_low_run"

  let snapshotted = Members.create 16

  let private_frame p address =
    let state = p.process_state in
    if not (Members.mem snapshotted p) then None else
    match state.Process.proc_gspace, state.Process.proc_hvm with
    | Some g, Some high ->
      if address >= g.Guest.lo && address < g.Guest.hi then Some (address + g.Guest.delta)
      else (match Hashtbl.find_opt high.high_state.Memory.space_pages address with
        | Some _ as private_page -> private_page
        | None ->
          let low = low_snapshot state.Process.proc_space address in
          match if low <> 0 then Some low
                else if not (Guest_abi_bindings.Guest_abi_native.may_inherit state.Process.proc_space address) then None
                else Option.bind high.high_state.Memory.space_parent_pages
              (fun pages -> Hashtbl.find_opt pages address) with
          | Some frame when matches_snapshot state.Process.proc_space address frame ->
            Some (hvm_page p address)
          | _ -> None)
    | _ -> None

  let snapshot_private_pages parent child =
    let source = parent.process_state and target = child.process_state in
    let high = Option.get target.Process.proc_hvm in
    let window = Option.get target.Process.proc_gspace in
    let shared = Hashtbl.create 64 in
    let snapshot page =
      if (page < window.Guest.lo || page >= window.Guest.hi) &&
         not (Hashtbl.mem high.high_state.Memory.space_pages page || Hashtbl.mem shared page) then
        let prior = if page < !Mem.hi then None else match source.Process.proc_hvm with
          | Some h -> Option.bind h.high_state.Memory.space_parent_pages (fun t -> Hashtbl.find_opt t page)
          | None -> None in
        match snapshot_page source.Process.proc_space target.Process.proc_space page
                (Option.value ~default:0 prior) with
        | -1 -> raise Guest.Fault
        | frame when frame > 0 ->
          if page >= !Mem.hi then Hashtbl.add shared page frame
        | _ ->
        ignore (hvm_page child page);
        if not (clone_page_attrs source.Process.proc_space target.Process.proc_space page)
        then raise Guest.Fault
      in
    Option.iter (fun pages -> Hashtbl.iter (fun page _ -> snapshot page) pages)
      high.high_state.Memory.space_parent_pages;
    if Members.mem snapshotted parent then
      Option.iter (fun h -> Option.iter (fun inherited ->
        Hashtbl.iter (fun page _ ->
          if Guest_abi_bindings.Guest_abi_native.may_inherit source.Process.proc_space page then snapshot page)
          inherited) h.high_state.Memory.space_parent_pages)
        source.Process.proc_hvm;
    let rec run first stop =
      if first < stop then
        if Hashtbl.length high.high_state.Memory.space_pages > 0 then
          for i = 0 to (stop-first)/4096-1 do snapshot (first+i*4096) done
        else begin
          let next = snapshot_run source.Process.proc_space target.Process.proc_space first stop in
          if next < 0 then raise Guest.Fault;
          if next < stop then begin snapshot next; run (next+4096) stop end
        end in
    let range (start,size) =
      if start >= Mem.lo && start < !Mem.hi && size > 0 && size <= !Mem.hi-start then
        let stop = start + Mem.round_up size in
        if (start lor window.Guest.lo lor window.Guest.hi) land 4095 <> 0 then
          for i = 0 to (stop-start)/4096-1 do snapshot (start+i*4096) done
        else if window.Guest.lo >= stop || window.Guest.hi <= start then run start stop
        else begin run start (max start window.Guest.lo); run (min stop window.Guest.hi) stop end in
    let rec inherited cursor =
      match low_run source.Process.proc_space cursor with
      | None -> ()
      | Some (start,size) -> range (start,size); inherited (start+size) in
    inherited Mem.lo;
    List.iter range source.Process.proc_maps;
    range (source.Process.proc_brk_lo,source.Process.proc_brk-source.Process.proc_brk_lo);
    let shared_count = low_count target.Process.proc_space + Hashtbl.length shared in
    high.high_state <- {high.high_state with Memory.space_parent_pages=
      (if shared_count = 0 then None else Some shared)};
    if !trace then Logs.info (fun m -> m "fork snapshot pid=%d private=%d shared=%d free_chunks=%d"
      (ids child).global (Hashtbl.length high.high_state.Memory.space_pages)
      shared_count (free_frame_chunks ()))

  let fork_in_namespace th flags stack ptid tls ctid =
    (* Kykeon's fallback borrows the parent image until child exit or exec.
       A reaper and its child must be able to rendezvous immediately. *)
    ignore (ensure_hvm th.proc);
    let cow_state p =
      let v = clone_effects.Clone.cow_state p in
      if Members.mem snapshotted p then
        {v with Clone.clone_cow_low=0; clone_cow_high=0; clone_borrowed_pages=false}
      else v in
    let view = cow_state th.proc in
    if not (Clone.cow_allowed view) then begin
      if !trace then Logs.info (fun m -> m
        "userns[%d] fork needs private memory: high=%b space=%d cow=%#x..%#x borrowed=%b"
        th.tid view.clone_has_high view.clone_space view.clone_cow_low view.clone_cow_high
        view.clone_borrowed_pages);
      ret (-12)
    end else
      let ops = {clone_effects with Clone.cow_state;
        Clone.write_child32 = (fun child addr _ ->
          clone_effects.write_child32 child addr (ids child).local);
        make_cow = (fun parent child ->
          try
            if not (clone_effects.make_cow parent child) then raise Guest.Fault;
            snapshot_private_pages parent child; Members.replace snapshotted child (); true
          with Guest.Fault ->
            if !trace then Logs.info (fun m -> m
              "fork snapshot failed: parent=%d child=%d free_frame_chunks=%d"
              (ids parent).global (ids child).global (free_frame_chunks ()));
            proc_exit child 9; Hashtbl.remove procs (ids child).global; raise (Vfs.Err 12))
      } in
      Clone.launch ops Guest.r_sp Guest.r_tpidr th flags stack ptid tls ctid

  let waitid_all th buf options =
    let attempt () =
      let children = Hashtbl.fold (fun _ child cs ->
        if child.process_state.Process.proc_ppid = (ids th.proc).global &&
           not child.process_state.Process.proc_reaped then child :: cs else cs) procs [] in
      match List.find_opt (fun c -> c.process_state.Process.proc_status <> None) children with
      | Some child ->
        let status = Option.get child.process_state.Process.proc_status in
        let signal = status land 127 in
        Guest.memset buf 0 128;
        Guest.set_u32 buf 17;
        Guest.set_u32 (buf+8) (if signal = 0 then 1 else 2);
        Guest.set_u32 (buf+16) (pid_for th.proc (ids child));
        Guest.set_u32 (buf+20) (visible (Option.get (lookup th.proc)).uid);
        Guest.set_u32 (buf+24) (if signal = 0 then status lsr 8 else signal);
        child.process_state <- Process.with_reaped child.process_state true;
        Some 0
      | None when children = [] -> Some (-10)
      | None when options land 1 <> 0 -> Guest.memset buf 0 128; Some 0
      | None -> None in
    Lwt.map (function `Ok n -> n | _ -> -4) (wait_until th attempt)

  let open_fd_directory th flags =
    let node = Vfs.mk (Vfs.Dir (Hashtbl.create 16)) 0o40555 in
    let _, fd = fd_for th "/proc/self/fd" flags (Dirh (node, ref None)) in
    Hashtbl.iter (fun n entry ->
      Vfs.add node (string_of_int n) (Vfs.mk (Vfs.Symlink entry.obj.opath) 0o120777))
      th.proc.process_state.Process.proc_fds;
    ret fd

  external allocated_file_range : Guest.ctx -> int -> bool = "browser_allocated_file_range" [@@noalloc]

  let dispatch fallback th nr raw normalized proc_fd =
    let a = reg th in
    let member = lookup th.proc in
    match nr, member with
    | (48 | 56 | 78 | 79), Some ns when ns.fs.root <> None && not (sealed_path nr (Lazy.force proc_fd)) ->
      let raw = Lazy.force raw in
      if nr = 56 && raw = "." && a 2 land (lnot 0xa4000) = 0 then
        (match get_fd th.proc (s32 (a 0)) with
         | Some {obj={k=Dirh (node, _); _}; _} when node == Lazy.force proc_dir ->
           ret (snd (fd_for th "/proc" (a 2) (Dirh (node, ref None))))
         | _ -> ret (-2))
      else if raw = "/" && nr = 56 && a 2 land 3 = 0 then
        ret (snd (fd_for th "/" (a 2) (Dirh (Option.get ns.fs.root, ref None))))
      else ret (-2)
    | 221, Some ns when ns.fs.root <> None -> ret (-13)
    | 56, None when a 2 land (3 lor 0x40 lor 0x200 lor 0x600000) = 0 &&
        (Lazy.force raw = "/proc/self/fd" || Lazy.force proc_fd = Some "/proc/self/fd") ->
      open_fd_directory th (a 2)
    | 79, None when a 3 land (lnot 0x800) = 0 &&
        (match get_fd th.proc (s32 (a 0)) with
         | Some {obj={k=Dirh _; opath="/proc/self/fd"; _}; _} -> true
         | _ -> false) ->
      let name = Lazy.force raw in
      (match int_of_string_opt name with
       | Some fd when fd >= 0 && string_of_int fd = name ->
         if get_fd th.proc fd = None then ret (-2)
         else with_reg th 0 fd (fun () -> with_reg th 1 (a 2) (fun () -> fallback th 80))
       | _ -> fallback th nr)
    (* libc reserves private anonymous thread stacks with MAP_STACK, then
       enables the usable part with mprotect. Allocate pages on first use. *)
    | 222, None when a 0 = 0 && a 2 = 0 && a 3 = 0x20022 ->
      ret (Browser_data.reserve_high th.proc (a 1))
    | 220, None when a 0 = 0x1200011 && Clone.cow_allowed (clone_effects.Clone.cow_state th.proc) ->
      fork_in_namespace th (a 0) (a 1) (a 2) (a 3) (a 4)
    | 220, None when allowed_clone (a 0) ->
      let ns = fresh ~pid_admin:(a 0 land pid_flag <> 0) 1 1000 1000 false in
      Lwt.with_value pending (Some (th.proc, ns, a 0 land pid_flag <> 0)) (fun () ->
        if Clone.cow_allowed (clone_effects.Clone.cow_state th.proc) then
          fork_in_namespace th (a 0) (a 1) (a 2) (a 3) (a 4)
        else fallback th nr)
    | (48 | 56 | 79), _ when List.mem (Lazy.force normalized) ["/proc/self/ns/user"; "/proc/self/ns/pid"] ||
        (member = None && Lazy.force normalized = "/proc/self/setgroups") ->
      let name = Lazy.force normalized in
      let node = if name = "/proc/self/setgroups" then Lazy.force root_groups
        else if name = "/proc/self/ns/pid" then
          (match (ids th.proc).space with Some space -> space.node | None -> Lazy.force boot_pid_ns)
        else match member with Some ns -> ns.identity | None -> Lazy.force initial in
      (match nr with
       | 48 -> ret (if a 2 land 3 = 0 then 0 else -13)
       | 56 when a 2 land 3 = 0 -> ret (snd (fd_for th name (a 2) (Reg node)))
       | 56 -> ret (-13)
       | _ ->
         let buf = a 2 in
         Guest.memset buf 0 128;
         Guest.set_u64 (buf + 8) node.ino;
         Guest.set_u32 (buf + 16) node.mode;
         Guest.set_u32 (buf + 20) 1;
         Guest.set_u64 (buf + 48) (Vfs.size node); ret 0)
    | 79, _ when Lazy.force normalized = "/proc/self/task" ->
        let buf = a 2 in
        Guest.memset buf 0 128;
        Guest.set_u32 (buf + 16) 0o40555;
        Guest.set_u32 (buf + 20) (2 + threads th.proc); ret 0
    | (90 | 91), _ -> ret (capability th member nr)
    (* libc reserves private anonymous thread stacks with MAP_STACK, then
       enables the usable part with mprotect. Allocate pages on first use. *)
    | 222, None when a 0 = 0 && a 3 = 1 && List.mem (a 2) [1;3] &&
                     a 1 > 0 && a 1 <= !Mem.hi - Mem.lo ->
      (match get_fd th.proc (a 4) with
       | Some {obj={k=Reg n;fl;_};_} when fl land 3 <> 1 ->
         if a 2 = 3 && fl land 3 <> 2 then ret (-13) else
         (match shared_lookup n.Vfs.ino (a 5) (Mem.round_up (a 1)) with
          | Some backing -> ret (Browser_data.file_view th.proc backing (a 1) (a 2 = 3))
          | None -> fallback th nr)
       | _ -> fallback th nr)
    | 221, None when Guest.cstring (a 0) = "/proc/self/exe" ->
      let exe = th.proc.process_state.Process.proc_exe in
      if exe = "" then ret (-2) else
        do_execve th exe (Guest.cstring_array (a 1)) (Guest.cstring_array (a 2))
    | 47, None when a 1 = 0 ->
      (* In-memory files have a dense byte buffer. An existing extent
         already satisfies mode-zero fallocate without writing any bytes. *)
      (match get_fd th.proc (a 0) with
       | Some {obj={k=Reg {Vfs.kind=Vfs.File {data=Vfs.Mem file}; _}; fl; _}; _}
         when (fl land 3 = 1 || fl land 3 = 2) && fl land 0x200000 = 0 &&
              allocated_file_range th.ctx file.size -> ret 0
       | _ -> fallback th nr)
    | _, None -> fallback th nr
    | _, Some ns ->
      (* Dispatch namespaced operations explicitly. The base kernel assumes
         a single UID and cannot enforce these credentials on its own. *)
      match nr with
      | 220 when List.mem (a 0) [0x3d0f00;0x7d0f00] && (ids th.proc).space <> None ->
        let mapped addr = Browser_data.writable th.proc addr in
        if not (mapped (a 1-1) && mapped (a 3) && mapped (a 2) && mapped (a 4)) ||
           (a 2 lor a 4) land 3 <> 0 then ret (-14) else
        let space = Option.get (ids th.proc).space in
        let ops = {clone_effects with
          Clone.new_thread = (fun p tid ctx ->
            let child = clone_effects.new_thread p tid ctx in
            Threads.add tids child space.next; space.next <- space.next+1; child);
          thread_id
        } in
        Clone.launch ops Guest.r_sp Guest.r_tpidr th (a 0) (a 1) (a 2) (a 3) (a 4)
      | 220 when (ids th.proc).space <> None &&
                 (List.mem (a 0) [17; 0x1200011] || (a 0 land (lnot 0x80000) = 0x4311 && a 1 <> 0 &&
                   (a 0 land 0x80000 = 0 || a 3 <> 0)) ||
                  (a 0 = pid_flag lor 17 && ns.effective land sys_admin <> 0 &&
                   List.length (ids th.proc).ancestors < 31)) ->
        let new_pid = a 0 land pid_flag <> 0 in
        let shared_fs = a 0 land 0x200 <> 0 in
        let fs = if shared_fs then ns.fs else {root=ns.fs.root} in
        Lwt.with_value pending (Some (th.proc, {ns with fs}, new_pid)) (fun () ->
          Lwt.map (fun result -> if result <= 0 then result else
            match Hashtbl.find_opt procs result with
            | Some child -> pid_for th.proc (ids child) | None -> -10)
            ((if shared_fs || (new_pid && not (Members.mem snapshotted th.proc)) then do_clone else fork_in_namespace) th (a 0) (a 1) (a 2) (a 3) (a 4)))
      | 95 when a 0 = 0 && a 1 = 0 && List.mem (a 3) [4;5] && a 4 = 0 ->
        waitid_all th (a 2) (a 3)
      | 260 when (ids th.proc).space <> None ->
        (match local_child th.proc (s32 (a 0)) with
         | None -> ret (-10)
         | Some global ->
           let local = a 0 in
           Lwt.map (fun rc -> if rc > 0 then local else rc)
             (with_reg th 0 global (fun () -> fallback th nr)))
      | 51 when ns.effective land sys_chroot <> 0 && ns.fs.root = None &&
                Vfs.normalize ~cwd:th.proc.process_state.Process.proc_cwd (Guest.cstring (a 0)) = "/proc/self/fdinfo" ->
        ns.fs.root <- Some (Vfs.mk (Vfs.Dir (Hashtbl.create 0)) 0o40555); ret 0
      | 49 when ns.fs.root <> None && Guest.cstring (a 0) = "/" -> ret 0
      | 221 ->
        (* Re-exec preserves the process object and its namespace restrictions.
           Use only ordinary ELF images; Kykeon shell builtins execute in EL1. *)
        let argv = Guest.cstring_array (a 1) and env = Guest.cstring_array (a 2) in
        let node, full = Vfs.resolve ~cwd:th.proc.process_state.Process.proc_cwd
            (Guest.cstring (a 0)) in
        (match node.kind with
         | Vfs.File _ when node.mode land 0o6000 = 0 &&
                            node.mode land 0o111 <> 0 ->
           Lwt.bind (Elf.head node 4) (fun header ->
             if header <> "\127ELF" then ret (-8) else
             Lwt.map (fun result ->
               if result = 0 then (ns.permitted <- 0; ns.effective <- 0);
               result) (do_execve th full argv env))
         | _ -> ret (-13))
      | 167 when a 0 = 0x53564d41 -> fallback th nr
      | 167 when a 0 = 38 || a 0 = 39 ->
        if a 2 <> 0 || a 3 <> 0 || a 4 <> 0 then ret (-22)
        else if a 0 = 38 && a 1 = 1 then (ns.no_new_privs <- true; ret 0)
        else if a 0 = 39 && a 1 = 0 then ret (Bool.to_int ns.no_new_privs)
        else ret (-22)
      (* glibc joins a thread with a shared WAIT_BITSET on its private
         CLONE_CHILD_CLEARTID word. Exit clears it and wakes its physical key. *)
      | 98 when List.mem (a 1) [9; 0x109] && u32 (a 5) = 0xffffffff &&
                a 0 land 3 = 0 && Browser_data.writable th.proc (a 0) ->
        if Guest.get_u32 (a 0) <> u32 (a 2) then ret (-11)
        else if List.exists (fun t -> t.alive && t.clear_tid = a 0 &&
                  thread_id t = u32 (a 2)) th.proc.process_state.Process.proc_threads
        then fallback th nr else ret (-1)
      | 98 when a 1 land 128 <> 0 && (owns_mapping th (a 0 land (lnot 4095)) 4096 ||
                private_frame th.proc (a 0 land (lnot 4095)) <> None) &&
                List.mem (a 1 land 0x7f) [0; 1; 9; 10] -> fallback th nr
      | 73 when a 1 >= 0 && a 1 <= 1024 ->
        if a 3 = 0 then fallback th nr else if a 4 <> 8 then ret (-22) else
        let mask = Guest.get_u64 (a 3) land (lnot ((1 lsl 8) lor (1 lsl 18))) in
        let previous = th.sigmask in
        let restore = ref true in
        Lwt.finalize (fun () ->
          th.sigmask <- mask;
          let eligible () = List.exists (fun s -> mask land (1 lsl (s-1)) = 0) th.pending in
          let rec poll () =
            Lwt.bind (if eligible () then ret (-4) else fallback th nr) (fun rc ->
              if rc <> -4 || not (eligible ()) then ret rc else begin
                (* Save EINTR as the interrupted syscall result before constructing
                   the AArch64 signal frame. rt_sigreturn restores the pre-poll mask. *)
                let pc = reg th Guest.r_pc and old_arg = reg th 0 in
                set_reg th 0 (-4);
                deliver_pending th;
                if not th.alive then ret min_int
                else if reg th Guest.r_pc <> pc then begin
                  Guest.set_u64 (reg th Guest.r_sp + 168) previous;
                  restore := false; ret min_int
                end else begin set_reg th 0 old_arg; poll () end
              end)
          in poll ()) (fun () -> if !restore then th.sigmask <- previous; Lwt.return_unit)
      | 20 when a 0 land (lnot 0x80000) = 0 -> fallback th nr
      | 21 | 22 when (match get_fd th.proc (a 0) with
          | Some {obj={k=Epoll _; _}; _} -> true | _ -> false) -> fallback th nr
      | 19 when a 1 land (lnot 0x80801) = 0 -> fallback th nr
      | 63 | 64 when (match get_fd th.proc (a 0) with
          | Some {obj={k=Event _; _}; _} -> true | _ -> false) -> fallback th nr
      | 59 when a 1 land (lnot 0x80800) = 0 -> fallback th nr
      | 199 when a 0 = 1 && a 2 = 0 &&
                 List.mem (a 1 land (lnot 0x80800)) [1; 5] -> fallback th nr
      | (206 | 63 | 64) when (match get_fd th.proc (a 0) with
          | Some {obj={k=Sockpair _; _}; _} -> true | _ -> false) -> fallback th nr
      | 212 when (match get_fd th.proc (a 0) with Some { obj = { k = Sockpair _; _ }; _ } -> true | _ -> false) -> fallback th nr
      | 211 when (match get_fd th.proc (a 0) with Some { obj = { k = Sockpair _; _ }; _ } -> true | _ -> false) ->
        fallback th nr
      | 131 when a 0 = (ids th.proc).local ->
        (match List.find_opt (fun t -> t.alive && thread_id t = a 1)
            th.proc.process_state.Process.proc_threads with
         | None -> ret (-3)
         | Some target -> with_reg th 0 (ids th.proc).global (fun () ->
             with_reg th 1 target.tid (fun () -> fallback th nr)))
      | 172 -> ret (ids th.proc).local
      | 178 -> ret (thread_id th)
      | 173 ->
        let parent = th.proc.process_state.Process.proc_ppid in
        ret (match Hashtbl.find_opt procs parent with
          | Some p -> pid_for th.proc (ids p) | None -> if (ids th.proc).space = None then parent else 0)
      | 96 -> Lwt.map (fun rc -> if rc < 0 then rc else thread_id th) (fallback th nr)
      | 78 when Lazy.force normalized = "/proc/self/exe" -> fallback th nr
      | 293 | 435 -> ret (-38)
      | 278 | 99 | 214 -> fallback th nr
      | 222 ->
        let addr, size, flags = a 0, a 1, a 3 in
        if flags = 1 && List.mem (a 2) [1;3] && size > 0 && size <= !Mem.hi - Mem.lo &&
           a 5 >= 0 && a 5 land 4095 = 0 then begin
          let writable = a 2 = 3 and offset = a 5 in
          match get_fd th.proc (a 4) with
          | Some {obj={k=Reg node;fl;_};_} when
              fl land 0x200000 = 0 && (fl land 3 = 2 || (fl land 3 = 0 && not writable)) &&
              (match node.kind with Vfs.File _ -> true | _ -> false) ->
            let backing = match shared_lookup node.Vfs.ino offset (Mem.round_up size) with
              | Some addr -> ret addr
              | None ->
                (* The low allocator supplies the physical backing of every
                   alias. Fill it outside the caller's private CoW view. *)
                Guest.with_space None (fun () -> fallback th nr) in
            Lwt.map (fun addr -> if addr < 0 then addr
              else Browser_data.file_view th.proc addr size writable) backing
          | _ -> ret (-13)
        end else if flags land 3 <> 2 || (flags land 32 = 0 && not (readable_file th (a 4))) then ret (-13)
        else if flags land 0x100010 <> 0 && not (owns_mapping th addr size) then ret (-12)
        else if flags land 0x100010 = 0 && flags land 0x20020 = 0x20020 && a 2 = 0 then
          ret (Browser_data.reserve_high th.proc size)
        else if flags land 0x100010 = 0 && flags land 32 <> 0 && a 2 = 0 && size >= 64 lsl 20 then
          (* PROT_NONE reserves address space. Kykeon selects its lazy high
             allocator for large anonymous mappings carrying MAP_NORESERVE. *)
          with_reg th 3 (flags lor 0x4000) (fun () -> fallback th nr)
        else fallback th nr
      | 226 when a 0 >= Guest.high_base && List.mem (a 2) [1;3] &&
                 owns_mapping th (a 0) (a 1) && Members.mem snapshotted th.proc ->
        let start = a 0 and stop = a 0 + Mem.round_up (a 1) in
        let state = th.proc.process_state in
        let high = (Option.get state.Process.proc_hvm).high_state in
        let pages = Hashtbl.create 16 in
        (* Small mprotect ranges are common in Chromium. Walk the smaller of
           the requested range and the resident table, including inherited pages. *)
        let count = (stop-start)/4096 in
        let collect eligible table =
          if count < Hashtbl.length table then
            for i = 0 to count-1 do
              let page = start+i*4096 in
              if eligible page && Hashtbl.mem table page then Hashtbl.replace pages page ()
            done
          else Hashtbl.iter (fun page _ ->
            if page >= start && page < stop && eligible page then Hashtbl.replace pages page ()) table in
        collect (fun _ -> true) high.Memory.space_pages;
        Option.iter (collect (Guest_abi_bindings.Guest_abi_native.may_inherit state.Process.proc_space))
          high.Memory.space_parent_pages;
        let frames = Hashtbl.fold (fun page () rest ->
          (page, Option.value ~default:0 (private_frame th.proc page)) :: rest) pages [] in
        ret (if protect_private_pages state.Process.proc_space (Array.of_list frames) (a 2 = 3)
             then 0 else -13)
      | 226 when a 0 land 4095 = 0 && a 1 > 0 && a 1 <= !Mem.hi - Mem.lo &&
                 (a 2 = 1 || (a 2 = 3 && (a 1 <= 4096 ||
                   explicit_readonly th.proc.process_state.Process.proc_space (a 0)))) &&
                 Members.mem snapshotted th.proc ->
        let addr, len = a 0, a 1 in
        (match private_frame th.proc addr with
         | None when owns_mapping th addr len -> fallback th nr
         | None -> ret (-12)
         | Some first ->
           let frames = Array.init (Mem.round_up len / 4096) (fun i ->
             let page = addr + 4096*i in
             page, (if i = 0 then first else Option.value ~default:0 (private_frame th.proc page))) in
           ret (if protect_private_pages th.proc.process_state.Process.proc_space frames (a 2 = 3)
                then 0 else -13))
      | 215 | 226 | 233 when owns_mapping th (a 0) (a 1) -> fallback th nr
      | 67 when readable_file th (a 0) -> fallback th nr
      | 66 when (match get_fd th.proc (a 0) with Some { obj = { k = Tty _ | PipeW _; _ }; _ } -> true | _ -> false) -> fallback th nr
      | 261 when a 0 = 0 && a 2 = 0 -> fallback th nr
      | 25 when a 1 = 4 && a 2 land (lnot 0x20803) = 0 &&
                (match get_fd th.proc (a 0) with
                 | Some {obj={k=Sockpair _; _}; _} -> true | _ -> false) -> fallback th nr
      | 25 when List.mem (a 1) [0; 1; 2; 3; 1030] -> fallback th nr
      | 61 when (match get_fd th.proc (a 0) with Some fd -> fd.obj.opath = "/proc/self/fd" | _ -> false) -> fallback th nr
      | 23 | 24 | 57 | 80 | 93 | 94 | 113 | 132 | 160 | 134 | 135 | 139 | 169 | 436 ->
        fallback th nr
      | 174 | 175 -> ret (visible ns.uid)
      | 176 | 177 -> ret (visible ns.gid)
      | 148 | 150 ->
        let id = visible (if nr = 148 then ns.uid else ns.gid) in
        for i = 0 to 2 do Guest.set_u32 (a i) id done; ret 0
      | 97 when a 0 = flag ->
        (match ns.uid, ns.gid with
         | Some u, Some g when ns.depth < 32 && threads th.proc = 1 ->
           let nested = fresh ~fs:ns.fs ~pid_admin:((ids th.proc).space <> None) (ns.depth + 1) u g ns.deny_groups in
           nested.no_new_privs <- ns.no_new_privs;
           attach th.proc nested; ret 0
         | _ -> ret (-1))
      | 48 when field (Lazy.force normalized) <> None -> ret 0
      | 48 when a 2 land 2 = 0 -> fallback th nr
      | 56 ->
        let name = Lazy.force normalized and flags = a 2 in
        if !trace then Logs.info (fun m -> m "userns[%d] open %S" th.tid name);
        if name = "/proc/self/stat" && (ids th.proc).space <> None && flags land 3 = 0 then
          let comm = Filename.basename th.proc.process_state.Process.proc_exe in
          let text = filesystem_native.Kernel_filesystem.render_stat (ids th.proc).local comm 0 0 0 in
          ret (snd (fd_for th name flags (Reg (Vfs.new_file ~mode:0o100444 text))))
        else if List.mem name ["/proc/self/stat"; "/proc/self/maps"; "/proc/self/cmdline"] &&
            flags land (3 lor 0x40 lor 0x200) = 0 then fallback th nr
        else if name = "/dev/null" then ret (snd (fd_for th name flags Null))
        else if List.mem name ["/dev/urandom"; "/dev/random"] && flags land 3 = 0 then
          ret (snd (fd_for th name flags Rand))
        else if name = "/proc/self/fd" && flags land 3 = 0 then open_fd_directory th flags
        else if name = "/proc" && flags land 3 = 0 then
          ret (snd (fd_for th name flags (Dirh (Lazy.force proc_dir, ref None))))
        else (match field name with
          | None when flags land (3 lor 0x40 lor 0x200 lor 0x410000) = 0 ->
            (match Vfs.lookup ~cwd:"/" name with
             | Some ({ kind = Vfs.File _; mode; _ } as node) when mode land 4 <> 0 ->
               ret (snd (fd_for th name flags (Reg node)))
             | _ -> ret (-2))
          | None -> ret (-2) | Some key ->
          let f, fd = fd_for th name flags Null in
          Handles.replace controls f (ns, key); ret fd)
      | 79 when (match Lazy.force proc_fd with Some p -> Filename.dirname p = "/proc/self/fd" | None -> false) ->
        (match int_of_string_opt (Filename.basename (Lazy.force normalized)) with
         | Some fd when get_fd th.proc fd <> None ->
           with_reg th 0 fd (fun () -> with_reg th 1 (a 2) (fun () -> fallback th 80))
         | _ -> ret (-2))
      | 79 -> fallback th nr
      | 63 | 64 ->
        (match get_fd th.proc (a 0) with None -> ret (-9) | Some fd ->
          match Handles.find_opt controls fd.obj with
          | Some (owner, key) when ns == owner -> ret (control_io th ns nr fd.obj key)
          | None when nr = 63 && readable_file th (a 0) -> fallback th nr
          | None when nr = 63 && (match fd.obj.k with Rand | PipeR _ -> true | _ -> false) -> fallback th nr
          | None when fd.obj.k = Null -> fallback th nr
          | _ when nr = 64 && (match fd.obj.k with Tty _ | PipeW _ -> true | _ -> false) ->
            fallback th nr
          | _ -> ret (-1))
      | _ -> ret (-1)

  (* All path checks for one syscall read the same guest bytes. Force the
     directory lookup only on branches that need a normalized path. *)
  let handle fallback th nr =
    match nr with
    | 48 | 56 | 78 | 79 ->
      let raw = lazy (Guest.cstring (reg th 1)) in
      dispatch fallback th nr raw (lazy (path th (Lazy.force raw)))
        (lazy (proc_fd_path th (Lazy.force raw)))
    | _ -> dispatch fallback th nr (lazy "") (lazy "") (lazy None)
end
