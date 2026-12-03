(* Linux RLIMIT_DATA charges the heap and private writable, non-executable
   mappings. Keep uncharged private ranges too: mprotect can turn them into
   data mappings without another mmap. File-backed MAP_PRIVATE counts. *)
module Browser_data = struct
  open Browser_abi_bindings.Browser_abi_native
  let ret = Lwt.return
  module Members = Browser_userns.Members
  open Browser_spans
  type view = Browser_views.view
  module Address = Map.Make(Int)
  type spans = span Address.t Browser_spans.spans

  let sort = List.stable_sort (fun a b -> Int.compare a.lo b.lo)
  let ordered tree = List.map snd (Address.bindings tree)
  let prior key tree = Option.map snd (Address.find_last_opt (fun k -> k < key) tree)
  let at_or_before key tree = Option.map snd (Address.find_last_opt (fun k -> k <= key) tree)
  let starting_between lo hi tree before =
    let rec collect acc seq = match seq () with
      | Seq.Cons ((start,s), rest) when start < hi -> collect (s::acc) rest
      | _ -> List.rev acc in
    collect before (Address.to_seq_from lo tree)
  let of_list = Browser_spans.of_list Address.empty Address.add sort
  let overlaps = Browser_spans.overlaps prior starting_between
  let add_span = Browser_spans.add_span Address.empty Address.add ordered sort prior
  let matches = Browser_spans.matches at_or_before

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

  let cut = Browser_spans.cut Address.empty Address.add Address.remove sort prior starting_between
  let writable p addr = matches (get p).vm.spans addr (fun s -> s.charged)
  let readonly p addr = matches (get p).vm.spans addr (fun s -> s.readonly)
  let stack_guard p addr = matches (get p).vm.spans addr (fun s -> s.stack_guard)
  let () = Browser_views.install_lookup
    (fun p -> Option.map (fun state -> state.vm.views) (Members.find_opt table p))

  let reserve_high = Browser_views.reserve_high ensure_hvm
  let vm_for p = (get p).vm
  let views vm = vm.views
  let set_views vm items = vm.views <- items
  let file_view = Browser_views.file_view vm_for views set_views ensure_hvm
  let remove_views = Browser_views.remove_views vm_for views set_views

  let limit_call th = Browser_limits.data_limit (reg th) (fun () -> (Browser_userns.ids th.proc).local)
    (fun () -> get th.proc) (fun state -> state.soft) (fun state -> state.hard)
    (fun state soft hard -> state.soft <- soft; state.hard <- hard)

  let elf : Elf.phdr Browser_spans.headers = {
    kind = (fun h -> h.typ); flags = (fun h -> h.flags); vaddr = (fun h -> h.vaddr);
    file_size = (fun h -> h.filesz); mem_size = (fun h -> h.memsz);
    offset = (fun h -> h.off); identical = (==)
  }
  let elf_ranges = Browser_spans.segment_spans elf
  let large_segment = Browser_spans.large_segment elf
  let install_segment ~deferred ?previous p node bias headers (h:Elf.phdr) =
    match Browser_backing.disk_extent node with
    | Some (off,size) ->
      let report pages = if !trace then Logs.info (fun m -> m "disk-backed ELF %s: %d full pages"
        (if h.flags = 5 then "text" else "rodata") pages) in
      Browser_elf.install_segment ensure_hvm report deferred previous p
        (Browser_spans.disk_plan elf Mem.lo !Mem.hi bias off size headers h)
    | None -> None

  let copy_space ~parent child =
    Browser_elf.copy_space (fun owner fork -> make_cow_child ~parent:owner fork)
      drop_space obj_close procs parent child

  let providers loader lookup stack claim =
    let load,setup = Kernel_exec_elf.providers loader lookup stack claim in
    let load = Browser_elf.load_program load drop_space (Browser_spans.candidates elf)
      elf_ranges (large_segment 5)
      (fun deferred previous p node bias headers h ->
        install_segment ~deferred ?previous p node bias headers h)
      (fun p spans -> (get p).vm <- new_vm (of_list spans)) in
    load,setup

  let mapping fallback th nr =
    let state = get th.proc in
    let vm = state.vm in
    Browser_spans.transaction add_span cut overlaps (fun () -> vm.spans)
      (fun spans -> vm.spans <- spans) (fun () -> state.soft)
      (remove_views th.proc) (Browser_spans.forget th.proc) vm.lock th.proc (reg th) nr
      (fun () -> fallback th nr)

  let handle fallback th nr = match Browser_limits.syscall nr (reg th) with
    | LimitCall -> limit_call th nr
    | Mapping -> mapping fallback th nr
    | SharedClone -> Lwt.with_value sharing (Some th.proc) (fun () -> fallback th nr)
    | Base -> fallback th nr
end

let new_proc = Browser_data.child
