(* Linux RLIMIT_DATA charges the heap and private writable, non-executable
   mappings. Keep uncharged private ranges too: mprotect can turn them into
   data mappings without another mmap. File-backed MAP_PRIVATE counts. *)
module Browser_data = struct
  open Browser_spans
  open Browser_range_index
  open Browser_vm.Layout
  let get = browser_memory_state
  let writable p addr = matches (get p).vm.spans addr (fun s -> s.charged)
  let readonly p addr = matches (get p).vm.spans addr (fun s -> s.readonly)
  let stack_guard p addr = matches (get p).vm.spans addr (fun s -> s.stack_guard)
  let reserve_high = Browser_views.reserve_high ensure_hvm
  let vm_for p = (get p).vm
  let views vm = vm.views
  let set_views vm items = vm.views <- items
  let file_view = Browser_views.file_view vm_for views set_views ensure_hvm
  let remove_views = Browser_views.remove_views vm_for views set_views

  let limit_call th = Browser_limits.data_limit (reg th) (fun () -> (browser_ns_ids th.proc).local)
    (fun () -> get th.proc) (fun state -> state.soft) (fun state -> state.hard)
    (fun state soft hard -> state.soft <- soft; state.hard <- hard)

  let elf = Browser_elf.headers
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
      (fun p spans -> (get p).vm <- Browser_vm.new_space [] (of_list spans)) in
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
    | SharedClone -> Lwt.with_value browser_memory_sharing (Some th.proc) (fun () -> fallback th nr)
    | Base -> fallback th nr
end
