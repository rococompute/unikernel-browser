(* AF_UNIX SOCK_SEQPACKET uses the underlying pipe for readiness and EOF.
   Each queued record owns its payload and the sender identity at send time. *)
module Browser_packets = struct
  type packet = { bytes : string; mutable offset : int; pid : Browser_userns.pid; mutable rights : obj list }
  type channel = { packets : packet Queue.t; mutable bytes : int; mutable passcred : bool }
  type endpoint = { rx : channel; tx : channel; stream : bool }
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

  let channel () = { packets = Queue.create (); bytes = 0; passcred = false }
  (* Hold one open reference per descriptor until its record is consumed.
     Watch only queues with in-flight rights so close/exit can discard them. *)
  let in_flight : (channel * pipe) list ref = ref []
  let sweep () =
    in_flight := List.filter (fun (q, pipe) ->
      if pipe.readers = 0 then begin
        Queue.iter (fun pkt -> List.iter obj_close pkt.rights) q.packets;
        Queue.clear q.packets; q.bytes <- 0; false
      end else Queue.fold (fun any pkt -> any || pkt.rights <> []) false q.packets) !in_flight

  let read_rights th msg =
    let ptr = Guest.get_u64 (msg+32) and size = Guest.get_u64 (msg+40) in
    if size = 0 then [] else begin
      if size < 16 || size > 1032 then raise (Vfs.Err 22);
      let len = Guest.get_u64 ptr in
      if len < 16 || len > size || size > (len+7) land (lnot 7) ||
         (len-16) mod 4 <> 0 then raise (Vfs.Err 22);
      if Guest.get_u32 (ptr+8) <> 1 || Guest.get_u32 (ptr+12) <> 1
      then raise (Vfs.Err 95);
      List.init ((len-16)/4) (fun i ->
        match get_fd th.proc (Guest.get_u32 (ptr+16+i*4)) with
        | Some fd -> fd.obj | None -> raise (Vfs.Err 9))
    end

  let check_cycle destination rights =
    let rec reaches seen obj = match Endpoints.find_opt endpoints obj with
      | None -> false
      | Some ep when ep.rx == destination -> true
      | Some ep when List.exists ((==) ep.rx) seen -> false
      | Some ep -> Queue.fold (fun found pkt -> found ||
            List.exists (reaches (ep.rx :: seen)) pkt.rights) false ep.rx.packets in
    if List.exists (reaches []) rights then raise (Vfs.Err 40)

  let vectors ptr n =
    if n < 0 || n > 1024 then raise (Vfs.Err 90);
    List.init n (fun i ->
      let p = ptr + 16 * i in Guest.get_u64 p, Guest.get_u64 (p + 8))
  let length ranges = List.fold_left (fun total (_, n) ->
    if n < 0 || n > max_int - total then raise (Vfs.Err 22);
    total + n) 0 ranges

  let payload ranges total =
    match ranges with
    | _ when total = 0 -> ""
    | [addr, _] -> Guest.peek addr total
    | _ ->
      let out = Bytes.create total in
      ignore (List.fold_left (fun offset (addr, len) ->
        let count = min len (total - offset) in
        if count > 0 then Guest.pieces addr count (fun physical pos length ->
          Guest.read_into_bytes physical out (offset + pos) length);
        offset + count) 0 ranges);
      Bytes.unsafe_to_string out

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
    if ep.stream && total = 0 then ret 0 else if send then begin
      if not ep.stream && total > 212992 then ret (-90)
      else let total = min total 212992 in
        let bytes = payload ranges total in
        let rights = if nr = 211 then read_rights th msg else [] in
        let packet = { bytes; offset=0; pid = Browser_userns.ids th.proc; rights } in
        wait (fun () ->
          if tx.readers = 0 then Some (-32)
          else if ep.tx.bytes + total > 212992 || Queue.length ep.tx.packets >= 1024 then None
          else begin
            if rights <> [] then begin
              check_cycle ep.tx rights;
              if not (List.exists (fun (q,_) -> q == ep.tx) !in_flight) then
                in_flight := (ep.tx, tx) :: !in_flight;
              List.iter obj_open rights
            end;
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
          let size = String.length pkt.bytes - pkt.offset in
          let copied = List.fold_left (fun pos (addr,n) ->
            let count = min n (size - pos) in
            if count > 0 then Guest.poke_sub addr (Bytes.unsafe_of_string pkt.bytes) (pkt.offset+pos) count;
            pos + count) 0 ranges in
          if nr = 212 then begin
            let truncated = ref (if not ep.stream && copied < size then 0x20 else 0) in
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
            let used = if pkt.rights = [] then used else begin
              let room = if ctrl = 0 then 0 else capacity - used in
              let n = min (List.length pkt.rights) (max 0 ((room-16)/4)) in
              if n < List.length pkt.rights then truncated := !truncated lor 8;
              if n = 0 then used else begin
                let addr = ctrl + used and len = 16+4*n in
                let space = min room ((len+7) land (lnot 7)) in
                Guest.memset addr 0 space;
                Guest.set_u64 addr len; Guest.set_u32 (addr+8) 1; Guest.set_u32 (addr+12) 1;
                List.iteri (fun i obj -> if i < n then begin
                  obj_open obj;
                  let fd = install_fd ~cloexec:(flags land 0x40000000 <> 0) th.proc obj in
                  Guest.set_u32 (addr+16+i*4) fd
                end) pkt.rights;
                used+space
              end
            end in
            Guest.set_u32 (msg + 8) 0; Guest.set_u64 (msg + 40) used;
            Guest.set_u32 (msg + 48) !truncated
          end;
          if flags land 2 = 0 then begin
            List.iter obj_close pkt.rights; pkt.rights <- [];
            let consumed = if ep.stream then copied else size in
            if consumed = size then ignore (Queue.pop ep.rx.packets)
            else pkt.offset <- pkt.offset + consumed;
            ep.rx.bytes <- ep.rx.bytes - consumed;
            Buffer.truncate rx.pbuf (Queue.length ep.rx.packets);
            rx.pgen <- rx.pgen + 1; notify ()
          end;
          Some (if not ep.stream && flags land 0x20 <> 0 then size else copied))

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
