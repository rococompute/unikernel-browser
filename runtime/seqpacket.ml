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
  let endpoint fd obj =
    let index = fd land 127 in
    let cached = match recent.(index) with
      | None -> None
      | Some cell -> Ephemeron.K1.query cell obj in
    match cached with
    | Some _ -> cached
    | None ->
      match Endpoints.find_opt endpoints obj with
      | None -> None
      | Some ep as found ->
        recent.(index) <- Some (Ephemeron.K1.make obj ep);
        found

  let channel = Browser_packet.channel_new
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
    let a = reg th in
    match nr with
    | 199 when a 0 = 1 && List.mem (a 1 land 15) [1;5] ->
      let stream = a 1 land 15 = 1 in
      let out = a 3 in
      Lwt.map (fun rc ->
        if rc = 0 then begin
          let left = channel () and right = channel () in
          let attach ptr rx tx =
            let fd = Option.get (get_fd th.proc (Guest.get_u32 ptr)) in
            Endpoints.replace endpoints fd.obj { rx; tx; stream } in
          attach out left right; attach (out + 4) right left
        end; rc) (fallback th nr)
    | 63 | 64 | 65 | 66 | 206 | 207 | 208 | 209 | 211 | 212 ->
      (match get_fd th.proc (a 0) with
       | Some { obj = ({ k = Sockpair sock; _ } as obj); _ } ->
         (match endpoint (a 0) obj with
          | Some ep when nr = 208 || nr = 209 ->
            if a 1 <> 1 || a 2 <> 16 then fallback th nr
            else if nr = 208 then
              if a 4 < 4 then ret (-22) else (ep.rx.passcred <- Guest.get_u32 (a 3) <> 0; ret 0)
            else let n = min 4 (Guest.get_u32 (a 4)) in
              let bytes = Bytes.make 4 '\000' in
              Bytes.set_int32_le bytes 0 (if ep.rx.passcred then 1l else 0l);
              Guest.poke (a 3) (Bytes.sub_string bytes 0 n); Guest.set_u32 (a 4) n; ret 0
          | Some ep -> io th nr obj ep sock.rx sock.tx
          | None -> fallback th nr)
       | _ -> fallback th nr)
    | _ -> fallback th nr
end
