# World UI render feedback - 2026-12-03

## Completed engine boundary

The world painter no longer returns an entire `ui::Interface` to the input
owner. `RenderFrame::Draw` returns an owned `ui::HudLayout`: hit rectangles,
commands and stable entity/item identifiers, viewport/publication stamps and
the small set of display corrections needed by inventory, talents and quest
pagination. It cannot replace hotbar bindings, an active drag, panel choices,
hover state, notices, navigation or HUD clocks.

`Interface::Draw` is const. It uses local pointer coordinates for scaled HUD
sections and creates hit geometry in the output buffer. Inventory selection
repair, talent bounds and quest page/stage reconciliation also go into that
output. The source remains unchanged even when a retained frame is drawn again.
Region hints refer only to static string literals; actor and inventory commands
contain identifiers rather than pointers into live gameplay.

`Game::ApplyRenderLayout` accepts feedback only when all of these agree:

- The Game instance identity and current mutation revision.
- The latest published frame sequence, not already installed.
- The active world session rather than character selection.
- The exact current, positive viewport dimensions and matching panel state.

Commands, updates, resets/restores, roster transitions, camera changes,
fullscreen/audio-state changes and gesture cancellation invalidate older
feedback. A panel or viewport round trip also invalidates it even if the final
panel key or dimensions match. Rejected feedback leaves current input intact.
External consumers must notify `SetRenderViewport` before capture and install
results through `Game::ApplyRenderLayout`. Direct `Interface::ApplyLayout` is
only a synchronous compatibility path; it does not supply session ownership.

Production keeps one reusable output beside its retained world frame. Hidden
HUD draws publish a valid empty layout so invisible controls cannot retain
click targets. Failed/unavailable draws produce invalid empty output; the live
Game path cancels the gesture and clears old hit geometry.

## Input corrections

- Changing the viewport immediately clears old hit rectangles and cancels an
  unfinished drag. Pointer dispatch also clears stale geometry on a mismatch;
  previously `PointerOverUi` could still read it after dispatch rejected it.
- Map, journal, build, merchant and quest windows retain their geometric
  blocking bounds while fresh button geometry is pending. Clicking their
  surface cannot select an enemy through the window. World input outside the
  window remains available; movement capture still belongs to the ESC menu.
- A carried hotbar spell derives its removal hint from this frame's geometry,
  not the previous input cache. Clearing that cache cannot make the hint appear
  over a valid destination.
- Applying fresh layout feedback preserves an ongoing hotbar drag; delayed
  feedback cannot restore bindings or a gesture that has already finished.

This changes input/resource ownership, not the artwork or class rules.

## Validation

Native hidden-window DX11 tests exercise real Game updates, pointer movement,
hotbar transfers, quest offer/acceptance, window resize and retained rendering.
`RenderLayoutTests` covers foreign/stale/reordered/duplicate feedback, fifteen
lifecycle boundaries, source destruction, invalid/NaN viewport metadata,
hidden HUD/F2, const painting, pagination and pending-window click-through.

| Check | Result |
| --- | --- |
| Release: CommandExecutionTests, RenderLayoutTests, SelectionFrameTests, RenderFrameTests, HudPublicationTests, InterfaceTests | 6/6 pass, 64.61 s |
| Final Release recheck after the drag-hint correction: RenderLayoutTests, InterfaceTests | 2/2 pass, 23.11 s |
| Visual Studio Debug: RenderLayoutTests, RenderFrameTests, InterfaceTests | 3/3 pass, 85.19 s |
| Public Release and Debug RPGNative executables | Both rebuilt successfully |
| 10,000 warmed world captures with installed UI geometry | Zero counted C++ allocations, save state unchanged in Release and Debug |
| 10,000 warmed layout installations | Zero counted C++ allocations in Release and Debug |
| Drag hint with populated versus cleared input cache | Exact matching PNGs in Release and Debug |

The output object is 104 bytes in Release and 112 bytes in Debug, plus its
separate vector storage (69 regions in the inventory fixture). These counts
do not include DX11/COM, renderer drawing allocations or the complete process.
The native suites retain the existing exact comparisons for four-class
casts/jumps, source destruction, resize and replacement graphics devices.
`ValidateDebugMessages` is called; success alone does not establish that the
optional driver debug layer is installed.

The initial old/new binary comparison contains 258 existing UI/world PNGs:
174 match by SHA-256 and 84 differ. Authored character/hand data changed in a
parallel task during the comparison, so it is not an isolated visual baseline.
The complete manifest, including mismatches, is retained; no all-images-equal
claim is made. Same-build retained-frame and drag-hint comparisons pass.

Evidence is in `build-ninja-release/hud-layout-20261203/`: build/test logs,
CTest details, baseline input hashes and `comparison.json`. The isolated
Release build is `build-hud-layout-release`; test screenshots are in its
`render-layout-review` directory and the equivalent Debug build directory.
The isolated build avoided contention on the shared static library during
parallel work. A transient authored-mesh validation error was resolved by the
separate asset task; no model was edited or validator bypassed by this pass.

## Remaining work

Rendering remains synchronous. Capture and feedback application belong to the
update owner; drawing and mutable resource/translation caches belong to the
render owner. Strict revision validation deliberately rejects a result after
any update. This is not a render thread, an asynchronous delivery policy,
interpolation or a measured FPS improvement.

Both world hit geometry and selection name-layout feedback now have explicit
ownership. Next, measure presentation age/pacing and define previous/current
interpolation and bounded scheduling with session/viewport cancellation before
introducing concurrent execution. Preserve combat timing, visual quality and
the existing authored assets. Live resize/Alt-Tab/drag acceptance remains in
`tests/manual-smoke.md`.

No assets, system settings, save schema, downloads, commit or push are part of
this engine change. Concurrent artwork edits are preserved separately.
