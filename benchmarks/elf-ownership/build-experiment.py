"""Build the experimental ELF ownership kernel from the existing browser build tree."""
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


def main():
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
            for path in paths:
                target = TREE / path
                restore.callback(target.write_bytes, target.read_bytes())
                shutil.copyfile(scratch / path, target)
            subprocess.run([*OPAM, "dune", "build", "--root", ".", "--profile", "release",
                            "_build/solo5/agent.hvt"], cwd=TREE, check=True)
            shutil.copyfile(TREE / "_build/solo5/agent.hvt", OUTPUT / "agent.hvt")


if __name__ == "__main__":
    main()
