# Sharing Chromium's executable across guest processes

A development kernel rendered the JavaScript calculator fixture at a 1,024 MiB guest limit. Four paired fresh launches on macOS gave a median sampled peak tender footprint of 846.7 MiB, up from 511.7 MiB with the 2,048 MiB dense control. The two kernels used the same root filesystem. See [paired measurements](results.csv).

The probe lets the guest allocator choose one load address for the first large position-independent executable. Later executions of the same file use the fixed-image claim path, which reuses the read-only ranges and provides private writable segments. The probe also disables the early file-backed segment path. Leaving it enabled caused a dynamic loader assertion on a subsequent launch. A smaller private frame pool exhausted its frames during a nested fork. The recorded probe uses a fifth of the guest grant for frames.

## Reproduction on Apple Silicon

Start with the prepared Kykeon source in a normal browser build at `_build/kykeon`. For each kernel, copy that source into a separate temporary directory using `rsync -a --exclude=/_build --exclude=/.extract --exclude=/.receipts`. Apply either control.patch or probe.patch with `patch -p1` from the copy. Both patches target the generated files before applying any dense-profile overrides. From each copy run:

```sh
opam exec --switch=kykeon -- dune build --root . --profile release _build/solo5/agent.hvt
```

Copy each resulting executable to a separate path and strip the copies with `aarch64-solo5-ocaml-strip --strip-all`. From this benchmark directory run:

```sh
python3 measure.py /path/to/control.hvt /path/to/probe.hvt
```

Use the same browser rootfs and tender for both builds and avoid starting unrelated tender processes while sampling. The harness alternates launch order and requires calculator output 42 and a successful guest exit. Remove both temporary builds and kernel copies after collecting the CSV.

These runs exercise startup and rendering for one VM at a time. They do not measure simultaneous idle capacity, CDP sessions, or isolation between processes. Before adopting shared executable claims, validate immutable file-backed pages across exec and fork, private writable pages, and address ownership after exit.
