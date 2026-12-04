"""Run the fork control and the missing-interpreter case on a built guest."""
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
        disk = work / "disk.tar"
        subprocess.run([KYKEON / "scripts/mkrootfs.sh", disk,
                        f"{work}/probe=/usr/bin/probe", f"{work}/incomplete=/usr/bin/incomplete"],
                       check=True)
        for suffix in (r"\ control", ""):
            result = subprocess.run([
                "python3", KYKEON / "scripts/run-hvt-offline.py", "service", ROOT / "_build/solo5-hvt",
                "--mem=4096", f"--block:rootfs={disk}", "--", options.kernel.resolve(),
                "--ipv4=192.0.2.1/32", "--ipv4-only=true", f"--cmd=/usr/bin/probe{suffix}",
                "--console=raw", "--stdin-null", "--timeout=20",
            ], env={**os.environ, "SOLO5_HVT_READONLY_BLOCK": "rootfs"},
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
            print("control" if suffix else "failed exec", result.returncode, flush=True)
            if result.returncode or "parent and child retained their private bytes" not in result.stdout:
                raise SystemExit(result.stdout)


if __name__ == "__main__":
    main()
