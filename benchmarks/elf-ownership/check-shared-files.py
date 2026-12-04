"""Run shared-file lifetime checks in fresh Solo5 guests."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
KYKEON = Path(os.environ.get("KYKEON", ROOT.parent / "kykeon"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kernel", type=Path)
    parser.add_argument("--check-reclaim", action="store_true",
                        help="use the shared-lifetime variant's diagnostic checkpoints")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=ROOT / "_build") as tmp:
        probe = Path(tmp) / "probe"
        disk = Path(tmp) / "disk.tar"
        subprocess.run(["zig", "cc", "-target", "aarch64-linux-musl", "-static", "-O2",
                        HERE / "shared-file-lifetime.c", "-o", probe], check=True)
        subprocess.run([KYKEON / "scripts/mkrootfs.sh", disk, f"{probe}=/usr/bin/probe"],
                       check=True)
        with disk.open("ab") as output:
            output.write(bytes(-output.tell() % 32768))
        for mode in ("unique", "reuse", "private", "children", "inherit", "orphan", "shared-vm"):
            command = ["/usr/bin/probe", mode]
            if args.check_reclaim and mode != "inherit":
                command.append("report")
            runner = ["python3", KYKEON / "scripts/run-hvt-offline.py", "service",
                      ROOT / "_build/solo5-hvt", "--mem=4096", f"--block:rootfs={disk}",
                      "--", args.kernel.resolve(), "--ipv4=192.0.2.1/32", "--ipv4-only=true",
                      "--cmd=" + r"\ ".join(command), "--console=raw", "--stdin-null", "--timeout=25"]
            run = subprocess.run(runner, env={**os.environ, "SOLO5_HVT_READONLY_BLOCK": "rootfs"},
                                 capture_output=True, text=True, errors="replace", timeout=45)
            log = run.stdout + run.stderr
            marker = {"inherit": "inherited mapping returned 42",
                      "shared-vm": "shared VM mapping returned 42",
                      "orphan": "orphan mapping returned 42"}.get(mode, f"{mode} completed 16 mappings")
            if run.returncode or marker not in log or "solo5_exit(0)" not in log:
                raise SystemExit(f"{mode} failed\n{log}")
            if args.check_reclaim and mode == "children":
                # All 16 creators have exited. Their anonymous files have no remaining users.
                if not re.search(r"^LEASE 16 \d+ \d+ \d+ 0\r?$", log, re.MULTILINE):
                    raise SystemExit(f"Guest retained shared files after child exits\n{log}")
            print(f"{mode} passed", flush=True)


if __name__ == "__main__":
    main()
