module Browser_credentials = struct
  open Browser_userns
  type control = Uid | Gid | Groups
  module Handles = Ephemeron.K1.Make(struct
    type t = obj
    let equal = (==)
    let hash _ = 0
  end)
  let controls = Handles.create 8
  let proc_dir = lazy (Vfs.mk (Vfs.Dir (Hashtbl.create 0)) 0o40555)
  let path th =
    let a = reg th in
    let path = Guest.cstring (a 1) in
    let cwd = if not (Filename.is_relative path) || s32 (a 0) = -100 then
        th.proc.process_state.Process.proc_cwd
      else match get_fd th.proc (s32 (a 0)) with
        | Some { obj = { k = Dirh _; opath; _ }; _ } -> opath
        | _ -> raise (Vfs.Err 9) in
    Vfs.normalize ~cwd path

  let field = function
    | "/proc/self/uid_map" -> Some Uid | "/proc/self/gid_map" -> Some Gid
    | "/proc/self/setgroups" -> Some Groups | _ -> None

  let content ns = function
    | Groups -> if ns.deny_groups then "deny\n" else "allow\n"
    | Uid | Gid as key ->
      let inside, outside = if key = Uid then ns.uid, ns.parent_uid else ns.gid, ns.parent_gid in
      match inside with None -> "" | Some id -> Printf.sprintf "%d %d 1\n" id outside

  let install_map ns key text =
    let mapping, parent, capability =
      if key = Uid then ns.uid, ns.parent_uid, setuid else ns.gid, ns.parent_gid, setgid in
    if mapping <> None || ns.effective land capability = 0 || (key = Gid && not ns.deny_groups)
    then -1 else
    let words = String.split_on_char ' ' (String.trim text) |> List.filter ((<>) "") in
    let decimal s = s <> "" && String.for_all (fun c -> c >= '0' && c <= '9') s in
    match words with
    | [a; b; "1"] when decimal a && decimal b ->
      (match int_of_string_opt a, int_of_string_opt b with
       | Some id, Some outside when id < 0xffffffff && outside = parent ->
         (if key = Uid then ns.uid <- Some id else ns.gid <- Some id); String.length text
       | _ -> -1)
    | _ -> -22

  let control_io th ns nr file key =
    let a = reg th in
    let size = a 2 in
    if nr = 63 then
      if file.fl land 3 = 1 then -9 else
      let text = content ns key in
      let count = min size (max 0 (String.length text - file.pos)) in
      if count < 0 then -22 else begin
        if count > 0 then Guest.poke (a 1) (String.sub text file.pos count);
        file.pos <- file.pos + count; count
      end
    else if file.fl land 3 = 0 then -9
    else if file.pos <> 0 || size <= 0 || size > 4095 then -22 else
    let text = Guest.peek (a 1) size in
    let result = match key with
      | Groups when String.trim text <> "deny" -> -22
      | Groups when ns.gid <> None || ns.effective land setgid = 0 -> -1
      | Groups -> ns.deny_groups <- true; size
      | Uid | Gid -> install_map ns key text in
    if result > 0 then file.pos <- result;
    result

  let capability th ns nr =
    let a = reg th in
    let hdr = a 0 and data = a 1 in
    if Guest.get_u32 hdr <> 0x20080522 then
      (Guest.set_u32 hdr 0x20080522; -22)
    else if Guest.get_u32 (hdr + 4) <> 0 && Guest.get_u32 (hdr + 4) <> th.tid then -1
    else if nr = 90 then begin
      Guest.memset data 0 24;
      Guest.set_u32 data ns.effective; Guest.set_u32 (data + 4) ns.permitted; 0
    end else
      let e = Guest.get_u32 data and p = Guest.get_u32 (data + 4) in
      if Guest.peek (data + 8) 16 <> String.make 16 '\000' ||
         p land (lnot ns.permitted) <> 0 || e land (lnot p) <> 0 then -1
      else (ns.effective <- e; ns.permitted <- p; 0)

  let fd_for th path flags kind =
    let f = mkobj ~fl:(flags land 3) kind in
    f.opath <- path;
    f, install_fd ~cloexec:(flags land 0x80000 <> 0) th.proc f

  let handle fallback th nr =
    let a = reg th in
    let member = lookup th.proc in
    match nr, member with
    | 220, None when a 0 = flag lor 17 ->
      let ns = fresh 1 1000 1000 false in
      Lwt.with_value pending (Some (th.proc, ns)) (fun () -> fallback th nr)
    | (48 | 56 | 79), _ when path th = "/proc/self/ns/user" ->
      let node = match member with Some ns -> ns.identity | None -> Lazy.force initial in
      (match nr with
       | 48 -> ret (if a 2 land 2 = 0 then 0 else -13)
       | 56 when a 2 land 3 = 0 -> ret (snd (fd_for th "/proc/self/ns/user" (a 2) (Reg node)))
       | 56 -> ret (-13)
       | _ -> ret (-95))
    | _, None -> fallback th nr
    | _, Some ns ->
      (* Until PID/network namespaces, exec isolation and seccomp exist, a
         user namespace is limited to credential operations and process exit. *)
      match nr with
      | 93 | 94 | 57 | 172 | 178 | 113 | 169 | 135 | 139 -> fallback th nr
      | 174 | 175 -> ret (visible ns.uid)
      | 176 | 177 -> ret (visible ns.gid)
      | 148 | 150 ->
        let id = visible (if nr = 148 then ns.uid else ns.gid) in
        for i = 0 to 2 do Guest.set_u32 (a i) id done; ret 0
      | 90 | 91 -> ret (capability th ns nr)
      | 97 when a 0 = flag ->
        (match ns.uid, ns.gid with
         | Some u, Some g when ns.depth < 32 && threads th.proc = 1 ->
           attach th.proc (fresh (ns.depth + 1) u g ns.deny_groups); ret 0
         | _ -> ret (-1))
      | 48 -> ret (if field (path th) <> None then 0 else -2)
      | 56 ->
        let name = path th and flags = a 2 in
        if name = "/proc" && flags land 3 = 0 then
          ret (snd (fd_for th name flags (Dirh (Lazy.force proc_dir, ref None))))
        else (match field name with None -> ret (-2) | Some key ->
          let f, fd = fd_for th name flags Null in
          Handles.replace controls f (ns, key); ret fd)
      | 79 when path th = "/proc/self/task" ->
        let buf = a 2 in
        Guest.memset buf 0 128;
        Guest.set_u32 (buf + 16) 0o40555;
        Guest.set_u32 (buf + 20) (2 + threads th.proc); ret 0
      | 63 | 64 ->
        (match get_fd th.proc (a 0) with None -> ret (-9) | Some fd ->
          match Handles.find_opt controls fd.obj with
          | Some (owner, key) when ns == owner -> ret (control_io th ns nr fd.obj key)
          | _ -> ret (-1))
      | _ -> ret (-1)
end
