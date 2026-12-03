module Browser_credentials = struct
  open Browser_abi_bindings.Browser_abi_native
  open Browser_userns
  type control = Browser_namespace.control = Uid | Gid | Groups
  module Handles = Ephemeron.K1.Make(struct
    type t = obj
    let equal = (==)
    let hash _ = 0
  end)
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

  (* Extracted namespace dispatch *)
end
