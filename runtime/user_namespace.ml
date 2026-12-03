(* A restricted single-ID user namespace. Membership is attached before the
   first child instruction. Neither descriptors nor UID mappings grant rights
   over a process in another namespace. *)
module Browser_userns = struct
  include Browser_identity.Layout
  let flag = Browser_identity.flag
  let pid_flag = Browser_identity.pid_flag
  let setgid = Browser_identity.setgid
  let setuid = Browser_identity.setuid
  let sys_chroot = Browser_identity.sys_chroot
  let sys_admin = Browser_identity.sys_admin
  module Members = Ephemeron.K1.Make(struct
    type t = proc
    let equal = (==)
    let hash p = p.process_state.Process.proc_pid
  end)
  let members : ns Members.t = Members.create 16
  let processes : pid Members.t = Members.create 16
  let ids p = match Members.find_opt processes p with
    | Some id -> id
    | None -> Browser_identity.host_pid p.process_state.Process.proc_pid
  let pid_for receiver sender =
    Browser_identity.pid_for (==) (ids receiver).space sender.space
      (Browser_identity.global_pid sender) sender.local sender.ancestors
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
  let allowed_clone = Browser_identity.allowed_clone
  let boot_pid_ns = lazy (Vfs.new_file ~mode:0o100444 "")
  let pending : (proc * ns * bool) Lwt.key = Lwt.new_key ()
  let fresh ?(fs={root=None}) ?(pid_admin=false) depth uid gid deny_groups =
    Browser_identity.fresh fs pid_admin depth uid gid deny_groups (Vfs.new_file ~mode:0o100444 "")
  let initial = lazy (Vfs.new_file ~mode:0o100444 "")
  let lookup = Members.find_opt members
  let attach = Members.replace members
  let threads p = List.fold_left (fun n t -> if t.alive then n + 1 else n)
      0 p.process_state.Process.proc_threads
  let visible = Browser_identity.visible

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
       Option.iter (Members.replace processes child)
         (Browser_identity.child_pid child.process_state.Process.proc_pid levels)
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
