(* A restricted single-ID user namespace. Membership is attached before the
   first child instruction. Neither descriptors nor UID mappings grant rights
   over a process in another namespace. *)
module Browser_userns = struct
  let flag = 0x10000000
  let overflow = 65534
  let setgid = 1 lsl 6
  let setuid = 1 lsl 7
  let sys_chroot = 1 lsl 18
  let sys_admin = 1 lsl 21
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
  type pid = { global : int; local : int; space : pid_space option; ancestors : (pid_space * int) list }
  let processes : pid Members.t = Members.create 16
  let ids p = match Members.find_opt processes p with
    | Some id -> id
    | None -> let n = p.process_state.Process.proc_pid in {global=n; local=n; space=None; ancestors=[]}
  let pid_for receiver sender = match (ids receiver).space, sender.space with
    | None, _ -> sender.global
    | Some a, Some b when a == b -> sender.local
    | Some a, _ -> (match List.find_opt (fun (space, _) -> space == a) sender.ancestors with
      | Some (_, n) -> n | None -> 0)
  module Threads = Ephemeron.K1.Make(struct
    type t = thread
    let equal = (==)
    let hash t = t.tid
  end)
  let tids = Threads.create 16
  let thread_id th = match Threads.find_opt tids th with
    | Some tid -> tid
    | None -> (ids th.proc).local
  let local_child parent local =
    Hashtbl.fold (fun global child found ->
      if child.process_state.Process.proc_ppid = (ids parent).global &&
         pid_for parent (ids child) = local then Some global else found) procs None
  let pid_flag = 0x20000000
  let allowed_clone flags = flags = flag lor 17 || flags = flag lor pid_flag lor 17
  let boot_pid_ns = lazy (Vfs.new_file ~mode:0o100444 "")
  let pending : (proc * ns * bool) Lwt.key = Lwt.new_key ()
  let fresh ?(fs={root=None}) ?(pid_admin=false) depth uid gid deny_groups =
    let caps = setuid lor setgid lor sys_chroot lor (if pid_admin then sys_admin else 0) in
    { fs;
    parent_uid = uid; parent_gid = gid; depth; uid = None; gid = None;
    deny_groups; permitted = caps; effective = caps;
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
       let parent_id = ids p in
       let allocate space =
         let n = space.next in space.next <- n + 1; space, n in
       let inherited = match parent_id.space with
         | None -> []
         | Some space -> List.map allocate (space :: List.map fst parent_id.ancestors) in
       let levels = if new_pid then
           ({node=Vfs.new_file ~mode:0o100444 ""; next=2}, 1) :: inherited
         else inherited in
       (match levels with
        | [] -> ()
        | (space,local) :: ancestors ->
          Members.replace processes child {global=child.process_state.Process.proc_pid;
                                            local; space=Some space; ancestors})
     | Some p, _ -> Option.iter (attach child) (lookup p)
     | _ -> ());
    child
end

let new_proc = Browser_userns.make_child

(* Namespace init owns the lifetime of every process visible inside it. *)
let proc_exit p status =
  let open Browser_userns in
  let id = ids p in
  (match id.space with
   | Some space when p.process_state.Process.proc_status = None ->
     if id.local = 1 then
       Hashtbl.iter (fun _ child ->
         if child != p && pid_for p (ids child) > 0 then proc_exit child 9) procs
     else
       let init = Hashtbl.fold (fun _ candidate found ->
         let other = ids candidate in
         match other.space with
         | Some s when s == space && other.local = 1 -> Some other.global
         | _ -> found) procs None in
       Option.iter (fun parent -> Hashtbl.iter (fun _ child ->
         if child.process_state.Process.proc_ppid = id.global then
           child.process_state <- {child.process_state with Process.proc_ppid=parent}) procs) init
   | _ -> ());
  proc_exit p status
