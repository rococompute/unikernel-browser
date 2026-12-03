(* AF_UNIX SOCK_SEQPACKET uses the underlying pipe for readiness and EOF.
   Each queued record owns its payload and the sender identity at send time. *)
module Browser_packets = struct
  open Browser_packet.Layout
  module Endpoints = Ephemeron.K1.Make(struct
    type t = obj
    let equal = (==)
    let hash _ = 0
  end)
  let endpoints = Endpoints.create 16
  (* Descriptor numbers select a cache slot. Match the live object itself so
     dup, fork and descriptor reuse still select the registered endpoint. *)
  let recent = Array.make 128 None
  let in_flight : (channel * pipe) list ref = ref []
  let sweep () = Browser_packet.sweep in_flight obj_close

  let io th =
    let ids () = match Browser_userns.lookup th.proc with
      | None -> 1000, 1000
      | Some ns -> Browser_userns.visible ns.uid, Browser_userns.visible ns.gid in
    Browser_packet.io in_flight (Endpoints.find_opt endpoints) obj_open obj_close notify
      (get_fd th.proc) (fun () -> Browser_userns.ids th.proc) (Browser_userns.pid_for th.proc)
      ids (fun obj cloexec -> obj_open obj; install_fd ~cloexec th.proc obj)
      (wait_until th) (reg th)

  let handle fallback th nr =
    Browser_packet.handle recent (Endpoints.find_opt endpoints) (Endpoints.replace endpoints)
      (get_fd th.proc) (io th) (fun () -> fallback th nr) (reg th) nr
end
