"""Check fork and threaded missing-interpreter rollback on a built guest."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
KYKEON = ROOT.parent / "kykeon"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kernel", type=Path)
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=ROOT / "_build") as tmp:
        work = Path(tmp)
        cc = ["zig", "cc", "-target", "aarch64-linux-musl", "-fPIE", "-pie", "-O2"]
        probe = HERE / "fork-failed-exec.c"
        subprocess.run([*cc, "-static", probe, "-o", work / "probe"], check=True)
        subprocess.run([*cc, "-dynamic", "-Wl,--dynamic-linker=/missing-interpreter",
                        probe, "-o", work / "incomplete"], check=True)
        for program, source in (("threads", "thread-failed-exec.c"), ("mixed", "thread-replace.c")):
            subprocess.run([*cc, "-static", "-pthread", HERE / source, "-o", work / program],
                           check=True)
        disk = work / "disk.tar"
        programs = ("probe", "incomplete", "threads", "mixed")
        subprocess.run([KYKEON / "scripts/mkrootfs.sh", disk,
                        *(f"{work / name}=/usr/bin/{name}" for name in programs)], check=True)
        fork_marker = "parent and child retained their private bytes"
        thread_marker = "both threads completed eight rounds"
        for command, marker in ((r"probe\ control", fork_marker), ("probe", fork_marker),
                                (r"threads\ control", thread_marker),
                                (r"threads\ race-enoexec", thread_marker),
                                ("mixed", "replacement image executed")):
            result = subprocess.run([
                "python3", KYKEON / "scripts/run-hvt-offline.py", "service", ROOT / "_build/solo5-hvt",
                "--mem=4096", f"--block:rootfs={disk}", "--", options.kernel.resolve(),
                "--ipv4=192.0.2.1/32", "--ipv4-only=true", f"--cmd=/usr/bin/{command}",
                "--console=raw", "--stdin-null", "--timeout=20",
            ], env={**os.environ, "SOLO5_HVT_READONLY_BLOCK": "rootfs"},
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
            print(command, result.returncode, flush=True)
            if result.returncode or marker not in result.stdout:
                raise SystemExit(result.stdout)


if __name__ == "__main__":
    main()
