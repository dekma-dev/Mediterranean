# Fitted footwear and weapon handling v30 / 2026-11-30

The displaced boots were rigid objects pivoting independently of the calf.
Their replacement retains the authored leather sole and vamp, but has a
continuous fitted shaft and the same calf/ankle skinning as the anatomical body.
The left and right calves are not perfectly symmetric, so each shoe is fitted
independently for each body model. No body or facial source is replaced.

## Assets and binding

- `assets/authored/player-boots-v30.blend`: retained original source scene,
  separate male/female footwear scenes, four independently fitted shoes with
  hidden lower LODs, calf/ankle armatures and a flexion review action.
- `assets/authored/player-boots-v30.json`: source/export hashes and mesh counts.
- `assets/characters/player-boot-{male,female}-fitted{,-right}{,-low}.obj`:
  native bind-space footwear. Near meshes have 11,695–11,697 triangles per
  shoe; lower detail meshes have 1,704. The original rigid boot exports remain.
- `assets/authored/player-motion-v30.blend`: revised editable weapon actions.
- `assets/authored/player.clips` and `player-clips.json`: PCL6 runtime archive
  and metadata. All 59 timing headers are unchanged; 18 weapon tracks are
  revised and the other 41 tracks remain byte-identical to v29.

`Skinning::AnkleWeight` is shared by body and footwear. The shaft follows the
calf, the sole follows the foot, and the ankle region blends between them using
the same volume-preserving body palette. Boots use this palette in world,
portrait, color and shadow passes, with independent near/far mesh selection.
They remain interchangeable equipment rather than permanently welded body skin.

## Sword and bow

The sword's chambered guard, diagonal and overhead cuts and carry-entry actions
use forearm-relative grip frames. The previous fixed-reference grip correction
is removed. Source orientation follows a continuous quaternion path through
the cut and recovery; attack contact and gameplay clocks are retained.

The existing left-handed archer now turns side-on. The right arm extends with
a small elbow reserve; the left elbow draws back and the hooked fingers settle
at the cheek. The bow span is fitted to the actual shoulder and face positions,
instead of using the previous short fixed draw. Both sexes share this solver.
During preparation, arms blend their rotations with fixed bone lengths; a
straight wrist interpolation through the shoulder caused the former elbow whip.

The nock follows the actual fingers in three dimensions during lift/draw. The
rendered string halves meet that nock, the arrow points through the arrow rest,
and the wood bend responds to draw length. Color and shadow use the same
deformation. Carry, directional locomotion, jump and release preserve their
own weapon poses. This is authored animation with skeletal constraints, not
a physically simulated bow or motion-capture replacement.

Technique references consulted: [World Archery technique sheet, page 4](https://extranet.worldarchery.sport/documents/index.php/Events/Olympic_Games/2016_Rio/16_RIO_PRESS_SHEETS.pdf)
for stance, shoulder alignment, draw and anchor; [Guy Windsor / Swordschool](https://swordschool-ltd.kit.com/posts/you-re-probably-holding-your-sword-wrong-here-s-why)
for chambered/extended sword grip and skeletal alignment. These inform the
animation choices; the clips are not claimed to reproduce a particular fencing
system. No new third-party files were downloaded.

## Review and verification

Local scripts, baseline hashes, diagnostics, native frames and the review page
are ignored under `.blender-local/player-refinement-v30-20261130/`. The review
uses actual DirectX 11 output, including the controller's carry-to-attack
transition, repeated attacks, both sexes and close views of the moving boots.

The footwear regression checks sample actual calf geometry against the fitted
shell and exercise ankle flexion. The hand checks cover cheek anchor, elbow
reserve, draw length and finger/string contact during runtime transitions.
The existing locomotion checks retain their velocity, continuity and contact
limits; gameplay timing is unchanged.

Validation on 2026-11-30:

- All 17 Release suites and nine Debug suites passed. The long equipment
  capture suite completed in 196 seconds on its final run; its initial run
  reached the local runner's 210-second timeout under concurrent load.
- The new geometry is classified in metres, like the body and clothing, with
  a dedicated 12,000-triangle near / 2,000-triangle far limit per shoe. Existing
  prop budgets remain unchanged. Topology, winding, normals and LOD checks pass.
- The expanded footwear check covers 236 lower-leg samples from 0.16 to
  0.265 metres; maximum sampled shell clearance is 16.4 mm. Shaft/sole motion
  follows the same calf/ankle joints at all tested ankle pitches.
- All six game executables contain the current motion, anatomy, wardrobe and
  weight archives. Compiled portrait, footwear and shader headers match across
  the six configurations. All six executables pass startup, resize, world/UI
  rendering and capture checks. The saved female appearance loads in the game.
- The review contains 38 native motion videos, 3,078 motion frames and 84
  equipment stills. Footwear closeups, side views, repeated attacks and the
  complete carry-to-draw transition are included.

Existing anatomy, portraits, customization, wardrobe source data, NPC faces and
both copies of the thirteen-model collection are preserved. The local source
audit protects 133 existing art files and confirms the 41 retained clip tracks.
