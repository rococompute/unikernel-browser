"""Summarize Darwin VM footprint during a checkpointed repeated-launch command."""
import argparse
import csv
import ctypes
import os
import re
import subprocess
import sys
import threading
import time

MIB = 1024 ** 2
EVENT = re.compile(rb"^(REST|RESUME|RUN) (\d+)(?: (\d+))?")


def vm_pids(name):
    output = subprocess.check_output(["ps", "-axo", "pid=,comm="], text=True)
    result = set()
    for line in output.splitlines():
        fields = line.split(maxsplit=1)
        if len(fields) == 2 and os.path.basename(fields[1]) == name:
            result.add(int(fields[0]))
    return result


def sample_process(name, existing, done, samples, errors):
    read_usage = ctypes.CDLL("/usr/lib/libproc.dylib").proc_pid_rusage
    usage = (ctypes.c_uint64 * 64)()
    pid = None
    try:
        while not done.is_set():
            if pid is None:
                new = vm_pids(name) - existing
                if len(new) > 1:
                    raise RuntimeError(f"Multiple new {name} processes")
                if new:
                    pid = new.pop()
            # rusage_info_v4 contains current and lifetime peak physical footprint.
            if pid is not None and read_usage(pid, 4, ctypes.byref(usage)) == 0:
                samples.append((time.monotonic_ns(), usage[9] / MIB, usage[30] / MIB))
            done.wait(0.004)
    except Exception as error:
        errors.append(error)


def collect(command, name):
    existing = vm_pids(name)
    markers = {}
    times = {}
    samples = []
    errors = []
    done = threading.Event()
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as proc:
        observer = threading.Thread(target=sample_process,
                                    args=(name, existing, done, samples, errors))
        observer.start()
        try:
            for line in proc.stdout:
                timestamp = time.monotonic_ns()
                match = EVENT.match(line)
                if match:
                    kind, number = match[1].decode(), int(match[2])
                    # The guest's final console dump can repeat earlier markers.
                    markers.setdefault((kind, number), timestamp)
                    if kind == "RUN":
                        times.setdefault(number, int(match[3]) / 1e6)
            if proc.wait():
                raise RuntimeError(f"Benchmark exited with status {proc.returncode}")
        finally:
            if proc.poll() is None:
                proc.terminate()
            done.set()
            observer.join()
    if errors:
        raise errors[0]
    return markers, times, samples


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vm-process", required=True,
                        choices=["solo5-hvt", "com.apple.Virtualization.VirtualMachine"])
    parser.add_argument("--launches", required=True, type=int)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    options = parser.parse_args()
    command = options.command
    if command[:1] == ["--"]:
        command = command[1:]
    if not command or options.launches < 1:
        parser.error("Supply a command and a positive launch count")
    markers, times, samples = collect(command, options.vm_process)
    if set(times) != set(range(1, options.launches + 1)):
        raise RuntimeError("Incomplete series of verified browser launches")
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["launch", "browser_ms", "host_interval_ms", "samples", "first_mib",
                     "first_half_max_mib", "max_mib", "max_fraction", "last_mib", "lifetime_peak_mib"])
    for n in sorted(times):
        start = markers.get(("RESUME", n - 1), markers.get(("RUN", n - 1)))
        if start is None:
            raise RuntimeError(f"Missing start marker for launch {n}")
        end = markers["RUN", n]
        observed = [row for row in samples if start <= row[0] < end]
        if not observed:
            raise RuntimeError(f"No VM footprint samples during launch {n}")
        at, maximum, _ = max(observed, key=lambda row: row[1])
        first_half = [row[1] for row in observed if row[0] < (start + end) // 2]
        writer.writerow([n, times[n], (end - start) / 1e6, len(observed), observed[0][1],
                         max(first_half, default=""), maximum, (at - start) / (end - start),
                         observed[-1][1], observed[-1][2]])


if __name__ == "__main__":
    main()
