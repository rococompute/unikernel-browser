(* Browser-profile extension at the guest syscall boundary. Paths resolve in
   Kykeon's VFS; no host sockets or host filesystem handles are involved. *)
module Browser_unix = struct
  open Browser_stream.Layout
  let endpoints : endpoint list ref = ref []
  let handle fallback th nr =
    Browser_stream.handle endpoints obj_close (fun kind -> mkobj kind) (fun fl kind -> mkobj ~fl kind)
      (fun cloexec file -> install_fd ~cloexec th.proc file) notify (wait_until th) (get_fd th.proc)
      (fun () -> th.proc.process_state.Process.proc_cwd) (fun () -> th.proc.process_state.Process.proc_umask)
      (fun () -> th.proc.process_state.Process.proc_pid) s32 (reg th) (fun () -> fallback th nr) nr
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
      Browser_abi_bindings.Browser_abi_native.explicit_readonly th.proc.process_state.Process.proc_space addr ||
      (addr >= Guest.high_base && Browser_userns.lookup th.proc <> None && Browser_data.readonly th.proc addr) in
    let result = if limit_output <> 0 &&
        (readonly limit_output || readonly (limit_output + 15)) then ret (-14)
      else Browser_data.handle (Browser_credentials.handle browser_syscall) th number in
    let result = match number with
      | 24 | 57 | 93 | 94 | 221 | 436 -> Lwt.map (fun rc -> Browser_packets.sweep (); rc) result
      | _ -> result in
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
