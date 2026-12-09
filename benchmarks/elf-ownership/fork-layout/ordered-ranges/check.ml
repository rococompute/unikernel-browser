open Allocator_policy

let () =
  let rng = Random.State.make [|733|] in
  let bounded = Random.State.int rng in
  let word () = match bounded 12 with
    | 0 -> min_int | 1 -> max_int | 2 -> -1 | _ -> bounded 1024 in
  let chain = ref [] in
  for i = 1 to 100_000 do
    if i mod 7 = 1 then begin
      let n = bounded 48 in
      chain := List.init n (fun j ->
        let start, len = if i mod 3 = 0 then word (), word ()
                         else j * 20, 1 + bounded 20 in
        {start; len; dirty = Random.State.bool rng})
    end;
    let lo = word () in
    let hi = if i mod 4 = 0 then word () else lo + 1 + bounded 64 in
    let original = reference_cut lo hi !chain in
    let candidate = cut lo hi !chain in
    if candidate <> original then failwith "allocator cut differed";
    chain := fst candidate;
    if i mod 113 = 0 then Gc.full_major ()
  done;
  print_endline "Matched all 100000 range cuts"
