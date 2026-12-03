# Owned world render frames — 2026-12-03

## Implemented boundary

`Game::CaptureRenderFrame` publishes an independent `presentation::RenderFrame`
after a complete update. Production `Game::Render` uses the same path. Capture
owns the scene and HUD values, camera eye/target, atmosphere and presentation
times, solved player/trainer pose, evaluated hostile gestures and defeat state,
NPC facial poses, ambient animal draw values, mannequin reactions, bounded
combat/sustained effects, attachment sockets, UI interaction state and language.

The consumer now calls `RenderFrame::Draw(Renderer&, WorldView&, ui::HudLayout&)`.
It needs no Game or Simulation. The subsequent world-UI feedback pass replaced
whole-Interface output with owned hit geometry and narrow display corrections.
Game validates source/revision/publication/viewport before applying the result;
see `world-ui-feedback-2026-12-03.md`. Retained consumers cannot restore current
panels, hotbars or pointer state. Repeated draws start from the captured UI, not
from the previous consumer output. Rendering cannot advance gameplay, health
trails, navigation searches or effect clocks.

The frame is a const-consumed value and can be copied or retained after the
source session is replaced/destroyed. A failed/uninitialized/character-selection
capture marks its destination unavailable; an older retained copy remains valid.
Roster identity is checked before pairing visual poses with scene actors.

`PrepareCharacter` separates pose evaluation from submission. Existing drawing
callers use a compatibility wrapper with the same idle normalization and pose
solver. The player's existing raw-animation socket evaluation is intentionally
preserved separately; this pass does not claim all socket/body solves are merged.
NPC idle and authored asset palettes can still be evaluated from captured values
at draw time. No source meshes, clips, face shapes or class rules are changed by
this engine work.

## Storage and renderer responsibilities

One reusable packet is allocated lazily per Game, once per displayed world
frame, not once per 120 Hz substep. Stable vector/string capacities are reused.
An enemy draw record is 320 bytes versus the 3,856-byte update controller; the
40-actor fixture uses 12,800 bytes of actor storage. The packet object is 47,864
bytes in Release, plus its owned scene/HUD/UI container allocations. These are
additional presentation storage, not a claim of lower whole-process memory.

The existing immutable map has shared read-only ownership through HudSnapshot.
The roughly 1 MiB static instance cache and all GPU resources stay with the
consumer. `WorldView::Draw` accepts captured NPC/wildlife values instead of
reading the cache owner's live controllers. Renderer LOD hysteresis, visibility,
shadow cache and GPU submission remain consumer-side. Exact replay comparisons
therefore use the same viewport, settings, assets and initial LOD history.

Captured language uses a scoped thread-local display override; it restores the
previous display context and never writes settings or changes the selected
language. Translation caches and DX11 submission are still synchronous APIs.

Execution diagnostics now report render publication count, actor-storage growths
and last/peak capture wall time in microseconds. These timings include scheduling
noise and are not a renderer speedup claim.

## Validation

- Release: RenderFrameTests, ScenePublicationTests, HudPublicationTests,
  CameraControlsTests, GraphicsLifecycleTests, CommandExecutionTests,
  CharacterSelectionTests and MemoryLifetimeTests pass.
- RenderFrameTests and MemoryLifetimeTests pass in Debug too, including replacement DX11 device
  reconstruction after destroying the source Game. Both public executable
  configurations rebuild successfully.
- 10,000 warmed publications perform zero counted C++ allocations (ordinary
  and aligned new); actor storage remains stable. This is a publication test,
  not a claim that all gameplay or DX11 driver work is allocation-free.
- Release lifecycle checks pass six window/device/audio generations, 24
  resize/class-load cycles and 2,880 session frames. Private commit at warmed
  session endpoints was 859,815,936 / 866,811,904 / 866,340,864 / 865,333,248 /
  865,251,328 bytes (cycles 0/3/7/11/15); handles stayed at 475. These show a
  bounded tested session, not proof of universal leak-free multi-hour play.
  The previously isolated hardware DXGI handle-retention limitation is unchanged.

Debug session cycles 7/11/15 have 53,924 live CRT normal blocks and
108,796,040 / 108,796,008 / 108,796,040 bytes respectively. This is a plateau
within 32 bytes across those equivalent four-class endpoints. Debug packet
object size is 48,680 bytes (iterator bookkeeping differs from Release).

### Controlled image comparison

Concurrent model/renderer work changed the shared working tree and libraries
while this task ran. The initial baseline CSV accidentally included old output
from another build directory; those 98 apparent matches are invalid evidence.
A second attempt detected changed shared binary inputs and is also discarded.

The accepted comparison freezes the current drawing libraries, resource objects,
headers and source dependencies in `paired-src`. It compiles HEAD's Game
orchestration against the old Game layout and the new Game orchestration against
the new layout, rebuilding every translation unit that knows that layout.
Both consumers link the exact same frozen drawing implementation/resources;
this isolates render publication from the parallel art/eye/skin changes.

Both ScenePublicationTests and HudPublicationTests run anew in separate empty
output directories. **98/98 PNGs match by SHA-256**, and all 341 frozen input
hashes remain unchanged. The comparison includes full UI panels and actual
four-class combat/world-state fixtures. It verifies submission compatibility;
it does not compare old/new artwork or attribute concurrent model changes to
this engine work. RenderFrameTests separately verifies held frame lifetime at
matching renderer conditions, including the intentional body LOD history.

Evidence is under `build-ninja-release/engine-20261203`: `paired-image-comparison.json`,
`paired-frozen-inputs.json`, `render-frame-release-final.log`,
`render-frame-debug-final.log`, the paired native test logs and build logs.

## Cost check with frozen inputs

Two hidden 1920x1080 pairs ran in opposite order (Control/Candidate, then
Candidate/Control), each with 90 warmup + 600 measured frames per workload,
present interval 0 on the local RTX 4060. Setup/readback are excluded. These
are diagnostics, not interactive FPS or minimum-spec acceptance. The common
prepared-character drawing wrapper is shared; this pair isolates Game/render
publication orchestration, not every refactoring instruction in isolation.

| Workload | CPU process ms/frame, control runs | CPU process ms/frame, packet runs | Median frame wall ms, control runs | Median frame wall ms, packet runs |
| --- | --- | --- | --- | --- |
| Spawn + HUD | 1.276 / 1.589 | 1.510 / 1.745 | 4.816 / 4.861 | 4.856 / 4.910 |
| Walking + orbit | 1.641 / 1.901 | 1.823 / 1.719 | 5.454 / 5.540 | 5.490 / 5.707 |
| Combat + orbit | 1.693 / 1.797 | 1.927 / 2.083 | 4.481 / 4.472 | 4.527 / 4.750 |
| Character + inventory | 1.901 / 2.031 | 1.667 / 1.901 | 5.657 / 5.811 | 5.750 / 5.644 |

No FPS improvement is claimed: the packet has copying/preparation costs, and
process/driver scheduling varies across runs. Capture's last samples in the
first candidate suite were 8.6 / 23.2 / 9.1 / 9.8 microseconds, with a cumulative
157.1 microsecond peak; these are last samples, not medians. The actor-vector
allocation count stays at one across all 2,760 warmup/measured presentations.
All four final workload PNGs match in both pairs, and frozen inputs remain
unchanged. Whole-process private commit at the first pair's end was 855.508 /
854.730 MiB, and 855.004 / 852.980 MiB in the reversed pair. Small differences
are allocator/driver variation, not an engine memory-saving claim. Preserve the
ownership boundary while profiling costs on actual low-end hardware next.

Raw reports: `paired-*-performance.txt`, `paired-*-reverse-performance.txt`
and `paired-performance-summary.json` in the evidence directory. The frozen
`paired-src` and input manifest are retained for reproduction; temporary
comparison executables/build objects are removed after validation.

## Remaining work

This is an ownership milestone, not a render thread, interpolation system or
fixed-tick accumulator. Capture must run on the update owner after a complete
step. Submit through the existing renderer thread; do not concurrently mutate a
consumer Interface, WorldView cache, translation cache or DX11 immediate context.
Character selection/creation was subsequently given its own retained frame;
see `selection-frame-ownership-2026-12-03.md` for that completed follow-up.
The later world-UI feedback pass also validates source identity, generation,
publication and viewport; see `world-ui-feedback-2026-12-03.md`. Installation
remains synchronous, and strict revision checks reject results after an update.
Future mutable world geometry requires versioned map/cache publication.

Next: measure presentation age/pacing, previous/current interpolation and bounded
producer/consumer scheduling with explicit session/viewport cancellation.
Keep the existing visual quality, assets and gameplay timing.
