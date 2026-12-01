(* AF_UNIX SOCK_SEQPACKET uses the underlying pipe for readiness and EOF.
   Each queued record owns its payload and the sender identity at send time. *)
module Browser_packets = struct
  type packet = { bytes : string; pid : Browser_userns.pid }
  type channel = { packets : packet Queue.t; mutable bytes : int; mutable passcred : bool }
  type endpoint = { rx : channel; tx : channel }
  module Endpoints = Ephemeron.K1.Make(struct
    type t = obj
    let equal = (==)
    let hash _ = 0
  end)
  let endpoints = Endpoints.create 16
  let channel () = { packets = Queue.create (); bytes = 0; passcred = false }
  let vectors ptr n =
    if n < 0 || n > 1024 then raise (Vfs.Err 90);
    List.init n (fun i ->
      let p = ptr + 16 * i in Guest.get_u64 p, Guest.get_u64 (p + 8))
  let length ranges = List.fold_left (fun total (_, n) ->
    if n < 0 || n > max_int - total then raise (Vfs.Err 22);
    total + n) 0 ranges

  let io th nr file ep rx tx =
    let a = reg th in
    let msg = a 1 in
    let send = List.mem nr [64; 66; 206; 211] in
    let flags = match nr with 211 | 212 -> a 2 | 206 | 207 -> a 3 | _ -> 0 in
    let ranges = match nr with
      | 211 | 212 -> vectors (Guest.get_u64 (msg + 16)) (Guest.get_u64 (msg + 24))
      | 65 | 66 -> vectors msg (a 2)
      | _ -> [msg, a 2] in
    let total = length ranges in
    let wait attempt =
      if flags land 0x40 <> 0 || file.fl land 0x800 <> 0 then
        ret (Option.value (attempt ()) ~default:(-11))
      else Lwt.map (function `Ok n -> n | _ -> -4) (wait_until th attempt) in
    if send then begin
      if nr = 211 && Guest.get_u64 (msg + 40) <> 0 then ret (-95)
      else if total > 212992 then ret (-90)
      else let bytes = String.concat "" (List.map (fun (p,n) -> Guest.peek p n) ranges) in
        let packet = { bytes; pid = Browser_userns.ids th.proc } in
        wait (fun () ->
          if tx.readers = 0 then Some (-32)
          else if ep.tx.bytes + total > 212992 || Queue.length ep.tx.packets >= 1024 then None
          else begin
            Queue.push packet ep.tx.packets;
            ep.tx.bytes <- ep.tx.bytes + total;
            Buffer.add_char tx.pbuf 'p'; tx.pgen <- tx.pgen + 1;
            notify (); Some total
          end)
    end else
      let ctrl, capacity = if nr = 212 then
          Guest.get_u64 (msg + 32), Guest.get_u64 (msg + 40) else 0, 0 in
      wait (fun () -> match Queue.peek_opt ep.rx.packets with
        | None when rx.writers = 0 ->
          if nr = 212 then begin
            Guest.set_u32 (msg + 8) 0; Guest.set_u64 (msg + 40) 0;
            Guest.set_u32 (msg + 48) 0
          end; Some 0
        | None -> None
        | Some pkt ->
          let size = String.length pkt.bytes in
          let copied = List.fold_left (fun pos (addr,n) ->
            let count = min n (size - pos) in
            if count > 0 then Guest.poke addr (String.sub pkt.bytes pos count);
            pos + count) 0 ranges in
          if nr = 212 then begin
            let truncated = ref (if copied < size then 0x20 else 0) in
            let used = if not ep.rx.passcred then 0 else begin
              let n = if ctrl = 0 then 0 else min 32 (max 0 capacity) in
              if n < 28 then truncated := !truncated lor 8;
              if n < 16 then 0 else begin
                let cmsg = Bytes.make 32 '\000' in
                Bytes.set_int64_le cmsg 0 (Int64.of_int (min n 28));
                Bytes.set_int32_le cmsg 8 1l; Bytes.set_int32_le cmsg 12 2l;
                Bytes.set_int32_le cmsg 16 (Int32.of_int (Browser_userns.pid_for th.proc pkt.pid));
                (* All current user namespaces map the same outer kernel IDs. *)
                let uid, gid = match Browser_userns.lookup th.proc with
                  | None -> 1000, 1000
                  | Some ns -> Browser_userns.visible ns.uid, Browser_userns.visible ns.gid in
                Bytes.set_int32_le cmsg 20 (Int32.of_int uid);
                Bytes.set_int32_le cmsg 24 (Int32.of_int gid);
                Guest.poke ctrl (Bytes.sub_string cmsg 0 n); n
              end
            end in
            Guest.set_u32 (msg + 8) 0; Guest.set_u64 (msg + 40) used;
            Guest.set_u32 (msg + 48) !truncated
          end;
          if flags land 2 = 0 then begin
            ignore (Queue.pop ep.rx.packets); ep.rx.bytes <- ep.rx.bytes - size;
            Buffer.truncate rx.pbuf (Queue.length ep.rx.packets);
            rx.pgen <- rx.pgen + 1; notify ()
          end;
          Some (if flags land 0x20 <> 0 then size else copied))

  let handle fallback th nr =
    let a = reg th in
    if nr = 199 && a 0 = 1 && a 1 land 15 = 5 then begin
      let out = a 3 in
      Lwt.map (fun rc ->
        if rc = 0 then begin
          let left = channel () and right = channel () in
          let attach ptr rx tx =
            let fd = Option.get (get_fd th.proc (Guest.get_u32 ptr)) in
            Endpoints.replace endpoints fd.obj { rx; tx } in
          attach out left right; attach (out + 4) right left
        end; rc) (fallback th nr)
    end else if not (List.mem nr [63;64;65;66;206;207;208;209;211;212]) then fallback th nr
    else match get_fd th.proc (a 0) with None -> fallback th nr | Some fd ->
      match Endpoints.find_opt endpoints fd.obj, fd.obj.k with
      | Some ep, Sockpair sock when nr = 208 || nr = 209 ->
        if a 1 <> 1 || a 2 <> 16 then fallback th nr
        else if nr = 208 then
          if a 4 < 4 then ret (-22) else (ep.rx.passcred <- Guest.get_u32 (a 3) <> 0; ret 0)
        else let n = min 4 (Guest.get_u32 (a 4)) in
          let bytes = Bytes.make 4 '\000' in
          Bytes.set_int32_le bytes 0 (if ep.rx.passcred then 1l else 0l);
          Guest.poke (a 3) (Bytes.sub_string bytes 0 n); Guest.set_u32 (a 4) n; ret 0
      | Some ep, Sockpair sock -> io th nr fd.obj ep sock.rx sock.tx
      | _ -> fallback th nr
end
