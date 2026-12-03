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
  let ids = Browser_pid.ids (Members.find_opt processes)
  let pid_for = Browser_pid.visible_id ids
  module Threads = Ephemeron.K1.Make(struct
    type t = thread
    let equal = (==)
    let hash t = t.tid
  end)
  let tids = Threads.create 16
  let thread_id = Browser_pid.tid ids (Threads.find_opt tids)
  let local_child = Browser_pid.local_child ids procs pid_for
  let allowed_clone = Browser_identity.allowed_clone
  let boot_pid_ns = lazy (Vfs.new_file ~mode:0o100444 "")
  let pending : (proc * ns * bool) Lwt.key = Lwt.new_key ()
  let fresh ?(fs={root=None}) ?(pid_admin=false) depth uid gid deny_groups =
    Browser_identity.fresh fs pid_admin depth uid gid deny_groups (Vfs.new_file ~mode:0o100444 "")
  let initial = lazy (Vfs.new_file ~mode:0o100444 "")
  let lookup = Members.find_opt members
  let attach = Members.replace members
  let threads = Browser_pid.threads
  let visible = Browser_identity.visible

  let make_child ?parent () =
    Browser_pid.inherit_child ids pending lookup attach (Members.replace processes)
      (fun owner -> new_proc ?parent:owner ()) parent
end

let new_proc = Browser_userns.make_child

(* Namespace init owns the lifetime of every process visible inside it. *)
let proc_exit = Browser_pid.retire Browser_userns.ids procs Browser_userns.pid_for proc_exit
