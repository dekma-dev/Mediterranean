# Petite female player model

An independent adult female model is embedded in the native DirectX 11 client.
The resting figure is approximately **1.59 m** tall, with a slender waist and
limbs, a narrower shoulder span and the proportions of the realistic female
Blender Studio base. It does not reshape the existing male player or NPCs.

## Selecting the model

Set the presentation variant on the outfit passed to `DrawCharacter`:

```cpp
auto outfit = CharacterOutfit::From(inventory, classId, appearance);
outfit.model = visual::BodyModel::Female;
DrawCharacter(renderer, position, base, yaw, color, swing, gait,
              outfit, dynamics, actorId);
```

Character creation now exposes **Male / Female** (Russian: **Мужской / Женский**)
on the appearance page. `Appearance::sex` selects the outfit model through
`CharacterOutfit::From`; callers no longer need to override the model manually.
Randomizing colors preserves sex, appearance undo restores it, and changing
class or returning to the preceding page preserves the choice.

Save version 25 stores sex as the fourth `APPEARANCE` field. Versions 1--24
continue to load as male. Unknown or missing version-25 values reject the save
transactionally. New-character creation, roster reload, restart and entering
the world preserve the selected body. Class rules and collision sizes are
unchanged. Skin tone, hair color, dye and interchangeable equipment retain
their existing inputs. Portrait framing, cast sockets and weapon trails use
the selected model's scale.

The model uses the current locomotion and weapon clips. Its presentation scale
is 0.88; the shoulder inset is 3.5 cm per side in canonical bind space. The
existing IK solver receives adjusted local contact offsets. Equipment, eyes,
hands and shadows share the actor's scale; subsequent actors restore their own
scale. This is reuse/retargeting of existing motion, not a new female motion set.

## Editable assets

- `assets/authored/player-female-v1.blend`: assembled native resting inspection;
  the hidden `EDITABLE` collection contains the anatomical source and 15-bone rig.
- `assets/authored/player-female-anatomy-v1.blend`: dense continuous female body,
  separate portrait/eyelids and connected shoulder-length hair surface.
- `assets/authored/player-female-wardrobe-v1.blend`: fitted clothing for warrior,
  scout and mage; two torso tiers and separate skirts/belts.

The body source has 60,477 vertices; the portrait has 59,272. These are authored
source counts, not per-frame GPU counts. Body runtime LODs contain
32,000 / 7,000 / 1,800 triangles. Portrait LODs contain
31,980 / 7,000 / 1,200 triangles; hair uses 10,000 / 2,500.
The garments have their own reduced LODs. Their closed sleeves, convex torso
panels, edge bindings and lacing are modeled surfaces.

The assembled inspection is a posed snapshot of the native character. Edit
anatomy and skinning in the accompanying source collection; the existing motion
authoring file remains `assets/authored/player-motion-v28.blend`.

## Runtime assets

- `female-body.skin`: existing validated PSK1 format, resource 307.
- `female-garments.kit`: bounded FGK1 archive, resource 308; twelve garment parts
  with two LODs, material/color vertices and four source bone influences.
- `assets/characters/female-{head,head-medium,head-far,hair,hair-low}.obj`:
  independent compiled portrait meshes.

FGK1 validates sizes, part order, coordinates, normals, materials, indices,
weights and reduced LOD counts before immutable GPU upload. Female mesh IDs are
appended, preserving existing mesh IDs. Body and attachment LOD selection share
the actor's decision. Weapons, shields and rigid fittings retain the existing
class identities; boot and armor fitting widths are adjusted for the petite body.

`FemaleCharacterTests` checks archive rejection, distinct body selection,
garment/LOD mappings, limb lengths during locomotion and weapon actions, and a
mixed male/female scene in the native renderer. `GeometryTests` has separate
female portrait and wardrobe budgets. It also accounts separately for the
pre-existing dense male portrait and capes; small props and NPC portraits
retain their original bounds.

Local visual review, motion captures, build/test logs and preservation hashes
are in `.blender-local/player-female-v1-20261128/`. Authoring and review scripts
remain ignored by Git.

## Provenance and preservation

The female anatomy is derived from the **already downloaded Blender Studio
Human Base Meshes v1.4.1 realistic female (CC0-1.0)**. No new download was made.
The user's supplied female fantasy-warrior screenshot guided stature, silhouette
and dress. New tailoring uses that anatomical surface; skirts, belts, weapons
and rigid equipment retain the existing project artwork.

All prior character/collection asset files were hashed before work. The male
body, male portrait, NPC faces, motion archive, original class wardrobe, and
both user collection `.blend` copies are preserved byte for byte. Resource
registration and native presentation code add the new independent variant.
