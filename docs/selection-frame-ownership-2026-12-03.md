# Character selection presentation ownership — 2026-12-03

## Production change

The roster, calling browser and identity editor now render an owned
`ui::SelectionFrame`. `Game::CaptureSelectionFrame` captures it on the update
owner; `Game::Render` reuses one packet and one layout result. The painter no
longer receives `CharacterSelection`, its `Simulation`, save paths, animation
controllers or audition queue.

The packet owns evaluated hero/spell values, profile display rows, control
states, name editing state, notice text, captured language, the solved character
pose and the bounded preview effects. Static class/talent descriptions remain
process-lifetime catalog references. Outgoing class dissolves retain their own
outfit and prepared body; current-art attachment sockets are captured separately.
Both ordinary model variants and actual preparation/release/contact phases use
the same capture path as the normal executable.

There is no file scan, profile parsing, simulation tick, sound playback, preview
clock update or pose-controller advancement during packet drawing. Rendering
still uses the consumer's existing DX11 resources. Selecting another character,
closing the session or rebuilding the graphics device does not invalidate a
retained packet. The normal game allocates its packet/output lazily and reuses
them; it does not allocate another preview effect pool on every frame.

## Name-layout feedback and resize correction

The old painter wrote glyph advances directly into the live name editor. Those
measurements were identified only by the name, allowing stale font-layout data
to survive a viewport change.

Drawing now returns a separate `SelectionLayout`. Applying it requires the same
source identity, state revision, latest publication, viewport dimensions and
draft name. Repeated and older results are rejected. A copied or assigned
selection has a new source identity. Input updates, gesture cancellation,
suspension, page changes, refresh and reopening invalidate older publications.
Invalid, nonmonotonic or out-of-field advances are rejected without destroying
the valid current result. A resize explicitly clears previously installed
metrics; until fresh metrics arrive, picking uses the existing safe end-of-name
fallback. Unicode positions continue to count characters rather than UTF-8 bytes.

## Validation

- Release build: `RPGNative`, `SelectionFrameTests`, `CharacterSelectionTests`,
  `RenderFrameTests`, `HudPublicationTests`, `GraphicsLifecycleTests`.
- All five selected Release suites pass (55.16 seconds together).
- Visual Studio Debug `RPGNative` is rebuilt. `SelectionFrameTests`,
  `RenderFrameTests` and `CharacterSelectionTests` pass in Debug as well
  (89.40 seconds together), including the native graphics diagnostic checks.
- New native tests compare 40 retained identity/cast/class-dissolve frames across
  Warrior, Mage, Scout and Priest, male and female, after source replacement and
  destruction. Three further exact comparisons cover the roster after session
  destruction, resize round-trip and replacement DX11 device.
- Layout regressions exercise real rendered Cyrillic glyph picking, cancellation,
  out-of-order/duplicate delivery, copied/assigned sessions, edited names, page
  changes, resize, refresh, reopening, inactive rendering and malformed metrics.
- The 32,560-byte Release packet performs zero counted ordinary/aligned C++
  allocations across 10,000 warmed identity captures and another 10,000 captures
  of a 32-character roster. Identity capture averaged 3.18 microseconds in one
  local Release run. This is capture-only cost, not total frame cost or an FPS
  improvement. Profile/text changes may grow their bounded reusable containers.
  Debug reports 32,592 bytes, zero allocations in both loops and 29.09
  microseconds per identity capture in its local sample.

The first matched before/after run preserves 111 of 112 existing PNG files
byte-for-byte; the remaining `identity-draft-tools.png` deliberately captures a
time-seeded random appearance. Later shared artwork/renderer changes were
recompiled during this work, so final CTest captures cannot be compared to that
earlier binary as an isolated engine-quality claim. Both comparison manifests
are retained, including the mismatches. The final same-build retention checks
are independent of that old-artwork comparison.

Evidence: `build-ninja-release/selection-20261203/`, including the original
baseline executable/run, candidate run, image manifests, build and test logs.
The new suite writes `selection-frame-review/` under its working directory.

## Scope and next stage

Execution remains synchronous. Capture runs on the selection/update owner and
drawing on the renderer owner; the source and packet must not be modified while
being read. Immutable packets enable ownership separation, but are not a render
thread or concurrent DX11 context. Consumer translation/resource caches still
require their existing owner. `MeasureName` remains an explicit synchronous
metric injection used by legacy input tests; the production renderer only uses
validated `ApplyLayout` feedback.

The subsequent world-UI pass completes session/viewport validation for in-world
hit-region output; see `world-ui-feedback-2026-12-03.md`. Next: measure
presentation age/interpolation/pacing before bounded asynchronous scheduling.
Keep model quality, combat timings and class rules unchanged. No
assets, faces, save schema, downloads, system settings, commits or pushes are
part of this engine change.
