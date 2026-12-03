# Warrior, archer and mage art

The three focused classes use fitted, worn equipment through the existing native
DX11 player and inventory renderer. Scout is the archer; class IDs, item IDs,
equipment slots, combat rules and saves retain their existing meaning. Starter
and Watchguard select two different weapon meshes per class.

## Directed grooms and corneal eye surfaces (2026-12-03, v33)

Both playable portraits retain their v32 anatomy and add denser close exports:
99,791 male and 99,605 female head triangles. The eyelid roll and lip creases
have additional support; regional complexion distinguishes lips, nasal skin
and cheeks. The existing aperture, blink deformation, neck attachment and
appearance selections remain in place.

Each groom contains 480 main directed cards, 20 fine silhouette cards and 240
eyebrow fibers. Hairlines have filtered root coverage, tapered tips and a
rough, dark underlying scalp. Crown and frontal flow differ between the two
models. Ear clearance is restricted to the ear-height band, preserving the
roots against the crown instead of displacing the entire side of the groom.
The near hair budget is 80,000 triangles; distant hair remains below 3,000.

The player now uses dedicated `Eye` / `EyeLow` meshes (9,024 / 960 triangles).
Their scleral envelope and corneal bulge fit the retained eyelids. Gaze rotates
the corneal geometry and iris together. Native eye shading includes bounded
iris-depth refraction, radial fibers, collarette, limbus, pupil, restrained
scleral variation and a wet environment reflection. This is an analytic game
approximation, with no screen-space refraction or captured environment map.
NPC eyes and their existing geometry/material paths remain unchanged.

Editable sources are `assets/authored/player-portrait-v33.blend` and
`assets/authored/player-female-body-v33.blend`. Both include editable groom
guides and fitted corneas with Blender preview materials. Runtime exports
remain embedded through the native mesh compiler. `human-faces.json`,
`female-body.json` and `player-eyes-v33.json` record current source/export
hashes. Retain the v32 body, anatomical hands, wrist fit, footwear and motion
sources; this revision does not replace them. The independent portrait budget
is 8 MiB / 192,000 triangles per LOD family, plus the shared eye meshes.

The local review folder is `.blender-local/player-refinement-v33-20261203`.
Its native before/after captures include full bodies, equipment, profiles and
eye closeups; the motion clips show the new geometry in the existing actions.
Reference study used the supplied Allods character sheets and the primary
[Digital Humans](https://dev.epicgames.com/documentation/en-us/unreal-engine/digital-humans?application_version=4.27)
and [Photorealistic Character](https://dev.epicgames.com/documentation/en-us/unreal-engine/photorealistic-character?application_version=4.27)
workflows. No additional assets were downloaded. Hair remains visibly limited
by its card representation in close views; this is not photographic likeness.

Final validation passed nine affected suites in each of Release and Debug:
portrait anatomy, facial deformation, geometry, female character, hand skinning,
attachment LODs, shader contracts, shadow caching and hand articulation. All
six game builds launched successfully; their embedded archives and generated
mesh/shader headers match the current exports. Saved male and female appearances
were captured in the actual game. The review contains 120 before/after images,
two eye closeups and twelve native motion clips. Preservation checks cover 139
protected files and every non-portrait Blender mesh/weight/transform; all 30
NPC comparison views remain unchanged within integer shader rounding. Total
immutable mesh buffers across the renderer are 204,219,388 bytes; this is the
complete mesh set, not the footprint of one character.

## Playable portraits, anatomical hands and wrist junctions (2026-12-03, v32)

Both player portraits now retain approximately 80,000 close-view triangles
(79,905 male / 79,780 female). Additional topology supports eyelid folds,
philtrum, lip/chin transitions and restrained asymmetric skin relief. Their
7,000 / 1,200 triangle distance meshes remain bounded. Customization, gaze,
blink envelopes and the neck attachment remain in place; NPC portraits and
materials are unchanged.

Both grooms use 240 layered, tapered cards over a fitted root scalp, with
51,712 close triangles and a separate 2,368-triangle distant groom. Player
hair vertex RGB encodes across-card U, root-to-tip V and a constant clump seed;
the opaque root scalp uses B=1. The native color and shadow shaders share the
same coverage function. Interpolated scalp-volume normals and a continuous
comb direction avoid rectangular highlights between overlapping cards.
This is an alpha-tested game groom, with distance-filtered fiber detail and
directional highlights, rather than a full strand scattering simulation.

The earlier generated palm/finger surface has been replaced by retained
anatomical topology from the already authorized CC0 Blender Studio bundle.
Joint folds, metacarpal webs, nail beds and palm creases are part of the mesh.
The three hand LODs contain 33,982 / 6,482 / 1,982 triangles. Sixteen native
joints retain the established sword, bow and staff sockets; the relaxed source
phalanges are fitted to the native bind before posing, avoiding double curl.

Both forearms meet the hand on the same elliptical wrist contour, with matching
surface tangents and skin tint. Hidden planar caps preserve closed meshes.
The wrist contour follows the palm joint on both surfaces, instead of exposing
overlapping rounded ends. Existing stature and the rest of the body anatomy
are retained; the bounded body LODs are re-exported around this junction.
Motion clips, fitted footwear and clothing/equipment archives are unchanged.

Current editable sources are `assets/authored/player-anatomy-v32.blend`,
`player-portrait-v32.blend`, `player-female-body-v32.blend` and
`player-hands-v32.blend`. The hand source includes its native bind, weights and
an authoring-only open/relaxed/grip inspection action; that action does not
replace the game's existing locomotion or combat clips. Source and export
hashes are recorded in the existing anatomy/portrait manifests and the new
`assets/authored/player-hands-v32.json`. Preserve these sources, including the
retained high-resolution anatomy, when making subsequent edits.

Close head imports are bounded to 80,000 triangles; each portrait LOD family
allows 6 MiB / 146,000 triangles. Hand imports allow at most 34,000 / 6,500 /
2,000 triangles. The additional hair depth stages are included in shader
reflection checks; opaque objects continue using the depth-only shadow path.

The ignored local review folder is `.blender-local/player-refinement-v32-20261203`.
It retains before/after native captures, source backups, checks and review clips.
Validation passed 19 targeted Release suites and nine Debug suites, including
topology, skinning, equipment clearance, attachment LODs and shader contracts.
All six maintained game builds were rebuilt and launched successfully; embedded
anatomy, equipment and motion archives match the current source exports. Male
and female saved appearances were separately restored in the Release game.
The measured maximum wrist separation across both bodies and all three LODs
was 0.049 mm. The complete static mesh set occupies 200,501,712 bytes. Hash
checks preserve 128 collection, NPC, clothing, footwear and motion assets.
`review.html` contains 120 native comparison images and 12 motion review videos;
`delivery.json` records the final checks and counts.

Reference study used the supplied character sheet and recorded footage, the
[Blender Studio base-mesh workflow](https://studio.blender.org/training/realistic-human-research/use-of-base-meshes/),
and [Digital Humans](https://dev.epicgames.com/documentation/en-us/unreal-engine/digital-humans?application_version=4.27).
The existing source bundle's CC0 license is listed separately on
[Blender's demo assets page](https://www.blender.org/download/demo-files/#assets).
No additional assets were downloaded. This remains a game-art refinement,
not a claim of photographic likeness or a new animation library.

## Previous anatomy, complexion and tailoring pass (2026-12-03, v31)

The following records the preceding v31 baseline; v32 sources and portrait,
hand and wrist details above supersede the corresponding v31 descriptions.

Both playable models now use the retained Blender Studio anatomy with a denser
close mesh: 64,000 male / 63,998 female body triangles and approximately 60,000
head triangles per model. Body distance LODs remain 7,000 / 1,800 triangles;
head distance LODs remain approximately 7,000 / 1,200. The extra close geometry
supports clavicular/scapular planes, forearm landmarks, cheek planes, under-eye
folds and asymmetric nasolabial/forehead creases. The fitted wrist, ankle and
neck connections, stature and equipment interfaces are retained.

Current editable anatomy sources are `assets/authored/player-anatomy-v31.blend`,
`player-portrait-v31.blend` and `player-female-body-v31.blend` (the latter includes
the female head and groom). Preserve these sources for subsequent work rather
than restarting from older generators. The corresponding manifests are
`assets/characters/player-body-source.json`, `human-faces.json` and
`assets/authored/female-body.json`; they record source and runtime hashes.

Player eyes use one corneal globe with a radial iris, limbus and pupil. Gaze is
expressed in canonical eye coordinates, so female stature does not enlarge the
iris; eyelid deformation occludes the same surface. Player skin has regional
roughness and two bounded specular lobes. NPC face/scalp geometry and their
existing shading paths are preserved. Hair adds individually tapered ribbons
over the retained scalp; the backing is reduced separately to avoid destroying
thin strands during decimation. This remains opaque game hair, not a full
strand/transmission renderer or scan-based photorealism.

Six torso variants per sex now carry unequal waist-tension folds, underarm fans
and elbow compression folds, with restrained fabric/leather wear. The male
source remains `assets/authored/oldstyle-classes.blend`; the current female
source is `assets/authored/player-female-wardrobe-v31.blend`. Their native KIT1,
GWT2 and FGK1 resources are embedded normally. All 54 other male equipment LOD
records and 12 other female equipment LOD records remain byte-identical. The
collection's thirteen models, NPC portraits, v30 motion archive and fitted boots
are unchanged. Fine arming-cloth underlayers replace the coarse body weave.

Close-model budgets are explicit: each body archive is bounded to 4 MiB, with
32,768 vertices / 65,536 triangles in its close mesh; older distance limits
remain. Player head imports allow 60,000 triangles, groom imports 54,000, and
each complete portrait LOD family is bounded to 5 MiB / 126,000 triangles.
NPC and reusable-prop budgets are unchanged.

The local ignored authoring, preserved before copies, native captures and
comparison page are in `.blender-local/player-refinement-v31-20261203`.
`review.html` compares the same cameras and lighting; the motion videos use
native game frames at their recorded playback rate. Art scripts are not tracked.
Reference study used the supplied `D:/assets/learning_material/1.jpg`, `3.jpg`
and `character_creating.mp4`, plus Epic's primary documentation on
[Digital Humans](https://dev.epicgames.com/documentation/en-us/unreal-engine/digital-humans?application_version=4.27)
and [Creating Human Skin](https://dev.epicgames.com/documentation/unreal-engine/creating-human-skin-in-unreal-engine?lang=en-US).
The relevant principles are separate facial folds and pore detail, regional
roughness, and bounded skin reflection. No external assets were downloaded.

Validation: all 17 targeted Release suites and nine Debug suites pass. The
six current game/launcher builds (Ninja Release/Debug, Visual Studio
Release/Debug, and frontier native/debug) were rebuilt; each game EXE passed
fixture-save startup/render checks. Embedded anatomy, motion, wardrobe and
weight archives match the current files exactly, and compiled portrait,
footwear and shader headers agree across all six builds. A female fixture also
restores and renders in the main Release game. The fitted-boot regression checks
496 enclosed calf samples, with maximum shell clearance 0.01613 m.

The same `FaceTests` geometry accounting increased from 188,843,128 to
196,117,816 immutable mesh bytes (+6.94 MiB); this is geometry storage, not a
measurement of total memory or frame rate. `delivery.json`,
`embedded-resources.json`, `runtime-verification.json` and `preservation.json`
in the local review folder retain the checks and hashes. The review contains
60 before / 60 after views and twelve 54-frame native clips at 20 Hz.

## Fitted limb equipment and armed flight (2026-11-05)

Six appended Blender parts replace repeated guard plates and generic cuffs:
warrior bracers, greaves, poleyns and thigh plates, scout bracers and mage cuffs.
Each has a separate shaped shell, edge treatment and fastening geometry, plus
a reduced distance LOD. Metal retaining straps sit behind their plates. The
runtime fits the parts to the final solved limbs; the knee fitting follows the
shin instead of staying upright while the leg bends.

Three new equipped jump actions retain the accepted jump's body/foot channels
and author separate arm and weapon trajectories for sword, staff and bow. The
runtime samples their flight and recovery portions while retaining existing
landing/contact clocks. The sword stays forward and beside the body; it no
longer makes the unnecessary overhead lift found during review. Bow activation
starts from an upright bow direction instead of a lowered sword direction.
The carried bow has no unsupported arrow. A nocked arrow appears during the
actual draw, disappears at release and remains absent during recovery.
Shield, gripping palm and occupied-offhand release socket share the forearm
frame, including legacy shield geometry.

All previous 27 native geometry parts, 54 motion records, 48 Blender actions,
existing source mesh objects and garment weights are preserved. Original
collection copies, anatomical body, faces and hair remain unchanged. New local
scripts, before copies, preservation evidence and native review are under
`.blender-local/limbs-flight-20261105`.

The 33-part KIT1 archive occupies 23,107,884 bytes; the six added high-detail
parts contain 63,896 triangles in aggregate, with separate reduced LODs.
Validation passes thirteen Release suites and eight Debug suites. After the
final arrow-visibility correction, draw/release/carry/flight checks are repeated
in both configurations and native archery captures are regenerated. All six
game/launcher builds are synchronized; fixture-save launches and embedded
resource hashes are verified after that correction. The local
`.blender-local/limbs-flight-20261105/review.html` contains the actual native
models, detail views and motion sequences at their recorded speed.

## Upper garment articulation pass (2026-11-05)

The accepted upper garments now have anatomically fitted, weighted sleeves and
connected armholes. Fabric bends from pelvis to chest; waist fittings keep their
own attachment. Shoulder caps, sword details, bow grips and staff fittings are
refined. `player-motion-v6.blend` supplies revised carrying arms for the three
classes in all walk/run directions. Native lower-body and attack channels remain
unchanged. See [the revision record](equipment-articulation-revision.md).
All six game/launcher builds contain the revision and pass fixture-save smoke
launches. Final native review is `.blender-local/equipment-20261104/review.html`.

## Current tailoring and attack pass (2026-11-02)

Six chest variants, three whole split hems and three belt/pouch assemblies are
reworked against the user's `3.jpg` reference. The hems now carry native skin
weights and reuse the body's palette; waist anchors stay fixed and the lower
cloth follows the legs. Fine cloth surface detail and local shadow reception
replace the former corrugated appearance. Four authored sword/staff attacks
have compact preparation and longer settling within unchanged contact clocks.
Faces remain frozen. See [the revision record](class-tailoring-motion-revision.md)
for exact source preservation, archive budgets, references and limitations.
All six game/launcher outputs are synchronized and smoke-checked with fixture
saves. Thirteen distinct Release and ten Debug suites pass; the revision record
documents the Debug-only timeout correction. Native comparisons and motion are
in `.blender-local/reference-pass-20261102/review.html`.

## Previous tailoring pass (2026-10-31)

The world art expansion also updates the editable class source and both runtime
LODs of each coat panel: waists are narrower, depth folds are softer, and mage
shoulders are less wide. The same contour field is applied to source and KIT1
geometry. All 27 items, interchangeable equipment, grip sockets, body anatomy
and 54 player motion tracks are retained. The earlier source is backed up under
`.blender-local/world-art-20261031/before`; compare the source hash recorded in
`oldstyle-classes.json` before later regeneration.

## Sources and exports

- `assets/authored/oldstyle-classes.blend`: 33 editable equipment parts. The
  warrior uses the accepted Dawnwarden cuirass and shoulder meshes; Moonweaver
  garments are retained as tailoring references. Other equipment uses connected
  profiled surfaces, panels and fitted paths with seams, bindings and fasteners.
- `oldstyle-classes.kit`: bounded KIT1 archive, 33 items with two mesh LODs each,
  vertex colors and native material IDs. Resource 305 embeds it in client hosts.
- `oldstyle-classes.json`: per-item vertex/triangle counts and archive hash.
- `class-garments.weights`: bounded GWT2 skin weights for six upper garments,
  three whole hems and three waist assemblies with distance LODs, embedded as
  resource 306. The editable source also
  contains corresponding vertex groups and a native ten-bone bind rig.
- `player-body.skin`: 26,028 / 5,000 / 1,400 body triangles. The anatomical source
  is unchanged. Covered torso/upper-hip vertices receive a continuous local fit
  beneath the layered outfit;
  the bare body, neck and arms keep their original shape.
- `assets/characters/player-head*.obj`: 15,997 / 3,000 / 480 head triangles;
  hair uses 4,993 / 399 triangles. Source hashes remain in the provenance JSON.
- `player-boots.blend`: separate editable fitted upper and layered sole from
  the existing human study. `assets/characters/player-boot*.obj` contains
  8,000 / 1,000 triangles, with a shaped vamp, ankle, heel and darker welt.
  Worn boots use this geometry at 0.145 × 0.23 × 0.30 metres instead of the
  rounded reusable boot and duplicate flattened sole. Bare feet retain their
  separate fallback. Provenance is in `player-boot-source.json`.
- `player-motion-v7.blend`: editable 57-bone action library; `player.clips`
  contains 51 authored actions plus six compatibility tracks, totaling 439,140
  bytes. It retains the PCL2 contract and the earlier track indices.
  Earlier v4/v5/v6 sources are retained. V7 appends three equipped jumps and
  preserves all 54 accepted native records. Their foot, hip and torso channels
  are copied exactly from the accepted unarmed jump.

The anatomical source remains unchanged at SHA-256
`bbb0590a5dd6a06c0ea20004ac5c6cdda0f3f1754dc18407dde3ed6b53625e79`.
The original collection was compared, backed up and refined on 2026-10-31;
both editable copies are synchronized. See `world-art-revision.json`
and [blender-assets.md](blender-assets.md) for source hashes and geometry counts.

Authoring/export scripts, full motion studies, backups and build logs are
under the ignored `.blender-local/oldstyle-three-classes` and
`.blender-local/refinement-20261031` and `.blender-local/world-art-20261031`
directories. Compare
editable source hashes before any later regeneration to preserve user edits.
Blender is not needed to build or run the exported game.

## Equipment and motion

Warrior: arming doublet, shaped breastplate, articulated shoulder plates, sallet,
wood/iron shield and two forged swords. Archer: textile and leather jerkin, hood,
quiver, small shield and two yew/reflex bows. Mage: layered wool, hood, a split long
coat, grimoire, ward shield and two wood/iron/quartz staves. Worn metal, leather
and cloth have separate roughness layers; they use subdued colors and fine weave.

The higher-density meshes share immutable buffers. Equipment remains removable;
skin, hair and garment dye remain customizable. Cloth parts of the added
equipment follow the selected dye while leather and metal keep their authored
palettes.

V3 reduces gait bounce and adds stance loading, counterrotation and attack settle.
V4 adds relaxed weapon carrying, separate directional equipped gaits, socket-based
grip export, continuous carry/guard transitions and one-handed staff transport.
Sword/staff hand targets retain the authored paths and two-hand staff constraint.
Bow guard, draw/release, power release and equipped walk/run are separate actions.
The archer holds the bow in the right hand, draws with the left and stows an
equipped shield on the back. The native bow bends, the string draws, and the
nocked arrow releases using the same deformation in color and shadows.

Attack contacts/releases remain authoritative. Recovery outlasts the combat
timer; interrupted actions freeze and fade. Bow timing preserves the held draw
instead of skipping it through an arc-length timing map. Short existing combat
windups still limit how slowly anticipation can play without changing gameplay.

This is target retargeting to the existing ten-bone body and finger rig, with
foot IK; it is not playback of every source bone. Materials approximate the
Blender source. The three focused classes use weighted whole hems with bounded
secondary motion, not cloth simulation; other class fallbacks retain articulated
panels. These are
game assets and do not establish photorealism or final art acceptance.

## Review

Previous world/tailoring pass: eleven relevant Release suites and five Debug
suites pass. The final game launches and renders the three class fixtures;
Visual Studio Debug smoke passes with Mage. Current world captures and the
34-model gallery are under `.blender-local/world-art-20261031`; the class
equipment and motion captures remain in `build-ninja-release/oldstyle-review`.
Two startup tests that timed out during concurrent compilation passed when
repeated without the builds. The final stationary-spawn CPU p50/p95 is
1.926/2.777 ms, with 150,400,656 immutable mesh bytes; see
[blender-assets.md](blender-assets.md) for measurement scope and limitations.

Earlier validation history follows.

2026-10-31 refinement: twelve targeted Release suites and five Debug suites
pass across geometry, authored actors, body, hands, attachments, equipment,
character selection, launcher, motion and archive decoding. The final coat
clearance change was rechecked with native equipment/animation captures,
attachment LOD and authored-actor tests. Native `GeometryTests` now also passes;
the older terrain-budget failure described below belongs to the previous pass.

`build-ninja-release/oldstyle-review/weapon-carry-v4.gif` shows the three classes
at real-time 20 Hz through idle, walking, running, attacking, recovering and
returning to relaxed carrying. `weapon-carry-v4-contact.png` compares selected
moments. The images use the actual game renderer and presentation controllers.

Release smoke checks pass with all three class fixtures; Visual Studio Debug
smoke passes with Mage. The final hidden 1280x720 stationary-spawn benchmark on
RTX 4060 records CPU p50/p95 1.610/2.263 ms over 240 frames and 76,208,256
immutable mesh bytes. Only nine GPU observations were available, so no GPU-tail
or interactive-FPS claim is made. Raw output is in the ignored
`.blender-local/refinement-20261031/benchmark.txt`; player saves were not used.

Normal launch: `build-ninja-release/MediterraneanLauncher.exe` (or the
`RPGNative.exe` beside it). The same assets and animation are included in
`build-ninja-debug` and the Visual Studio `build-local/Debug` build. The launcher
starts its sibling game executable; an older build folder keeps its older art
until rebuilt. No Blender step or separate asset installation is required.

`OldStyleArtTests` validates all class-archive triangles and captures both weapon
tiers, helmets, shields, rear views and normal/heavy attacks for all three
classes. Current captures are in `build-ninja-release/oldstyle-review`;
the earlier comparison sheets and GIFs remain in
`build-oldstyle-release/oldstyle-review`.
`AuthoredLocomotionTests` checks contacts, timing, interruption, bow nock reach,
multi-refresh-rate motion and unchanged simulation snapshots. Body, hand,
equipment and attachment-LOD tests cover surrounding presentation contracts.

Validation on 2026-10-30: all 12 targeted Release and seven targeted Debug suites
pass. Debug smoke passes with the archer fixture. Release smoke
launches for all three classes pass device/shader creation, fullscreen recovery,
resizing and world/UI capture. Review files `three-classes.png`,
`basic-attacks.gif` and `heavy-attacks.gif` show native output; GIFs preserve
the 20 Hz capture timing. They are inspection sequences, not an FPS benchmark.

Main-build integration on 2026-10-30: rebuilt both Ninja configurations and
Visual Studio Debug, including their sibling launchers. Eight targeted suites
pass in `build-ninja-release` (launcher, character selection, equipment, native
art, body, authored locomotion and archive decoding); four pass in
`build-ninja-debug` (launcher, character art, body and archive decoding).
The actual Release game passes smoke startup/render checks with Warrior,
Scout and Mage fixture saves, and Visual Studio Debug passes with Scout.
These checks use build-directory fixtures, not player saves. Native world
captures are `build-ninja-release/oldstyle-review/integrated-*.png`.

The broad `GeometryTests` run also inspected the new meshes but stopped at its
existing terrain budget assertion after the concurrent map expansion. That
unrelated assertion is not counted as a passing suite above. Class geometry is
separately checked in `OldStyleArtTests`; world/roadmap work is outside this pass.

Reference research used the supplied Allods images (especially `3.jpg`), the
[WoW hunter class](https://worldofwarcraft.blizzard.com/en-gb/game/classes/hunter),
the [Met brigandine](https://www.metmuseum.org/art/collection/search/27686), and
the [Walters archer's sallet](https://art.thewalters.org/object/51.466/).
No external files were downloaded for this pass.
