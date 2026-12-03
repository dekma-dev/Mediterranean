# GPU admission before input - 2026-12-03

## Runtime change

Previously the interactive loop sampled input, advanced Game and audio, then
called BeginFrame. A full two-slot GPU queue could block there after input and
gameplay state were already captured. Its blocking wait also prevented the
window owner from processing messages.

The engine now checks capacity after the presentation deadline and before input
sampling or simulation-clock admission. Pending capacity waits on the completion
event and native message queue. Every blocking wait returns to the outer bounded
message pump, even when GPU completion wins. Focus, close, modal cancellation
and graphics recovery are rechecked before consuming input. Keyboard edges stay
in their bounded accumulator until an admitted frame.

Viewport resizing also precedes input sampling. Tick retains its resize fallback
for direct callers and F11 requests. Renderer admission is valid only while
idle; it does not begin a frame, clear targets or advance gameplay. Device
removal is checked before and after a completed GPU event. Ordinary BeginFrame
callers retain the blocking compatibility path.

The same two-slot queue and event lifetimes remain intact. Each admission
attempt makes one nonblocking check, followed by a native sleeping wait if
needed. There is no GPU busy-spin or new worker. The 60/30 Hz presentation
ceilings, VSync, 50 ms simulation cap and bounded 1/120 s substeps are unchanged.
No added interpolation delays the current variable-step simulation.

## Diagnostics and API basis

The opt-in --profile-session report now separates pre-input GPU capacity wait,
input-snapshot-to-prepared-scene time, input-snapshot-to-Present-return time and
deadline lateness. World and selection have separate fixed-size distributions
and the 16 oldest completed CPU presentations. Aggregate wait/message-wake
counters are also available without profiling. Focus/modal gaps discard pending
admission measurements; failed/loading frames do not create completed age
samples. Storage is bounded, with no per-frame file I/O. Frame intervals still
pair with preceding work; admission measurements describe the upcoming frame.

These are CPU timestamps, not OS event timestamps or display latency.
EnqueueSetEvent covers preceding rendering commands/device removal, not
Present/display completion; see
[Microsoft's DXGI documentation](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgidevice2-enqueuesetevent).
The interruptible wait uses MWMO_INPUTAVAILABLE so inspected but unconsumed
messages still wake it, following
[MsgWaitForMultipleObjectsEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex).

## Verification

All seven targeted Release suites pass across the final accepted runs:
GpuFrameQueueTests, FramePacingTests, RenderLayoutTests, RenderFrameTests,
ExecutionTests, GraphicsLifecycleTests and FrameAdmissionTests. Five selected
Debug suites (queue, pacing, admission, execution, graphics lifecycle) pass
together in 52.98 s. Both public RPGNative executables rebuild.

The native fixture delays an owned completion event with Sleep(80), without
hanging/resetting the driver. Two pairs run in opposite order on the same
initialized renderer with identical state/artwork. The old ordering samples
input before waiting; the new ordering uses production PrepareFrame before the
real Tick. Release measured mean input-to-Present-return time of 137.173 ms
versus 39.252 ms; the new path separately measured about 94.878 ms before input.
Debug measured 133.675 ms versus 46.173 ms. Sleep scheduling, VSync and concurrent
host compilation affect absolute values. This demonstrates relocation of a
controlled stall, not ordinary FPS improvement or real GPU-load speedup.

The fixture checks exact world/HUD PNG equality, unchanged save state, message
wake without consuming input, a short key tap reaching the actual jump once,
focus/modal/close cancellation and uninitialized/nested admission rejection.
The hidden input fixture uses an owned message-only window and production
KeyTransitions; it does not steal focus or bypass foreground-input guards. The
separate queue suite exercises 180 real GPU submissions and drain/reinitialization.

Initial failures were fixture defects: a conditional temporary initializer-list
lost the intended pair order, and a hidden game window correctly rejected
foreground-only key messages. The test now uses an owned array and message
fixture. Production input guards were not weakened. Original failure logs are
retained alongside successful reruns.

Evidence: build-ninja-release/admission-20261203/, plus frame-admission-review/
in build-hud-layout-release and build-local. These contain build/test logs,
before/after PNGs, paired CSV timings and CPU presentation reports. The regular
play executable is build-ninja-release/RPGNative.exe; Debug remains
build-local/Debug/RPGNative.exe.

## Limits and next step

Execution is still synchronous. Present/driver work can still block; teardown
must wait before closing outstanding GPU events. Handling WM_CLOSE during a
wait does not promise immediate process teardown with driver work pending.

Next: capture actual long-session stalls with the expanded report, distinguish
capacity/preparation/Present costs, and target the measured bottleneck. A future
accumulated fixed simulation clock needs explicit previous/current interpolation,
event timing and session cancellation; it should not hide stalls in these metrics.

No quality, asset, class, global timer or driver setting changed. Earlier engine
and parallel artwork edits are preserved. No commit, push or download was made.
