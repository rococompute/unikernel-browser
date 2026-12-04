"""Build the experimental ELF ownership kernel from the existing browser build tree."""
import argparse
import contextlib
import fcntl
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILD = ROOT / "_build"
TREE = BUILD / "kykeon"
OUTPUT = BUILD / "elf-ownership"
PATCH = HERE / "staged-kernel.patch"
TOOL = os.environ.get("SOMA", str(ROOT.parent / "soma/_build/install/default/bin/soma"))
OPAM = ["opam", "exec", "--switch=" + os.environ.get("KYKEON_SWITCH", "kykeon"), "--"]


def stage_best_fit(scratch):
    kykeon = Path(os.environ.get("KYKEON", ROOT.parent / "kykeon"))
    for name in ("allocator.soma", "allocator.exp"):
        shutil.copyfile(kykeon / "soma" / name, scratch / name)
    subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", HERE / "best-fit.patch"],
                   cwd=scratch, check=True)
    source = scratch / "allocator.soma"
    generated = scratch / "best-fit"
    subprocess.run([*OPAM, TOOL, "verify", source], check=True)
    subprocess.run([*OPAM, TOOL, "extract", source, "-o", generated], check=True)
    # The staged allocator also exports Kykeon's range accessor. Replace only
    # the extracted selection function so its other entry points are preserved.
    module = Path("lx/allocator_policy.ml")
    text = (TREE / module).read_text()
    extracted = (generated / "prog.ml").read_text()
    start = "let allocation align size xs ="
    end = "(** val is_free :"
    if any(body.count(key) != 1 for body in (text, extracted) for key in (start, end)):
        raise ValueError("Cannot locate the allocator selection function")
    (scratch / module).write_text(text[:text.index(start)] +
                                  extracted[extracted.index(start):extracted.index(end)] +
                                  text[text.index(end):])
    return module


def stage_shared_lookup(scratch):
    source = scratch / "shared_witness.soma"
    shutil.copyfile(HERE / source.name, source)
    shutil.copyfile(HERE / "shared_witness.exp", source.with_suffix(".exp"))
    generated = scratch / "shared-lookup"
    subprocess.run([*OPAM, TOOL, "verify", source], check=True)
    subprocess.run([*OPAM, TOOL, "extract", source, "-o", generated], check=True)
    assembly = (generated / "shared_witness.assembly").read_text()
    module = Path("lx/kernel_syscall_providers.ml")
    text = (TREE / module).read_text()
    previous = """(unmap_with (Obj.magic unmap)
      (flatten_with (Obj.magic flatten) (Obj.magic append) (Obj.magic fold)
        shared_maps shared_ranges)
      (Obj.magic map_munmap0) mapping_effects0 (Obj.magic map))"""
    replacement = """(fun arg process ->
      unmap_with (Obj.magic unmap)
        (fun () -> shared_witness (Obj.magic fold) shared_maps (arg 0))
        (Obj.magic map_munmap0) mapping_effects0 (Obj.magic map) arg process)"""
    if text.count(previous) != 1:
        raise ValueError("Cannot locate the shared unmap provider")
    (scratch / module).write_text(assembly + "\n" + text.replace(previous, replacement))
    return module


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--best-fit", action="store_true",
                        help="select the smallest fitting free run in the Soma allocator")
    parser.add_argument("--shared-lookup", action="store_true",
                        help="look up a matching shared backing during unmap")
    parser.add_argument("--shared-lifetime", action="store_true",
                        help="experimentally reclaim expired shared-file backing")
    args = parser.parse_args()
    OUTPUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUTPUT) as tmp:
        scratch = Path(tmp)
        source = scratch / "image_lifetime.soma"
        shutil.copyfile(HERE / source.name, source)
        shutil.copyfile(HERE / "image_lifetime.exp", source.with_suffix(".exp"))
        generated = scratch / "generated"
        subprocess.run([*OPAM, TOOL, "verify", source], check=True)
        subprocess.run([*OPAM, TOOL, "extract", source, "-o", generated], check=True)
        assembly = (generated / "image_lifetime.assembly").read_text()
        paths = [Path(line.removeprefix("+++ b/")) for line in PATCH.read_text().splitlines()
                 if line.startswith("+++ b/")]
        with (BUILD / "kykeon-build.lock").open("a") as lock, contextlib.ExitStack() as restore:
            fcntl.flock(lock, fcntl.LOCK_EX)
            (scratch / "lx").mkdir()
            for path in paths:
                shutil.copyfile(TREE / path, scratch / path)
            subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", PATCH], cwd=scratch, check=True)
            module = scratch / "lx/kernel_process.ml"
            text = module.read_text()
            marker = "(* INSERT CHECKED IMAGE LIFETIME ASSEMBLY HERE *)"
            if text.count(marker) != 1:
                raise ValueError("Missing insertion point for the checked policy")
            module.write_text(text.replace(marker, assembly))
            if args.shared_lifetime:
                subprocess.run(["patch", "--batch", "--forward", "-p1", "-i",
                                HERE / "shared-backing-experiment.patch"], cwd=scratch, check=True)
            if args.best_fit:
                paths.append(stage_best_fit(scratch))
            if args.shared_lookup:
                paths.append(stage_shared_lookup(scratch))
            for path in paths:
                target = TREE / path
                restore.callback(target.write_bytes, target.read_bytes())
                shutil.copyfile(scratch / path, target)
            subprocess.run([*OPAM, "dune", "build", "--root", ".", "--profile", "release",
                            "_build/solo5/agent.hvt"], cwd=TREE, check=True)
            variants = []
            if args.best_fit:
                variants.append("best-fit")
            if args.shared_lookup:
                variants.append("shared-lookup")
            if args.shared_lifetime:
                variants.append("shared-lifetime")
            image = ("-".join(variants) or "agent") + ".hvt"
            shutil.copyfile(TREE / "_build/solo5/agent.hvt", OUTPUT / image)


if __name__ == "__main__":
    main()
