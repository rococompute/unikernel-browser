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

  (* Extracted namespace dispatch *)
end
