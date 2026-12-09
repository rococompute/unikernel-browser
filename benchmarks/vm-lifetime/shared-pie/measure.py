"""Compare fresh calculator runs of two prebuilt kernels on macOS."""
import argparse
import csv
import os
from pathlib import Path
import runpy
import subprocess
import sys
import threading

project = Path(__file__).resolve().parents[3]
sampler = runpy.run_path(str(project / 'benchmarks/elf-ownership/frame-discard/cadence/sample-footprint.py'))


def measure(kernel, memory):
    existing = sampler['vm_pids']('solo5-hvt')
    done = threading.Event()
    samples, errors = [], []
    observer = threading.Thread(target=sampler['sample_process'],
                                args=('solo5-hvt', existing, done, samples, errors))
    observer.start()
    try:
        result = subprocess.run([project / 'scripts/run'],
                                env=dict(os.environ, BROWSER_IMAGE=str(kernel.resolve()),
                                         BROWSER_MEMORY_MIB=str(memory)),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=75)
        if (result.returncode or b'<output>42</output>' not in result.stdout
                or b'solo5_exit(0)' not in result.stdout):
            raise RuntimeError(result.stdout[-3000:].decode(errors='replace'))
    finally:
        done.set()
        observer.join()
    if errors:
        raise errors[0]
    if not samples:
        raise RuntimeError('Could not sample the Solo5 tender')
    return round(max(sample[2] for sample in samples), 1)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dense', type=Path)
    parser.add_argument('shared', type=Path)
    args = parser.parse_args()
    writer = csv.writer(sys.stdout, lineterminator='\n')
    writer.writerow(['round', 'build', 'guest_mib', 'peak_tender_mib'])
    configurations = [('dense', args.dense, 2048), ('shared', args.shared, 1024)]
    for trial in range(4):
        order = configurations if trial % 2 == 0 else reversed(configurations)
        for name, kernel, memory in order:
            writer.writerow([trial + 1, name, memory, measure(kernel, memory)])
            sys.stdout.flush()
