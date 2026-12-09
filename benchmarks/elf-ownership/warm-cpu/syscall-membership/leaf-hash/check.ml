external candidate : int -> int -> int -> 'a -> int = "__wrap_caml_hash"
external reference : int -> int -> int -> 'a -> int = "caml_hash"

let cases = ref 0
let check count limit seed value =
  let expected = reference count limit seed value in
  let actual = candidate count limit seed value in
  if expected <> actual then failwith "hash result changed";
  incr cases

let () =
  let rng = Random.State.make [|123456|] in
  let keys = [min_int; max_int; -1; 0; 1; 1 lsl 31; -(1 lsl 32)] in
  List.iter (fun count ->
    List.iter (fun limit ->
      List.iter (fun seed ->
        List.iter (check count limit seed) keys;
        List.iter (check count limit seed) [""; "a"; "ab"; "abc"; "test"; "a\000bc"];
        check count limit seed (Some (1, "two"));
        check count limit seed [|0.0; -1.0|]
      ) keys
    ) [-1; 0; 1; 2; 255; 256; 257; max_int]
  ) [-1; 0; 1; 2; 10; max_int];
  for i = 1 to 100_000 do
    let seed = Random.State.bits64 rng |> Int64.to_int in
    let key = Random.State.bits64 rng |> Int64.to_int in
    check 10 100 seed key;
    check 10 100 seed (String.init (i mod 97) (fun _ -> Char.chr (Random.State.int rng 256)))
  done;
  Printf.printf "Matched %d hashes\n" !cases
