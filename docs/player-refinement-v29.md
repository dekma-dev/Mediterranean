# Player refinement v29 / 2026-11-30

This revision works from the checked v28 male and v1 female sources. It does not
regenerate the thirteen-model collection or introduce a different renderer.
The female selection/save changes made separately remain intact.

## Editable sources and native assets

- `assets/authored/player-anatomy-v29.blend`: reduced male gluteal projection,
  softer pectoral volume, fitted wrist cross-sections and retained neck topology.
- `assets/authored/player-portrait-v29.blend`: player-only folds, asymmetry,
  complexion variation and directional hair geometry; lower neck trim removes
  the overlapping shoulder patch from the old head attachment.
- `assets/authored/player-female-anatomy-v2.blend`: the petite female body and
  portrait with the same attachment corrections, skin and hair treatment.
- `assets/authored/player-feet-v29.blend`: anatomical foot from the already
  licensed Blender Studio source, two native OBJ LODs, mirrored at import.
- `assets/authored/player-motion-v29.blend`: 22 rebaked actions, including
  relaxed carry, directional running and sword carry-to-cut entry. Existing
  contact markers, durations and the other 37 tracks are retained.
- `assets/authored/oldstyle-classes.blend`: existing male wardrobe fitted to
  the reduced volume; equipment identities and unchanged records are retained.

The two body archives still use PSK1 with ten original source joints and three
LODs (32,000 / 7,000 / 1,800 triangles). The loader distributes skin to 19 native
joints: the previous torso/clavicle/neck extension plus two ankle and two wrist
joints. The palette addresses in `SkinPaletteLayout.h` are shared by the CPU and
shader. Garment collars retain their torso ownership.

Wrist skin follows exactly the palm frame used by `BuildHandPose`, including
sword, bow, staff and casting grips. Ankle skin follows `FootPoint` rotation and
position. The extra primitive wrist bridge and floating calf rings are removed.
Near hand tessellation increases from 7.5 mm to 5.5 mm; lower LODs remain shared.
The forearm keeps its radial/ulnar cross-section up to the palm overlap; its
closed terminal cap remains inside the hand. Sleeves retain their own clearance
instead of being projected onto the anatomical wrist surface.

## Rendering and motion

Player skin receives filtered metric pores, uneven roughness and low frequency
color variation. NPC head and scalp shader branches remain unchanged. Player
hair uses directional surface detail and a bounded longitudinal highlight.
This is an opaque hair approximation, not strand transparency or a full hair
scattering model. Skin lighting is still an approximation rather than scanned
skin with multilayer subsurface scattering.

Standing free elbows are approximately 6–7 degrees instead of 17 degrees.
Knees remain near straight, with a small physiological bend. Reaching arms
retain an IK reserve to avoid extension singularities. Run curves coordinate
spine, shoulder offsets and delayed free/loaded arm paths while preserving
ground-contact timing. Sword carry points down and behind the body; its entry
correction fades through the existing preparation interval.

Technical background: [NVIDIA skin rendering](https://developer.nvidia.com/gpugems/gpugems3/part-iii-rendering/chapter-14-advanced-techniques-realistic-real-time-skin)
and [PBRT hair scattering](https://www.pbr-book.org/4ed/Reflection_Models/Scattering_from_Hair).
These inform material choices; this implementation does not reproduce their
complete offline models. No new third-party downloads were used.

## Review and verification artifacts

Ignored local authoring scripts, before-source hashes, native comparison frames,
videos, test logs and executable resource checks are under
`.blender-local/player-refinement-v29-20261130/`. `review.html` compares actual
DirectX 11 frames at the same camera and lighting. Review videos retain the
native playback rate. The Blender sources remain editable; scripts are not
added to Git.

The review contains 60 stills, including exposed sword/bow/staff grips, and
24 motion clips covering both body models in two views. Full Release checks
include facial expression isolation: the refined player's blink has compact
support around the lids/brow, while the NPC expression field is retained.

Validation on 2026-11-30:

- All 17 Release suites passed. After the final wrist/cuff fit, the seven
  affected anatomy, skinning, geometry and equipment suites passed again.
- Seven Debug suites passed, including authored locomotion, hand skinning,
  both body models and all human face identities.
- All six existing game configurations passed executable startup/render/resize
  smoke checks. Embedded motion/body/wardrobe archives and compiled portrait,
  foot and scene-shader headers match the final source hashes. A stale Visual
  Studio Release portrait export was regenerated before this verification.
- The final Release game also restored a version-25 save with female appearance
  and rendered the female player in the world and HUD portrait successfully.
- All 59 clip timing records are unchanged; 22 animation records are revised.
  The 29 protected collection/NPC files match their before-work hashes.

These checks establish integration and geometric/animation invariants; they do
not certify photorealism. The local comparison page exposes the actual result.
