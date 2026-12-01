(* A restricted single-ID user namespace. Membership is attached before the
   first child instruction. Neither descriptors nor UID mappings grant rights
   over a process in another namespace. *)
module Browser_userns = struct
  let flag = 0x10000000
  let overflow = 65534
  let setgid = 1 lsl 6
  let setuid = 1 lsl 7
  let sys_chroot = 1 lsl 18
  type fs = { mutable root : Vfs.node option }
  type ns = {
    fs : fs;
    parent_uid : int; parent_gid : int; depth : int;
    mutable uid : int option; mutable gid : int option;
    mutable deny_groups : bool; mutable permitted : int; mutable effective : int;
    mutable no_new_privs : bool; identity : Vfs.node;
  }
  module Members = Ephemeron.K1.Make(struct
    type t = proc
    let equal = (==)
    let hash p = p.process_state.Process.proc_pid
  end)
  let members : ns Members.t = Members.create 16
  type pid_space = { node : Vfs.node; mutable next : int }
  type pid = { global : int; local : int; space : pid_space option }
  let processes : pid Members.t = Members.create 16
  let ids p = match Members.find_opt processes p with
    | Some id -> id
    | None -> let n = p.process_state.Process.proc_pid in {global=n; local=n; space=None}
  let pid_for receiver sender = match (ids receiver).space, sender.space with
    | None, _ -> sender.global
    | Some a, Some b when a == b -> sender.local
    | _ -> 0
  let local_child parent local =
    Hashtbl.fold (fun global child found ->
      if child.process_state.Process.proc_ppid = (ids parent).global &&
         pid_for parent (ids child) = local then Some global else found) procs None
  let fs_child : proc Lwt.key = Lwt.new_key ()
  let pid_flag = 0x20000000
  let allowed_clone flags = flags = flag lor 17 || flags = flag lor pid_flag lor 17
  let boot_pid_ns = lazy (Vfs.new_file ~mode:0o100444 "")
  let pending : (proc * ns * bool) Lwt.key = Lwt.new_key ()
  let fresh ?(fs={root=None}) depth uid gid deny_groups = { fs;
    parent_uid = uid; parent_gid = gid; depth; uid = None; gid = None;
    deny_groups; permitted = setuid lor setgid lor sys_chroot; effective = setuid lor setgid lor sys_chroot;
    no_new_privs = false; identity = Vfs.new_file ~mode:0o100444 "";
  }
  let initial = lazy (Vfs.new_file ~mode:0o100444 "")
  let lookup = Members.find_opt members
  let attach = Members.replace members
  let threads p = List.fold_left (fun n t -> if t.alive then n + 1 else n)
      0 p.process_state.Process.proc_threads
  let visible = Option.value ~default:overflow

  let make_child ?parent () =
    let child = new_proc ?parent () in
    (match parent, Lwt.get pending with
     | Some p, Some (creator, ns, new_pid) when p == creator ->
       attach child ns;
       if new_pid then begin
         let space = {node = Vfs.new_file ~mode:0o100444 ""; next=2} in
         Members.replace processes child {global=child.process_state.Process.proc_pid; local=1; space=Some space}
       end
     | Some p, _ ->
       (match lookup p, (ids p).space, Lwt.get fs_child with
        | Some ns, Some space, Some owner when owner == p ->
          attach child {ns with fs=ns.fs};
          let local = space.next in
          space.next <- local + 1;
          Members.replace processes child {global=child.process_state.Process.proc_pid; local; space=Some space}
        | _ -> Option.iter (attach child) (lookup p))
     | _ -> ());
    child
end

let new_proc = Browser_userns.make_child
