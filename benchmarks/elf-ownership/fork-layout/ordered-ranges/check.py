"""Run the allocator differential test against the staged browser kernel."""
from pathlib import Path
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
project = here.parents[3]
kernel = project / "_build/kykeon/lx"

with tempfile.TemporaryDirectory() as directory:
    stage = Path(directory)
    (stage / "lx").mkdir()
    policy = stage / "lx/allocator_policy.ml"
    shutil.copyfile(kernel / policy.name, policy)
    subprocess.run(["patch", "-p1", "-i", here / "cache.patch"], cwd=stage, check=True)
    text = policy.read_text()
    marker = "let cut =\n  let module Checked"
    if text.count(marker) != 1:
        raise ValueError("Cannot locate the original general cut")
    policy.write_text(text.replace(marker, "let reference_cut = cut\n\n" + marker))
    shutil.copyfile(kernel / "uint63.ml", policy.parent / "uint63.ml")
    shutil.copyfile(here / "check.ml", policy.parent / "check.ml")
    # These two type aliases are the only Soma_effect declarations the policy uses.
    (policy.parent / "soma_effect.ml").write_text(
        "type ('a, 'b) callback = 'a -> 'b\ntype 'a entry = 'a\n"
    )
    subprocess.run(
        ["opam", "exec", "--switch=kykeon", "--", "ocamlopt", "-w", "-a",
         "uint63.ml", "soma_effect.ml", policy.name, "check.ml", "-o", "check"],
        cwd=policy.parent, check=True,
    )
    subprocess.run([policy.parent / "check"], check=True)
