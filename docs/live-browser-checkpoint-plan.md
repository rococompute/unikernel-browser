# Save and restore a running Chromium unikernel

**Acceptance test.** Open a local page, type into an unsaved form, and generate a random value held only in a JavaScript closure. Save the running browser, terminate the original VM and launcher, then restore into a fresh host process. An independent controller must reconnect, read the original value, continue the same JavaScript counter, and type another character into the same form. Keep the expected value on the test host and disable page persistence in the fixture. A cold boot of the fixture must fail the continuity check.

**First target.** One local Apple Silicon Mac, one vCPU, the same macOS build, the same Solo5 tender, and byte-identical kernel and read-only root image. Deliver offline execution continuity first, then standalone CDP reconnection, then an agent-owned browser. Cross-machine migration, incremental checkpoints, and resuming a remote server's half of an established TCP connection are outside the first release.

## Where the work belongs

| Component | Existing behavior | Implementation responsibility |
|---|---|---|
| [Browser launcher](../scripts/run) and [runner](../scripts/run-hvt) | Boot Chromium with its profile under guest `/tmp`. Select a read-only root archive, block sector size and optional archive mappings. | Resolve the actual runtime artifacts and expose explicit save and restore operations. |
| [Solo5 tender build](../scripts/build-tender) | Builds the companion Solo5 checkout. Its macOS HVT backend owns the guest address space and vCPU. | Implement capture, validation and resume in `tenders/hvt`, chiefly `hvt_hvf.c`, `hvt_hvf_aarch64.c`, `hvt_user_memory.c`, and the block and network modules. |
| Kykeon browser session manager, `scripts/browser/session.py` | Owns the browser child, owner lease, access mode, viewer and DevTools relay. Viewer launches can substitute a watch-enabled root image. | Coordinate save with shutdown, recreate host endpoints, and publish readiness after restore. |
| Existing `browser-startup-checkpoint` bundle | Reboots a known kernel, tender and root image to benchmark fresh Chromium profiles. | Keep it as a cold-boot baseline. The new test must preserve live execution across processes. |

## Proposed lifecycle

Expose three distinct operations in the browser launcher: start a checkpoint-capable session, save a named session to a destination, and restore a bundle into a new session. Identify the target through a private per-session control endpoint. Keep the existing launch path as the default.

A save pauses the guest and stops the source **only after** the bundle is durably published. On a recoverable save failure, resume the original guest and return the error. Refuse to overwrite an existing bundle. Serialize save, stop and restore for the same session. For the first release, allow one active restore per bundle so two copies cannot claim the same browser identity. A failed restore releases its lease and leaves the checkpoint available for retry.

## Implementation sequence

### 1. Prove CPU and clock restoration with a tiny guest

- Inventory the exact HVF state the current tender configures and the guest uses. Include general and SIMD/FP registers, PC, processor state, exception state, translation registers, virtual counter offset and timer mask. Record which state the installed Hypervisor.framework can read and set. Keep guest physical addresses and stage-2 permissions explicit.
- Add a local control request and a wakeup for both a running vCPU and a tender blocked in poll. Let the vCPU-owning thread acknowledge the pause between completed exits, after any hypercall result and PC advance are committed. A restore must neither replay a completed hypercall nor skip its result.
- Restore RAM and mappings before registers. Enter the saved PC through a resume path that bypasses cold-boot register and page-table initialization. Freeze guest monotonic time across suspension; wall time should reflect the restore date. Verify both behaviors across a deliberate delay.
- **Gate:** In separate tender processes, resume a register-and-memory test across a computation and across a poll. Verify a pending timer fires once and an externally counted hypercall is performed once. If required architectural state cannot be reconstructed on the target platform, record the missing state and resolve that before Chromium integration.

### 2. Persist the complete browser memory layout

- Enumerate all guest-physical regions used by the real browser build. Cover boot RAM, dynamically granted user memory, protected kernel segments, and archive-backed pages exposed through external archive or block-extent mappings. Record region address, size, permissions and backing. A dump of the initial RAM allocation alone is insufficient.
- Start with full copies of mutable regions. Reference a read-only region by artifact digest and offset only when its immutability and exact mapping are established. Preserve privately modified pages even if their original backing was a file. If an optimized mapping cannot be restored yet, reject that configuration and exercise the supported mapping mode explicitly.
- Define a versioned manifest containing architecture, CPU compatibility, host/guest page sizes, memory layout, required backend features, vCPU state schema, clock policy, device configuration, and a digest and length for every payload and required artifact. Retain immutable artifacts or provide a local content-addressed resolver. Hash the actual watch-enabled archive where applicable.
- Write payloads and manifest into a private temporary directory on the destination filesystem. Sync, atomically publish, and acknowledge success only after durable publication. Validate format, compatibility, hashes, lengths, offsets and nonoverlapping ranges before running a restored vCPU. Keep captured RAM owner-readable only; it can contain cookies, credentials and page contents.
- **Gate:** Round-trip mutable, zero-filled, executable and read-only regions. Exercise truncated bundles, substituted archives, unsupported format versions, disk-full failure and interrupted writes. A failed save must leave the source usable; a failed restore must leave no running child.

### 3. Restore a real offline Chromium session

- Start Chromium once on a deterministic local fixture. Add a test probe that can inspect the live page after resume without navigating or recreating it. Capture while a renderer is alive and idle, then repeat during interaction and near a pending timer.
- Run the acceptance test at the top of this plan in a new process after verifying the old tender has exited. Also verify a second tab, renderer responsiveness, and a second save/restore cycle. Record pause duration separately from bundle-write time, bundle size, peak host memory, restore-to-interactive latency, and the equivalent cold-start baseline.
- **Gate:** Repeat the continuity test across at least ten cycles with zero state mismatches. Treat this count as a proposed engineering gate. Set performance targets from the measured baseline before adding compression or dirty-page tracking.

### 4. Reconnect CDP, networking and the viewer

- Inventory host-backed state separately from guest RAM: network queues, vmnet peer and lease, poll registrations, console pipes, viewer state and relay tokens. Quiesce host I/O at capture and define how each pending operation completes or is cancelled. Start by requiring network-idle capture if an in-flight operation has no tested recovery path.
- On restore, establish a usable guest network identity and handle stale connections explicitly. Provide a guest resume notification if the stack needs to invalidate an old lease or socket. Test DNS and a fresh HTTPS request after resume. Existing remote connections may have expired during suspension.
- Reissue viewer and relay credentials and reconnect the in-guest browser watcher. The launcher currently discovers CDP during startup; add a restore-ready handshake that also works when Chromium and the network stack are already initialized. Open a fresh CDP connection, rediscover the original page target and evaluate the saved JavaScript value. Publish the viewer only after the owner can reach it.
- **Gate:** Test the existing agent, viewer and DevTools access modes independently. Reconnect to the same page, receive a new frame, and verify old viewer credentials cannot operate the restored session.

### 5. Integrate agent-owned sessions

- Add explicit save and restore operations to the Kykeon session manager. Bind saved bundles to the owning session and its access policy. Admit restore through normal compute allocation. Coordinate save with agent exit so that cleanup cannot kill a capture halfway through publication or leave an orphaned viewer.
- A normal agent shutdown should still retire its browser. Retain a checkpoint only on an explicit save. Keep the standalone browser milestone independently usable; restoring an Agora agent's own process or conversation would be separate work.
- **Release gate:** Exercise stop during save, owner exit during restore, concurrent restore attempts, and a failed viewer reconnect followed by retry. Verify one live owner, one browser, and cleanup of temporary files, control sockets and leases. Run existing browser startup, CDP and viewer lifecycle tests alongside the new restore tests.

## First implementation task

Build the tiny-guest round trip in step 1 before designing a stable CLI or file format. Its output should be a runnable test, an inventory of restorable HVF state, and a recorded save/restore trace from two different host process IDs. That result decides whether the browser work can proceed entirely in the tender or needs a guest-side resume mechanism.
