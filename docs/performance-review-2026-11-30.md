# Frame stalls, scenery ownership and shadow stability — 2026-11-30

This pass investigates the reported heavy resource use without lowering texture
resolution, shadow resolution, visible mesh detail, effects, simulation rates or
the existing 60 Hz world / 30 Hz character-selection presentation limits.

## Diagnosed work

The far static-shadow cache depended on camera-selected mesh LOD. In the initial
1080p walking workload it rebuilt in 464 of 600 measured frames; combat/orbit
rebuilt in 386. A cache intended for immutable scenery was therefore repeatedly
submitting millions of triangles as the camera moved.

The cache now uses immutable source geometry at full authored detail. Its exact
mesh/world-transform keys are checked before camera LOD redistribution. Camera
movement, LOD changes, portraits and resize no longer invalidate that depth.
Source geometry, world transforms, removals and light projection still do.
Explicitly selected LOD remains explicit; characters and deforming objects remain
live. Color and near-shadow LOD selection are unchanged. The uncached reference
uses the same full-detail far geometry, allowing exact image comparisons.

This retains the existing 4 MiB depth cache. A cold rebuild submits approximately
28.57 million static triangles in the measured village. It is not free: first
use and real scenery/light changes still incur the full pass. Warmed measurements
below exclude setup and the first 90 frames; they do not establish cold-start
latency or prove all user-visible freezes are fixed.

The decoded authored collection also remained permanently resident after GPU
upload because gameplay/animation queried its bounds through `Collection()`.
Runtime bounds now come from a small validated metadata catalog. GPU preparation
decodes one mesh at a time into transient shared-buffer staging. Wolf weights
decode only the wolf meshes needed for their lookup. No runtime bounds consumer
forces the complete decoded collection to remain alive. Full decoding remains
available to tools/tests. Structural and per-mesh validation remain in place.

## Before / after evidence

Artifacts: `build-ninja-release/review-20261130/baseline.txt` and
`optimized-source-shadows.txt`. Local RTX 4060, Release, hidden 1920x1080,
Present interval 0, 90 warmup + 600 measured frames per scene, no native audio
playback. These are diagnostic workloads, not interactive FPS or thermal tests.

| Workload | GPU median before / after, ms | GPU p95 before / after, ms |
| --- | ---: | ---: |
| Stationary HUD | 4.569 / 4.575 | 5.177 / 5.201 |
| Walking and orbit | 6.605 / 5.224 | 8.542 / 7.128 |
| Combat and orbit | 5.383 / 4.177 | 7.678 / 6.057 |
| Merchant and character panels | 5.155 / 5.149 | 5.796 / 5.762 |

Walking and combat submit about 39% and 40% fewer triangles per measured frame.
Both have 600 cache hits and zero rebuilds after warmup. Process private commit
at the final endpoint changes from 914.762 to 846.699 MiB; resident working set
from 697.148 to 629.324 MiB. Immutable GPU mesh bytes (184,800,208), material and
shadow bytes (216,197,756), and interface bytes (30,408,592) are unchanged in
this pair. Memory is lower because a duplicate CPU representation is gone,
not because an unbounded leak was found in this path.

The original Debug benchmark reaches 44.735 ms in combat, while its corresponding
Release baseline remains below 13 ms in these short scenes. Debug and Release
must be identified when reporting performance. This does not explain away the
reported freezes: a longer actual play session is still needed to locate them.

## Recording actual play

Launch the Release executable from the repository root:

```powershell
.\build-ninja-release\RPGNative.exe --profile-session D:\Mediterranean\session-performance.txt
```

Play normally and exit through the game. The report records actual, unclamped
active frame intervals, update/audio/GPU-wait/render/Present phases, p50/p95/p99,
exact maxima, counts above 33.334/50 ms, the 24 worst intervals, adapter data and
final process memory. A completed interval is associated with the preceding
frame's work; focus/modal gaps are discarded. Menu and world are separated.
The final incomplete interval is omitted. A crash cannot flush this report.

Storage is fixed and opt-in; there is no per-frame allocation or file writing.
Histogram quantiles have 0.25 ms resolution (values at least 128 ms share an
overflow bucket reported conservatively using the maximum). Phase wall times
include waits; they are not CPU utilization or end-to-end input latency.

## Validation and remaining scope

`ShadowCacheTests` compares cached and uncached native PNGs byte for byte,
including camera/LOD changes, portraits, resize, dynamic movement, static
movement/removal and renderer reconstruction. `AuthoredAssetTests` compares every
streamed mesh to complete validated decoding and retains malformed archive
rejection. Its near/far/near LOD triangle comparison disables the shadow cache
for all three samples so cold and warm passes are not mixed.

The campaign regression expected generic light-attack sounds for heavy Scout,
Mage and Priest attacks. It now expects their existing distinct heavy releases;
the assertion still requires one release and one contact across update rates.
Production sound behavior is unchanged.

Additional work in another active workspace session updated character assets
and the skeletal layout during this pass. Those edits are preserved and are not
attributed to the performance change. Final integrated measurements may therefore
differ from the fixed-artwork pair above. The palette-size check now derives from
the shared layout rather than a stale literal byte count.

The 18,000-frame soak completes all 100 batches (300 simulated seconds), with
163 events, 1,712 preparation frames and 476 native audio submissions. After
warmup, private commit remains 801.699--802.484 MiB, ending at 802.105 MiB; handles stay within
448--450 (ending at 448). This run checks retention, not frame-time performance. It does not establish
absence of leaks in every game path. See `memory-soak.txt` in the artifact folder.

The separate reconstruction test passes all exact texture/device lifetime
probes, 24 resizes/class loads, 72 font replacements and six audio generations.
Its short 2,880-frame session stays within 808.898--810.340 MiB after warmup,
with 478 handles. The minimal DXGI reproduction now retains four handles per
hardware swap-chain creation on this PC (previously documented as two), including
when no Present occurs. Window-only, decoder-only, device-only and WARP paths do
not show that growth. The reconstruction test's explicit hardware allowance was
updated to the reproduced four per creation, plus its existing two-handle slack;
exact ownership checks and ordinary-session limits were not relaxed. This
external-path symptom is documented, not claimed fixed. Normal play does not
repeatedly create swap chains. Evidence: `platform-lifetime.log`.

The execution test also assumed all messages in the first bounded native pump
were its own test messages. Windows delivered 31 test messages and one unrelated
message under the unchanged 32-message budget. The test now permits that native
message while still checking the budget and complete delivery of all 300 test
messages. Production message-pump code is unchanged.

No system settings, downloads, commits or pushes are involved.

## Final integrated Release acceptance

After the concurrent artwork update, `final-cached.txt` records GPU medians of
4.507 / 5.139 / 4.253 / 5.173 ms for stationary / walking / combat / panels.
Private commit ends at 845.395 MiB, working set at 626.016 MiB. The new character
assets raise immutable mesh storage to 186,166,728 bytes; texture budgets remain
unchanged. All four scenes have 600 warmed hits and no far-cache rebuilds.

`final-uncached.txt` is the same executable with the cache disabled: it draws
the same full-detail far geometry every frame. All four final cached/reference
PNGs are byte-identical (`final-image-parity.json`). This is a quality check,
not the earlier before/after performance comparison: the older implementation
used camera-selected far LOD rather than the full-detail uncached reference.

Fifteen selected Release suites pass across the broad run and affected reruns:
AuthoredAsset, FramePacing, ShadowCache, MemoryLifetime, CommandExecution,
Execution, GraphicsLifecycle, ClassCampaign, CharacterSelection, FemaleCharacter,
ClassCombat, Population, Southern, SpellChains and FrontierExpansion. The final
native asset/shadow/lifetime/creation group is rerun after the integrated build.
The earlier creation-test timeout overlapped another workspace build; the
isolated rerun passes without raising its timeout. ExecutionTests also verifies
writing a real session report and excluding inactive-window time.

Russian Male/Female controls and creation framing were inspected in native
960/1280/1920 captures. The broad localization source scanner still reports
untranslated developer diagnostics/assertion text; this is not recorded as a
passing localization audit. New player-facing sex/undo strings are translated.


The normal Visual Studio Debug executable was rebuilt as well. FramePacingTests
and MemoryLifetimeTests pass in Debug (64.36 s total), including the live CRT
allocation checks. Warmed session CRT allocations stay within 106,172,250--106,172,283 bytes
and 53,763--53,764 blocks; private commit
is 814.465--814.512 MiB. Evidence: `debug-final-build.log`, `debug-final-tests.log` and
`debug-memory-lifetime.txt`. MSBuild's SDK discovery initially needed read access
outside the sandbox; the authorized build succeeded without changing OS settings.

`git diff --check` passes for the edited source/test/documentation paths. The
Blender source/artwork changes from the concurrent work are outside this pass.
