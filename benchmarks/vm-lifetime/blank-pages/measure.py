"""Measure simultaneous about:blank CDP guests on macOS using scripts/run."""
import argparse
import base64
from contextlib import ExitStack, closing
import ctypes
import json
import os
from pathlib import Path
import re
import runpy
import signal
import subprocess
import tempfile
import time

project = Path(__file__).resolve().parents[3]
cdp = runpy.run_path(str(project / "scripts/test-cdp"))
libproc = ctypes.CDLL("/usr/lib/libproc.dylib")


def evaluate(endpoint, expression):
    pages = cdp["http"]("GET", endpoint + "/json/list", timeout=4)
    page = next(page for page in pages if page["type"] == "page" and page["url"] == "about:blank")
    connection = cdp["WebSocket"](page["webSocketDebuggerUrl"], timeout=4)
    with closing(connection.sock):
        value = connection.call(1, "Runtime.evaluate", {"expression": expression,
                                                        "returnByValue": True})
        return value["result"]["value"]


def verify(endpoint):
    if evaluate(endpoint, "document.URL") != "about:blank":
        raise RuntimeError(f"Unexpected page in {endpoint}")


def latest_frame(log, offset=0):
    with log.open("rb") as stream:
        stream.seek(offset)
        frames = re.findall(rb"AGORA_FRAME ([A-Za-z0-9+/=]+)\r?\n", stream.read())
    if not frames:
        return None
    frame = base64.b64decode(frames[-1], validate=True)
    if not (frame.startswith(b"\xff\xd8") and frame.endswith(b"\xff\xd9")):
        raise RuntimeError(f"Incomplete preview in {log.name}")
    return frame


def stop(process):
    if process.poll() is None:
        os.killpg(process.pid, signal.SIGTERM)
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()


def record(phase, groups):
    totals = {}
    rows = subprocess.check_output(["ps", "-axo", "pid=,pgid=,comm="], text=True)
    for row in rows.splitlines():
        pid, group, command = row.split(None, 2)
        if int(group) in groups:
            usage = (ctypes.c_uint64 * 64)()
            if libproc.proc_pid_rusage(int(pid), 4, ctypes.byref(usage)) != 0:
                raise RuntimeError("Could not measure process " + pid)
            name = Path(command).name
            totals[name] = totals.get(name, 0) + usage[9]
    pressure = subprocess.check_output(["memory_pressure", "-Q"], text=True)
    free = int(re.search(r"(\d+)%", pressure)[1])
    vm_stats = subprocess.check_output(["vm_stat"], text=True)
    page_bytes = int(re.search(r"page size of (\d+) bytes", vm_stats)[1])
    counters = dict(re.findall(r"^([^:\n]+):\s*(\d+)\.", vm_stats, re.MULTILINE))
    host_mib = {key: round(int(counters[key]) * page_bytes / 2**20, 2) for key in
                ("Pages wired down", "Pages occupied by compressor", "File-backed pages", "Anonymous pages")}
    stats = os.statvfs(project)
    swap = subprocess.check_output(["sysctl", "-n", "vm.swapusage"], text=True)
    print(json.dumps(dict(phase=phase, count=len(groups), pressure_free_pct=free, host_mib=host_mib,
                          swap_used_mib=float(re.search(r"used = ([\d.]+)M", swap)[1]),
                          disk_avail_gib=round(stats.f_bavail * stats.f_frsize / 2**30, 2),
                          footprint_mib={k: round(v / 2**20, 2) for k, v in totals.items()})),
          flush=True)
    return free


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("count", type=int)
    parser.add_argument("--port", type=int, default=29900)
    parser.add_argument("--settle", type=int, default=30)
    args = parser.parse_args()
    if not 1 <= args.count <= 32 or not 1 <= args.port <= 65536 - args.count or args.settle < 0:
        parser.error("use 1–32 guests, a valid port range, and a nonnegative hold time")
    groups, endpoints = set(), []
    record("before", groups)
    with tempfile.TemporaryDirectory() as directory, ExitStack() as stack:
        env = dict(os.environ, SOLO5_VMNET_POOL_DIR=directory,
                   SOLO5_VMNET_POOL_SIZE=str(args.count))
        for index in range(args.count):
            log = Path(directory) / f"guest-{index}.log"
            with log.open("w") as stream:
                process = subprocess.Popen([project / "scripts/run", "cdp", str(args.port + index)],
                                           env=env, stdout=stream, stderr=subprocess.STDOUT,
                                           start_new_session=True)
            stack.callback(stop, process)
            groups.add(process.pid)
            deadline = time.monotonic() + 45
            while True:
                output = log.read_text(errors="replace")
                match = re.search(r"CDP endpoint: (http://\S+)", output)
                if process.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError(output[-3000:])
                if match:
                    try:
                        verify(match[1])
                        break
                    except (OSError, StopIteration):
                        pass
                time.sleep(0.1)
            endpoints.append(match[1])
            for endpoint in endpoints:
                verify(endpoint)
            if record("launch", groups) < 20:
                break
        deadline = time.monotonic() + args.settle
        while deadline - time.monotonic() > 31:
            time.sleep(30)
            for endpoint in endpoints:
                verify(endpoint)
            if record("hold", groups) < 20:
                raise RuntimeError("Stopping the hold due to host memory pressure")
        time.sleep(max(0, deadline - time.monotonic()))
        for endpoint in endpoints:
            verify(endpoint)
        record("settled", groups)
        if env.get("KYKEON_BROWSER_WATCH") == "1":
            for index, endpoint in enumerate(endpoints):
                log = Path(directory) / f"guest-{index}.log"
                blank = latest_frame(log)
                if blank is None:
                    raise RuntimeError(f"Missing blank preview in {log.name}")
                offset = log.stat().st_size
                evaluate(endpoint, "document.body.style.background = 'red'")
                deadline = time.monotonic() + 8
                while time.monotonic() < deadline:
                    changed = latest_frame(log, offset)
                    if changed and changed != blank:
                        break
                    time.sleep(0.1)
                else:
                    raise RuntimeError(f"Preview did not change in {log.name}")
            record("updated", groups)
    record("after", set())


if __name__ == "__main__":
    main()
