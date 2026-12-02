(* Browser-profile extension at the guest syscall boundary. Paths resolve in
   Kykeon's VFS; no host sockets or host filesystem handles are involved. *)
module Browser_unix = struct
  type endpoint = {
    file : obj;
    owner : int;
    mutable address : (Vfs.node * string) option;
    mutable peer : string option;
    mutable backlog : int option;
    pending : obj Queue.t;
  }

  let endpoints = ref []
  let has_socket_nodes = ref false
  let pipe n = { pbuf = Buffer.create 128; readers = n; writers = n; pgen = 0 }
  let name e = match e.address with None -> "" | Some (_, path) -> path

  let remember file owner =
    let e = { file; owner; address = None; peer = None; backlog = None; pending = Queue.create () } in
    endpoints := e :: !endpoints;
    e

  let collect () =
    endpoints := List.filter (fun e ->
      if e.file.refs > 0 then true else begin
        Queue.iter obj_close e.pending;
        Queue.clear e.pending;
        false
      end) !endpoints

  let pathname ~connecting addr len =
    if addr = 0 then Error 14
    else if len <= 2 || len > 110 then Error 22
    else if Guest.peek addr 2 <> "\001\000" then Error 22
    else let path = Guest.peek (addr + 2) (len - 2) in
      (* No abstract listener can be bound in this guest. XCB retries
         the filesystem socket when that endpoint refuses a connection. *)
      if path.[0] = '\000' then Error (if connecting then 111 else 95)
      else Ok (List.hd (String.split_on_char '\000' path))

  let write_name addr lenp path =
    if addr = 0 || lenp = 0 then Error 14
    else let bytes = "\001\000" ^ (if path = "" then "" else path ^ "\000") in
      let n = min (Guest.get_u32 lenp) (String.length bytes) in
      Guest.poke addr (String.sub bytes 0 n);
      Guest.set_u32 lenp (String.length bytes);
      Ok ()

  let bind e process path =
    let cwd = process.process_state.Process.proc_cwd in
    if e.address <> None then -22
    else
      let parent, leaf = Vfs.parent ~cwd path in
      if Hashtbl.mem (Vfs.entries parent) leaf then -98
      else begin
        let node = Vfs.new_file ~mode:(0o140000 lor (0o777 land lnot process.process_state.Process.proc_umask)) "" in
        Vfs.add parent leaf node;
        has_socket_nodes := true;
        e.address <- Some (node, path);
        0
      end

  let connect client cwd path =
    if client.peer <> None then -106
    else if client.backlog <> None then -22
    else let node, _ = Vfs.resolve ~cwd path in
      match List.find_opt (fun server -> match server.address with
        | Some (n, _) -> n == node && server.backlog <> None | None -> false) !endpoints with
      | None -> -111
      | Some server when Queue.length server.pending >= Option.get server.backlog -> -11
      | Some server ->
        (* Existing dup/fork aliases share the client object and pipes. *)
        let tx = pipe 1 and rx = pipe 1 in
        tx.writers <- client.file.refs;
        rx.readers <- client.file.refs;
        client.file.k <- Sockpair { rx; tx; creator_pid = server.owner };
        client.peer <- Some (name server);
        let accepted = mkobj (Sockpair { rx = tx; tx = rx; creator_pid = client.owner }) in
        let peer = remember accepted server.owner in
        peer.address <- server.address;
        peer.peer <- Some (name client);
        Queue.push accepted server.pending;
        (match server.file.k with Sockpair s ->
          Buffer.add_char s.rx.pbuf 'x'; s.rx.pgen <- s.rx.pgen + 1 | _ -> assert false);
        notify (); 0

  let accept th e addr lenp flags =
    if e.backlog = None || flags land (lnot 0x80800) <> 0 then ret (-22)
    else if addr <> 0 && lenp = 0 then ret (-14)
    else
      let take () = if e.file.refs <= 0 then Some (-9) else match Queue.peek_opt e.pending with
        | None -> None
        | Some file ->
          let peer = List.find (fun endpoint -> endpoint.file == file) !endpoints in
          if addr <> 0 then ignore (write_name addr lenp (Option.get peer.peer));
          ignore (Queue.pop e.pending);
          (match e.file.k with Sockpair s ->
            Buffer.truncate s.rx.pbuf (Queue.length e.pending); s.rx.pgen <- s.rx.pgen + 1
           | _ -> assert false);
          file.fl <- 2 lor (flags land 0x800);
          notify ();
          Some (install_fd ~cloexec:(flags land 0x80000 <> 0) th.proc file) in
      if e.file.fl land 0x800 <> 0 then ret (Option.value (take ()) ~default:(-11))
      else Lwt.map (function `Ok fd -> fd | _ -> -4) (wait_until th take)

  (* A bound pathname survives close. Mark its VFS inode (also for stat)
     and reject ordinary opens even after the last socket descriptor closes. *)
  let opens_socket th =
    let a = reg th in
    let path = Guest.cstring (a 1) in
    let base =
      if not (Filename.is_relative path) || s32 (a 0) = -100 then
        Some th.proc.process_state.Process.proc_cwd
      else match get_fd th.proc (s32 (a 0)) with
        | Some { obj = { k = Dirh _; opath; _ }; _ } -> Some opath
        | _ -> None in
    match base with
    | None -> false
    | Some cwd ->
      match Vfs.lookup ~follow:(a 2 land 0x20000 = 0) ~cwd path with
      | Some node -> node.mode land 0o170000 = 0o140000
      | None -> false

  (* A nonblocking stream can accept only the free bytes in its pipe.
     X11 retries large writes, so gathering the entire iovec before testing
     capacity can copy the same megabytes on every retry. *)
  let writev th tx =
    let a = reg th in
    let count = a 2 in
    if count < 0 || count > 1024 then ret (-22) else
    let room = max 0 (Kernel_policy.pipe_capacity - Buffer.length tx.pbuf) in
    let rec gather i total copied chunks =
      if i = count then
        if copied = 0 && total > 0 then ret (-11)
        else begin
          List.iter (Buffer.add_string tx.pbuf) (List.rev chunks);
          tx.pgen <- tx.pgen + 1;
          notify (); ret copied
        end
      else
        let ptr = a 1 + 16 * i in
        let addr = Guest.get_u64 ptr and len = Guest.get_u64 (ptr + 8) in
        if len < 0 || len > max_int - total then ret (-22) else
        let n = min len (room - copied) in
        let chunks = if n = 0 then chunks else Guest.peek addr n :: chunks in
        gather (i+1) (total+len) (copied+n) chunks in
    gather 0 0 0 []

  let handle fallback th nr =
    let a = reg th in
    if nr = 198 && a 0 = 1 then begin
      collect ();
      let flags = a 1 in
      if flags land 15 <> 1 then ret (-94)
      else if flags land (lnot 0x8080f) <> 0 then ret (-22)
      else if a 2 <> 0 then ret (-93)
      else let pid = th.proc.process_state.Process.proc_pid in
        let file = mkobj ~fl:(2 lor (flags land 0x800))
          (Sockpair { rx = pipe 1; tx = pipe 1; creator_pid = pid }) in
        ignore (remember file pid);
        ret (install_fd ~cloexec:(flags land 0x80000 <> 0) th.proc file)
    end else if nr = 56 && !has_socket_nodes && a 2 land (0x200000 lor 0x10000) = 0
           && (a 2 land 0xc0 <> 0xc0) && opens_socket th then ret (-6)
    else if !endpoints = [] then fallback th nr
    else match nr with
    | 57 | 436 ->
      let result = fallback th nr in collect (); result
    | 200 | 201 | 202 | 203 | 204 | 205 | 209 | 242 | 63 | 64 | 65 | 66 | 206 | 207 | 211 | 212 ->
      (match get_fd th.proc (a 0) with
       | None -> fallback th nr
       | Some fd -> match List.find_opt (fun e -> e.file == fd.obj) !endpoints with
         | None -> fallback th nr
         | Some e ->
           (try match nr with
            | 200 | 203 ->
              collect ();
              (match pathname ~connecting:(nr = 203) (a 1) (a 2) with Error n -> ret (-n) | Ok path ->
                let cwd = th.proc.process_state.Process.proc_cwd in
                ret (if nr = 200 then bind e th.proc path else connect e cwd path))
            | 201 ->
              if e.address = None || e.peer <> None then ret (-22)
              else (e.backlog <- Some (max 1 (min 4096 (s32 (a 1)))); ret 0)
            | 202 | 242 -> accept th e (a 1) (a 2) (if nr = 242 then a 3 else 0)
            | 204 | 205 ->
              (match (if nr = 204 then Some (name e) else e.peer) with
               | None -> ret (-107)
               | Some path -> (match write_name (a 1) (a 2) path with Ok () -> ret 0 | Error n -> ret (-n)))
            | 209 when a 1 = 1 && a 2 = 30 -> (* SOL_SOCKET / SO_ACCEPTCONN *)
              if a 4 = 0 then ret (-14)
              else let len = min 4 (Guest.get_u32 (a 4)) in
                if len > 0 && a 3 = 0 then ret (-14)
                else begin
                  let bytes = if e.backlog = None then "\000\000\000\000" else "\001\000\000\000" in
                  Guest.poke (a 3) (String.sub bytes 0 len);
                  Guest.set_u32 (a 4) len;
                  ret 0
                end
            | 209 -> fallback th nr
            | _ when e.peer = None -> ret (-107)
            | 66 when fd.obj.fl land 0x800 <> 0 ->
              (match fd.obj.k with
               | Sockpair s when s.tx.readers > 0 -> writev th s.tx
               | _ -> fallback th nr)
            | _ -> fallback th nr
            with Vfs.Err n -> ret (-n)))
    | _ -> fallback th nr
end

let kykeon_syscall = syscall

let browser_syscall th number =
  (* Only the restricted single-ID user namespace is implemented. *)
  if number = 220 && reg th 0 land 0x7e020000 <> 0 && not (Browser_userns.allowed_clone (reg th 0)) then ret (-22)
  (* Kykeon backs memfd with an ordinary VFS file. The supported flag is
     MFD_CLOEXEC. Reject unknown bits before the base kernel allocates an fd. *)
  else if number = 279 && reg th 1 land (lnot 1) <> 0 then ret (-22)
  (* eventfd2 accepts EFD_SEMAPHORE, NONBLOCK, and CLOEXEC. *)
  else if number = 19 && reg th 1 land (lnot 0x80801) <> 0 then ret (-22)
  else Browser_packets.handle (Browser_unix.handle kykeon_syscall) th number

let syscall th number =
  try
    let limit_output =
      if number = 261 then reg th 3 else if number = 163 then reg th 1 else 0 in
    let readonly addr =
      Browser_credentials.explicit_readonly th.proc.process_state.Process.proc_space addr ||
      (addr >= Guest.high_base && Browser_userns.lookup th.proc <> None && Browser_data.readonly th.proc addr) in
    let result = if limit_output <> 0 &&
        (readonly limit_output || readonly (limit_output + 15)) then ret (-14)
      else Browser_data.handle (Browser_credentials.handle browser_syscall) th number in
    let result = if List.mem number [24;57;93;94;221;436] then
      Lwt.map (fun rc -> Browser_packets.sweep (); rc) result else result in
    if not !trace || number <> 212 then result else
    let msg = reg th 1 in
    Lwt.map (fun count ->
      if count >= 0 then
        (try Logs.info (fun log -> log "recvmsg[%d] bytes=%d control_bytes=%d"
               th.tid count (Guest.get_u64 (msg + 40)))
         with Guest.Fault -> ());
      count) result
  with Vfs.Err n -> ret (-n) | Guest.Fault -> ret (-14)

(* The browser's syscall bursts allocate short-lived scheduler and VFS values. *)
let () =
  let config = Gc.get () in
  let nursery_words = 16 * 1024 * 1024 / (Sys.word_size / 8) in
  Gc.set {config with minor_heap_size = nursery_words; space_overhead = 300}
