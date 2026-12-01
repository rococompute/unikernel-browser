(* A restricted single-ID user namespace. Membership is attached before the
   first child instruction. Neither descriptors nor UID mappings grant rights
   over a process in another namespace. *)
module Browser_userns = struct
  let flag = 0x10000000
  let overflow = 65534
  let setgid = 1 lsl 6
  let setuid = 1 lsl 7
  type ns = {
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
  let pending : (proc * ns) Lwt.key = Lwt.new_key ()
  let fresh depth uid gid deny_groups = {
    parent_uid = uid; parent_gid = gid; depth; uid = None; gid = None;
    deny_groups; permitted = setuid lor setgid; effective = setuid lor setgid;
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
     | Some p, Some (creator, ns) when p == creator -> attach child ns
     | Some p, _ -> Option.iter (attach child) (lookup p)
     | _ -> ());
    child
end

let new_proc = Browser_userns.make_child
