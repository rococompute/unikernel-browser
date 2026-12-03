module Browser_credentials = struct
  open Browser_abi_bindings.Browser_abi_native
  open Browser_userns
  type control = Browser_namespace.control = Uid | Gid | Groups
  module Handles = Ephemeron.K1.Make(struct
    type t = obj
    let equal = (==)
    let hash _ = 0
  end)
  let controls = Handles.create 8
  let proc_dir = lazy (Browser_files.empty_directory ())
  let root_groups = lazy (Vfs.new_file ~mode:0o100444 "allow\n")
  let path th = Browser_files.path (fun () -> th.proc.process_state.Process.proc_cwd)
    (fun () -> s32 (reg th 0)) (get_fd th.proc)

  let fd_for th = Browser_files.fd_for (fun fl k -> mkobj ~fl k)
    (fun cloexec f -> install_fd ~cloexec th.proc f)

  let readable_file th = Browser_files.readable (get_fd th.proc)

  let owns_mapping th = Browser_maps.owns th.proc

  (* A held proc directory is a capability. After chroot, allow only the
     operations used to audit the caller's own descriptors through that fd.
     Absolute paths and AT_FDCWD are always rooted in the new empty directory. *)
  let proc_fd_path th = Browser_files.proc_fd_path (fun () -> s32 (reg th 0)) (get_fd th.proc)

  let with_reg = Browser_threads.with_register reg set_reg

  let demand_page = Browser_frames.demand_page hvm_page Browser_data.stack_guard
    (fun p -> lookup p <> None) Browser_data.readonly

  let snapshotted = Members.create 16
  let private_frame = Browser_frames.private_frame (Members.mem snapshotted) hvm_page

  let snapshot_private_pages = Browser_frames.snapshot_private_pages
    (Members.mem snapshotted) hvm_page trace (fun p -> (ids p).global) Logs.info

  let fork_in_namespace = Browser_clone.fork clone_effects ensure_hvm (Members.mem snapshotted)
    (fun p -> (ids p).local) (fun p -> (ids p).global) snapshot_private_pages
    (fun child -> Members.replace snapshotted child ())
    (fun th view -> if !trace then Logs.info (fun m -> m
      "userns[%d] fork needs private memory: high=%b space=%d cow=%#x..%#x borrowed=%b"
      th.tid view.Clone.clone_has_high view.clone_space view.clone_cow_low view.clone_cow_high
      view.clone_borrowed_pages))
    (fun parent child -> if !trace then Logs.info (fun m -> m
      "fork snapshot failed: parent=%d child=%d free_frame_chunks=%d"
      (ids parent).global (ids child).global (free_frame_chunks ())))
    proc_exit procs

  let waitid_all th = Browser_wait.wait_all (wait_until th) procs
    (fun () -> (ids th.proc).global) (fun child -> pid_for th.proc (ids child))
    (fun () -> visible (Option.get (lookup th.proc)).uid)

  let open_fd_directory th flags = ret (Browser_files.fd_directory (fd_for th)
    (fun () -> th.proc.process_state.Process.proc_fds) flags)

  let delegates th nr = Browser_namespace.descriptor_delegates nr (reg th)
    (get_fd th.proc) (readable_file th)

  let dispatch fallback th nr raw normalized proc_fd =
    let a = reg th in
    let member = lookup th.proc in
    let held_fd_dir () = Browser_files.held_fd_dir (get_fd th.proc) (s32 (a 0)) in
    let cow_allowed () = Clone.cow_allowed (clone_effects.Clone.cow_state th.proc) in
    let rooted = match member with Some ns -> ns.fs.root <> None | None -> false in
    let stat_fd canonical = Browser_files.stat_fd (get_fd th.proc)
      (fun fd -> with_reg th 0 fd (fun () -> with_reg th 1 (a 2) (fun () -> fallback th 80)))
      (fun () -> fallback th nr) canonical in
    let base () = fallback th nr in
    let fork () = fork_in_namespace th (a 0) (a 1) (a 2) (a 3) (a 4) in
    let ops : Browser_namespace.entry_services = {
      descriptor_for = get_fd th.proc; signed_fd = s32; install_file = fd_for th;
      held_proc = (fun () -> Lazy.force proc_dir); host_groups = (fun () -> Lazy.force root_groups);
      host_pid_node = (fun () -> Lazy.force boot_pid_ns); host_user_node = (fun () -> Lazy.force initial);
      caller_ids = (fun () -> ids th.proc); thread_count = (fun () -> threads th.proc);
      descriptor_directory = open_fd_directory th; stat_descriptor = stat_fd;
      reserve_stack = Browser_data.reserve_high th.proc; fork_process = fork;
      new_namespace_call = (fun new_pid -> Browser_clone.start_namespace pending th new_pid
        (fun pid_admin -> fresh ~pid_admin 1 1000 1000 false) cow_allowed fork base);
      capabilities = (fun () -> Browser_namespace.run_capability a (fun () -> thread_id th)
        (fun () -> th.tid) trace Logs.info member nr);
      host_mapping = (fun () -> Browser_maps.host_file a (get_fd th.proc) shared_lookup
        (Browser_data.file_view th.proc) base);
      executable = (fun () -> th.proc.process_state.Process.proc_exe); execute = do_execve th;
      existing_extent = allocated_file_range th.ctx
    } in
    let member_call ns = member_call ops ns th nr fallback rooted
      (fun () -> th.proc.process_state.Process.proc_cwd) normalized proc_fd fork
      (fun name -> if !trace then Logs.info (fun m -> m "userns[%d] open %S" th.tid name))
      (fun () -> let comm = Filename.basename th.proc.process_state.Process.proc_exe in
        filesystem_native.Kernel_filesystem.render_stat (ids th.proc).local comm 0 0 0) in
    Browser_namespace.serve_entry ops nr a member raw base member_call
      (Browser_namespace.entry_route nr a (member <> None) rooted (!Mem.hi - Mem.lo)
        raw normalized proc_fd Filename.dirname held_fd_dir cow_allowed
        (fun () -> Guest.cstring (a 0) = "/proc/self/exe") allowed_clone)

  let handle fallback th nr =
    Browser_namespace.with_paths nr (reg th) (path th) (proc_fd_path th) (dispatch fallback th nr)
end
