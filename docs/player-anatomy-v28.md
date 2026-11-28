# Player anatomy and locomotion — v28

The player now has a narrower male pelvis and thighs, a fuller rib cage, an
upright resting stance, and a revised adult face. The existing licensed male
topology remains the anatomical foundation. All three class wardrobes follow
the refit; their weapons and interchangeable equipment remain distinct.

## Sources and authoring

- `assets/authored/player-anatomy-v28.blend`: editable 53,687-vertex anatomical
  body with retained spine, clavicle, limb and neck rig. Runtime body LODs remain
  32,000 / 7,000 / 1,800 triangles.
- `assets/authored/player-portrait-v28.blend`: player-only sculpt, cheek and jaw
  planes, brow anatomy, forehead and eye folds, nasolabial folds, uneven skin
  coloration and short hair. Head LODs: 31,998 / 6,999 / 1,199 triangles.
- `assets/authored/player-motion-v28.blend`: re-keyed relaxed carries and running
  pelvis curves, with a neutral wrist in the lowered sword carry. It retains
  53 Blender actions; 22 are revised and 31 retain their original curves.
  `player.clips` remains PCL6 with 59 tracks, including six retained legacy
  transition tracks. All timing headers and 37 complete records are unchanged.
- `assets/authored/player-hero-v28.blend`: assembled, editable inspection of
  the equipped character in its resting pose. Animation is edited in the
  separate motion source; this assembled inspection is a posed snapshot.
- `assets/authored/oldstyle-classes.blend`: refitted torso, skirt and belt parts
  for the warrior, scout and mage, with previous parts retained in hidden source
  collections. Runtime KIT1 and GWT2 exports are updated together.

Reviewed references include the user's Allods character images, male anatomical
front/profile/topology studies, new adult male portrait, recordings under
`D:\assets\learning_material`, and `D:\assets\what_we_have_now\01.mp4`.
The existing base follows Blender Studio's
[realistic base-mesh workflow](https://studio.blender.org/training/realistic-human-research/use-of-base-meshes/).
Pelvic anatomy was cross-checked against the
[OpenStax pelvic girdle reference](https://openstax.org/books/anatomy-and-physiology/pages/8-3-the-pelvic-girdle-and-pelvis).

## Runtime corrections

The old shoulder narrowing left an inflated pelvis in the mesh and clothes.
The refit changes cross-sections around the existing bones instead of scaling
the whole character. Hip joint spacing is 22 cm; standing foot spacing is 23 cm.
The original continuous shoulder/neck topology and fitted head attachment stay
connected.

Relaxed carries lower the hands and straighten the spine. Breathing no longer
drives a six-millimetre pelvis oscillation that continually bends both knees.
Running pelvis curves no longer contain the deep compression baked into the
old side-running clips. Contact IK still adapts to actual ground height.

For A/D movement, the foot tracks turn toward travel, with a smaller matching
pelvis turn. Recovery clearance is measured across these tracks; planted feet
remain fixed in world space. This lets the trailing leg pass beside the leading
leg while the chest continues aiming. A small outward knee swivel follows that
travel frame, compensating for the narrower anatomical pelvis.

The lowered sword carry has a re-fitted grip frame and matching entry into both
carry attacks. Bow and staff preparation depart from the actual carrying pose;
the supporting hand is loaded once, removing the previous doubled acceleration.

The player face has a separate bounded shader marker for skin microrelief and
roughness, and the player scalp has a separate irregular fiber treatment.
Blink and expression deformation are retained. NPC facial meshes,
materials and expressions remain unchanged. The user explicitly lifted the
player face freeze on 2026-11-28.

## Preservation and review

The thirteen collection assets, both collection source copies, NPC identities,
and earlier editable player sources are retained. Python helpers, captures,
measurements and intermediate exports stay under ignored
`.blender-local/player-v28-20261128`; they are not tracked in Git.

Native inspection covers the resting front/profile silhouette, close facial
views and blink, forward/side/diagonal running, jump, and attack. Regression
checks cover male shoulder-to-hip silhouette, relaxed knee/arm angles, lateral
clearance, foot contacts, weapon transitions, skinning, face LOD budgets and
unchanged simulation state. Current execution results and embedded-resource
hashes are kept with the local review artifacts.

Release validation: all 16 targeted suites pass, including body silhouette,
face and blink, equipment, skinning, locomotion, foot contacts and creatures.
The final locomotion check measures 11.2 cm minimum transverse ankle clearance
in side travel, less than 0.001 mm planted-foot drift in its flat-ground
fixture, and sword-carry forearm alignment above 0.992. These are bounded
regression fixtures, not a claim that every possible game situation is covered.
Debug validation: all nine targeted suites pass, including native GPU checks.
Source verification checks normalized weights, all revised action names,
preserved action curves, manifests and 52 protected files including both
collection sources and the NPC facial assets.

Integration was rebuilt and launched successfully in `build-ninja-release`,
`build-ninja-debug`, both `build-local` configurations, and both
`build-frontier-expansion` configurations. Each executable contains the exact
current motion, body, wardrobe and weight archives; all five generated player
head/hair LOD headers match across builds. The six hidden smoke launches check
device/shader initialization, resizing and world/UI rendering using a separate
test save. Review: `.blender-local/player-v28-20261128/review.html`.
