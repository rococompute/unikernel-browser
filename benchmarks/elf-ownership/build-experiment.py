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


def stage_placement(scratch, recycled, streaming, policy_patch):
    kykeon = Path(os.environ.get("KYKEON", ROOT.parent / "kykeon"))
    for name in ("allocator.soma", "allocator.exp"):
        shutil.copyfile(kykeon / "soma" / name, scratch / name)
    subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", HERE / policy_patch],
                   cwd=scratch, check=True)
    if streaming:
        subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", HERE / "stream-fit.patch"],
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
    fit = extracted[extracted.index(start):extracted.index(end)]
    paths = [module]
    if recycled:
        original = text[text.index(start):text.index(end)]
        fit = (original.replace("let allocation ", "let original_allocation ", 1) +
               fit.replace("let allocation ", "let best_fit_allocation ", 1) +
               """let reuse_reclaimed_ranges = ref false
let enable_reclaimed_fit () = reuse_reclaimed_ranges := true
let allocation align size xs =
  if !reuse_reclaimed_ranges then best_fit_allocation align size xs
  else original_allocation align size xs

""")
        interface = Path("lx/allocator_policy.mli")
        (scratch / interface).write_text((TREE / interface).read_text() +
                                         "\nval enable_reclaimed_fit : unit -> unit\n")
        paths.append(interface)
        kernel = scratch / "lx/kernel.ml"
        content = kernel.read_text()
        marker = "previous_size := Hashtbl.length files;"
        if content.count(marker) != 1:
            raise ValueError("Cannot locate the shared backing sweep")
        kernel.write_text(content.replace(marker,
                          "if !bytes > 0 then Allocator_policy.enable_reclaimed_fit ();\n    " + marker))
    (scratch / module).write_text(text[:text.index(start)] + fit + text[text.index(end):])
    return paths


def stage_reuse_merge(scratch):
    source_dir = scratch / "reuse-merge"
    source_dir.mkdir()
    kykeon = Path(os.environ.get("KYKEON", ROOT.parent / "kykeon"))
    for name in ("allocator.soma", "allocator.exp"):
        shutil.copyfile(kykeon / "soma" / name, source_dir / name)
    subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", HERE / "reuse-merge.patch"],
                   cwd=source_dir, check=True)
    source = source_dir / "allocator.soma"
    output = source_dir / "generated"
    subprocess.run([*OPAM, TOOL, "verify", source], check=True)
    subprocess.run([*OPAM, TOOL, "extract", source, "-o", output], check=True)
    module = Path("lx/allocator_policy.ml")
    staged = scratch / module
    text = (staged if staged.exists() else TREE / module).read_text()
    extracted = (output / "prog.ml").read_text()
    start = "(** val release :"
    changed = "(** val merge_changes :"
    end = "(** val clipped :"
    if any(body.count(key) != 1 for body, key in
           ((text, start), (text, end), (extracted, changed), (extracted, end))):
        raise ValueError("Cannot locate the extracted allocator release")
    staged.write_text(text[:text.index(start)] + extracted[extracted.index(changed):extracted.index(end)] +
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


def stage_pressure_collection(scratch, on_growth):
    kernel = scratch / "lx/kernel.ml"
    source = kernel.read_text()
    marker = "if result > 0 then ignore (Shared_backings.sweep ());"
    if source.count(marker) != 1:
        raise ValueError("Cannot locate the wait-triggered backing sweep")
    # This hook only runs when the registry is due for a sweep. A major
    # collection makes unreachable weak references observable to that sweep.
    if on_growth:
        anchor = "let dispatch_before_shared_tracking = syscall"
        if source.count(anchor) != 1:
            raise ValueError("Cannot locate the shared backing dispatcher")
        source = source.replace(anchor, "let next_heap_check = ref 0\n" + anchor)
        # An arm64 OCaml heap word is eight bytes. Start at 192 MiB, then
        # require another 32 MiB of heap growth before the next collection.
        trigger = ("if heap >= 25165824 && heap >= !next_heap_check then begin\n"
                   "          next_heap_check := heap + 4194304;")
    else:
        trigger = "if heap >= 8388608 then begin"
    hook = """if result > 0 then begin
        let heap = (Gc.quick_stat ()).heap_words in
        """ + trigger + """
          let started = Mirage_mtime.elapsed_ns () in
          Gc.full_major ();
          Printf.printf "HEAPGUARD %d %Ld\\n%!" heap (Int64.sub (Mirage_mtime.elapsed_ns ()) started)
        end;
        ignore (Shared_backings.sweep ())
      end;"""
    kernel.write_text(source.replace(marker, hook))


def stage_indexed_wait(scratch):
    upstream = Path(os.environ.get("KYKEON", ROOT.parent / "kykeon")) / "soma"
    for name in ("kernel_process_calls.soma", "kernel_process_calls.exp", "kernel_policy.soma",
                 "kernel_policy.exp", "process_wait_protocol.definition"):
        shutil.copyfile(upstream / name, scratch / name)
    subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", ROOT / "soma/wait-pid.patch"],
                   cwd=scratch, check=True)
    source = scratch / "kernel_process_calls.soma"
    generated = scratch / "indexed-wait"
    subprocess.run([*OPAM, TOOL, "verify", source], check=True)
    subprocess.run([*OPAM, TOOL, "extract", source, "-o", generated], check=True,
                   env={**os.environ, "SOMA_OCAML_BINDINGS_MODULE": "Kernel_process_calls_bindings"})
    paths = []
    for suffix in ("ml", "mli"):
        path = Path(f"lx/kernel_process_calls.{suffix}")
        shutil.copyfile(generated / f"prog.{suffix}", scratch / path)
        paths.append(path)
    return paths


def stage_direct_wait_plan(scratch):
    upstream = Path(os.environ.get("KYKEON", ROOT.parent / "kykeon")) / "soma"
    source = scratch / "wait-policy"
    source.mkdir()
    for name in ("kernel_wait.soma", "kernel_wait.exp", "kernel_wait_native.definition",
                 "kernel_policy.soma", "kernel_policy.exp", "process_wait_protocol.definition"):
        shutil.copyfile(upstream / name, source / name)
    subprocess.run(["patch", "--batch", "--forward", "-p2", "-i", HERE / "direct-wait-plan.patch"],
                   cwd=source, check=True)
    generated = source / "generated"
    subprocess.run([*OPAM, TOOL, "verify", source / "kernel_wait.soma"], check=True)
    subprocess.run([*OPAM, TOOL, "extract", source / "kernel_wait.soma", "-o", generated],
                   env={**os.environ, "SOMA_OCAML_BINDINGS_MODULE": "Kernel_wait_bindings"}, check=True)
    paths = []
    for src, dest in (("prog.ml", "kernel_wait.ml"), ("prog.mli", "kernel_wait.mli"),
                      ("kernel_wait_bindings.ml", "kernel_wait_bindings.ml")):
        path = Path("lx") / dest
        shutil.copyfile(generated / src, scratch / path)
        paths.append(path)
    return paths


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    placement = parser.add_mutually_exclusive_group()
    placement.add_argument("--dirty-placement", choices=("exact", "any"),
                           help="try a matching recycled range before ordinary placement")
    placement.add_argument("--best-fit", action="store_true",
                        help="select the smallest fitting free run in the Soma allocator")
    placement.add_argument("--stream-fit", action="store_true",
                           help="choose the same best fit in a single pass over the free ranges")
    placement.add_argument("--recycled-fit", action="store_true",
                           help="enable best fit after the first successful backing reclamation")
    parser.add_argument("--reuse-merge", action="store_true",
                        help="reuse unmodified free ranges during coalescing")
    parser.add_argument("--shared-lookup", action="store_true",
                        help="look up a matching shared backing during unmap")
    parser.add_argument("--shared-lifetime", action="store_true",
                        help="experimentally reclaim expired shared-file backing")
    collection = parser.add_mutually_exclusive_group()
    collection.add_argument("--collect-under-pressure", action="store_true",
                        help="collect the managed heap before due backing sweeps above 64 MiB")
    collection.add_argument("--collect-on-heap-growth", action="store_true",
                            help="collect on due sweeps at 192 MiB and each additional 32 MiB of heap")
    parser.add_argument("--idle-discard", action="store_true",
                        help="request host reclamation after every 16 successful init waits")
    parser.add_argument("--discard-idle-frames", action="store_true",
                        help="also return unused private-frame chunks every fourth successful init wait")
    cadence = parser.add_mutually_exclusive_group()
    cadence.add_argument("--discard-interval", type=int, metavar="WAITS",
                        help="sweep both low memory and idle frames every WAITS successful init waits")
    cadence.add_argument("--low-discard-interval", type=int, metavar="WAITS",
                        help="sweep low memory every WAITS successful init waits")
    parser.add_argument("--indexed-wait", action="store_true",
                        help="use a PID lookup for positive wait selectors")
    parser.add_argument("--direct-wait-plan", action="store_true",
                        help="interpret readiness waits directly across wakeups")
    parser.add_argument("--timer-sweep", action="store_true",
                        help="periodically remove canceled timers from the scheduler queue")
    parser.add_argument("--archive-alias", action="store_true",
                        help="enable the experimental immutable archive mapping ABI")
    args = parser.parse_args()
    low_interval = args.low_discard_interval
    if args.discard_interval is not None:
        low_interval = args.discard_interval
        args.discard_idle_frames = True
    if low_interval is not None:
        if not 1 <= low_interval < (1 << 62):
            parser.error("discard interval must fit a positive OCaml int")
        args.idle_discard = True
    if args.discard_idle_frames:
        args.idle_discard = True
    if args.idle_discard and args.archive_alias:
        parser.error("--idle-discard and --archive-alias use different ABIs for hypercall 12")
    if args.idle_discard and not args.shared_lifetime:
        parser.error("--idle-discard requires --shared-lifetime")
    if args.collect_on_heap_growth and not args.shared_lifetime:
        parser.error("--collect-on-heap-growth requires --shared-lifetime")
    if args.collect_under_pressure and not args.shared_lifetime:
        parser.error("--collect-under-pressure requires --shared-lifetime")
    if args.recycled_fit and not args.shared_lifetime:
        parser.error("--recycled-fit requires --shared-lifetime")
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
        paths.append(Path("lx/kernel_image_provider.ml"))
        with (BUILD / "kykeon-build.lock").open("a") as lock, contextlib.ExitStack() as restore:
            fcntl.flock(lock, fcntl.LOCK_EX)
            (scratch / "lx").mkdir()
            for path in paths:
                shutil.copyfile(TREE / path, scratch / path)
            subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", PATCH], cwd=scratch, check=True)
            # The extractor emits different enclosing continuations across versions.
            # Both pass this same range provider to the release callback.
            provider = scratch / "lx/kernel_image_provider.ml"
            body = provider.read_text()
            original = "Obj.magic release memory effects0 ranges"
            if body.count(original) != 1:
                raise ValueError("Expected one image release range provider")
            body = body.replace(original, "Obj.magic release memory effects0 (fun p -> "
                                "let state=p.Kernel_proc_layout.Layout.process_state in "
                                "Kernel_process.retire_generation state.proc_pid (Obj.magic ranges p))")
            provider.write_text(body)
            module = scratch / "lx/kernel_process.ml"
            text = module.read_text()
            marker = "(* INSERT CHECKED IMAGE LIFETIME ASSEMBLY HERE *)"
            if text.count(marker) != 1:
                raise ValueError("Missing insertion point for the checked policy")
            module.write_text(text.replace(marker, assembly))
            if args.shared_lifetime:
                subprocess.run(["patch", "--batch", "--forward", "-p1", "-i",
                                HERE / "shared-backing-experiment.patch"], cwd=scratch, check=True)
            if args.collect_under_pressure or args.collect_on_heap_growth:
                stage_pressure_collection(scratch, args.collect_on_heap_growth)
            if args.idle_discard:
                stubs = Path("lx/lx_stubs.c")
                shutil.copyfile(TREE / stubs, scratch / stubs)
                paths.append(stubs)
                subprocess.run(["patch", "--batch", "--forward", "-p1", "-i",
                                HERE / "idle-discard-guest.patch"], cwd=scratch, check=True)
            if args.discard_idle_frames:
                subprocess.run(["patch", "--batch", "--forward", "-p1", "-i",
                                HERE / "frame-discard/idle-frames.patch"], cwd=scratch, check=True)
            if low_interval is not None:
                kernel = scratch / "lx/kernel.ml"
                source = kernel.read_text()
                policies = [(16, low_interval, "discard_free_interiors ()")]
                if args.discard_interval is not None:
                    policies.append((4, args.discard_interval, "begin"))
                for current, interval, action in policies:
                    condition = f"!completed_init_waits mod {current} = 0 then {action}"
                    if source.count(condition) != 1:
                        raise ValueError(f"Unexpected discard policy: {condition}")
                    source = source.replace(condition,
                                            f"!completed_init_waits mod {interval} = 0 then {action}")
                kernel.write_text(source)
            if args.best_fit or args.recycled_fit or args.stream_fit or args.dirty_placement:
                policy_patch = {"exact": "exact-dirty-placement.patch", "any": "dirty-placement.patch",
                                None: "best-fit.patch"}[args.dirty_placement]
                paths.extend(stage_placement(scratch, args.recycled_fit, args.stream_fit, policy_patch))
            if args.reuse_merge:
                allocator = stage_reuse_merge(scratch)
                if allocator not in paths:
                    paths.append(allocator)
            if args.shared_lookup:
                paths.append(stage_shared_lookup(scratch))
            if args.indexed_wait:
                paths.extend(stage_indexed_wait(scratch))
            if args.direct_wait_plan:
                paths.extend(stage_direct_wait_plan(scratch))
            if args.timer_sweep:
                timer = Path("duniverse/mirage-solo5/lib/time.ml")
                (scratch / timer).parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(TREE / timer, scratch / timer)
                subprocess.run(["patch", "--batch", "--forward", "-p1", "-i", HERE / "timer-sweep.patch"],
                               cwd=scratch, check=True)
                paths.append(timer)
            if args.archive_alias:
                stubs = Path("lx/lx_stubs.c")
                if stubs not in paths:
                    shutil.copyfile(TREE / stubs, scratch / stubs)
                    paths.append(stubs)
                subprocess.run(["patch", "--batch", "--forward", "-p1", "-i",
                                HERE / "archive-alias/guest.patch"], cwd=scratch, check=True)
            for path in paths:
                target = TREE / path
                restore.callback(target.write_bytes, target.read_bytes())
                shutil.copyfile(scratch / path, target)
            subprocess.run([*OPAM, "dune", "build", "--root", ".", "--profile", "release",
                            "_build/solo5/agent.hvt"], cwd=TREE, check=True)
            variants = ["archive-alias"] if args.archive_alias else []
            if args.dirty_placement:
                variants.append("dirty-placement-" + args.dirty_placement)
            if args.best_fit:
                variants.append("best-fit")
            if args.stream_fit:
                variants.append("stream-fit")
            if args.recycled_fit:
                variants.append("recycled-fit")
            if args.reuse_merge:
                variants.append("reuse-merge")
            if args.shared_lookup:
                variants.append("shared-lookup")
            if args.shared_lifetime:
                variants.append("shared-lifetime")
            if args.collect_under_pressure:
                variants.append("pressure-collection")
            if args.collect_on_heap_growth:
                variants.append("heap-growth")
            if args.idle_discard:
                variants.append("idle-discard")
            if args.discard_idle_frames:
                variants.append("idle-frames")
            if args.discard_interval is not None:
                variants.append(f"every-{args.discard_interval}")
            elif args.low_discard_interval is not None:
                variants.append(f"low-every-{low_interval}")
            if args.indexed_wait:
                variants.append("indexed-wait")
            if args.direct_wait_plan:
                variants.append("direct-wait-plan")
            if args.timer_sweep:
                variants.append("timer-sweep")
            image = ("-".join(variants) or "agent") + ".hvt"
            shutil.copyfile(TREE / "_build/solo5/agent.hvt", OUTPUT / image)


if __name__ == "__main__":
    main()
