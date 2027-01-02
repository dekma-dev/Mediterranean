# Blender collection in the native renderer

## Campaign equipment and residents

Use `assets/authored/nightwatch.blend` for the latest township patterns (parts 32–43).
The hidden **Township** collection holds both levels in local metres. The integer
`campaign_record` is twice the part number plus the level. Use `MaterialID` and
the original float RGB values stored in `DyeLinear` for these meshes.

For parts 0–31 edit `assets/authored/campaign.blend`. The **Close** and **Distance**
collections each have one object per part. Distance is hidden by default.
Keep the integer object properties `part` and `lod`. The gallery offsets
only arrange the Blender view. Apply neither the offsets nor a second
character scale when exporting. Work in local metres and map Blender
coordinates and normals to (X, Z, −Y). Preserve the point attributes
`KIT_material` (material number) and `Wear` (linear RGB). Raise each linear
channel to the power 1/2.2 when writing the runtime colour.

`assets/authored/campaign.kit` is RCDATA 313. Write little-endian uint32
header words `CMP1` (0x31504d43), 1, 44, 2, then each part in order,
close first and distant second. Each mesh starts with uint32 vertex and
index counts. Write ten float32 values per vertex (position, unit normal,
RGB, material ID), followed by uint32 triangle indices. Keep the archive
within 24 MiB. The decoder and GeometryTests validate both detail levels.

| Parts | Fitting |
| --- | --- |
| 0–15 | Four trophy variants each for sword, bow, staff and sceptre, in the order Rustedge, SignalWeapon, ReefWeapon, FirstLight. Keep the origin at the grip, sword tip at Y 0.96 m, bow tips at ±0.64 m, arrow material 6 and string material 15. |
| 16–18 | Priest's ordinary and veteran weapons, then the reef shield. The shield grip matches the existing offhand socket. |
| 19–27 | Ember coat, tide cuirass and fang mantle. Each has a warrior, light and female fit in that order. |
| 28–31 | Courier sash and travel clasp. Each has a male and a female fit. |
| 32–38 | Key apron, keeper's stole, survey case, herb satchel, axe harness, quarry apron and hunter harness. |
| 39–42 | Archivist ledger, marshal baldric, captain gorget and warden tabard. |
| 43 | Keeper stole fitted over the light coat. The giver uses the full fit in part 33. |

The pelvis and chest groups in Blender preview the runtime weights.
`classart::GarmentInfluences` blends the chest from zero at 0.975 m to
one at 1.165 m with smoothstep. Belts follow the pelvis throughout.
The 44 parts contain 624,394 close and 137,624 distant triangles in total.
These are library totals. An actor draws only its selected parts at one
level of detail.

These outer layers use the same skeleton as the underlying coat.
Elian and Serevan keep their original `collection01` actors in the world.
The tabard and ledger share the palette returned by `DrawAnimatedAsset`.
Apply `campaignGear::ResidentFit` only on those two taller world rigs.
The portraits have the smaller resident rig and a separate outer garment fit.
`WardenTabard` sits behind the guardian's original medallion at Y 1.085 m.
Keep the contrasting trim above the belt on the portrait rig. The town
watch portrait uses articulated shoulder, elbow, wrist and knee fittings
and the grip-local six-flanged `WardenMace` built in `Geometry.cpp`.
The other paladins retain their existing mace. The archivist's ledger is
tilted towards the sternum on the taller rig only.
`game/CampaignGear.h` maps the equipped item IDs to meshes. Faces, class
selection, loot, stats and saves are independent of this archive.

## Warrior sword and bracer fittings

`assets/authored/guardian-swords.blend` contains the player's arming
sword and the veteran's sword. The hidden blade and oval grip profiles
from `oldstyle-classes.blend` are fitting guides. The two display offsets
of ±19 cm along X stay in Blender. Export in object space with the origin
at the grip socket. Convert Blender (X, Z, −Y) metres to OBJ decimetres.
Positive OBJ Y runs towards the tip, X runs between the cutting edges,
and Z is normal to the blade face. Preserve split normals and the Patina
vertex colours. The runtime converts each OBJ unit to 0.1 m.

Each sword has blade, hilt and inlay exports in
`assets/characters/guardian-{arming,vigil}-{blade,hilt,inlay}[-low].obj`.
Export the identical leather winding once as `guardian-sword-grip[-low].obj`.
The renderer combines steel, worn metal and leather into one mesh per
variant at load time. The arming sword uses 27,718 / 4,682 triangles
and the veteran sword uses 30,022 / 4,938 at the two distances.

`assets/authored/guardian-bracer-liner.blend` fits the inside of both
retaining straps on the WarriorBracer shell. The hidden shell is a guide.
Export only `guardian-bracer-liner[-low].obj` in the kit's local coordinates.
After the axis conversion above, divide position components by
(0.145, 0.21465, 0.145) metres and transform normals by the inverse
transpose. The pad and the original plate share the same wrist-to-elbow
transform in both LODs. The NPC kit retains its original geometry.

## Warrior gauntlets and mantle fastenings

`assets/authored/guardian-gauntlet.blend` contains the dorsal plate and
the wrist lame. The hand is a fitting guide. Export the plates as
`guardian-gauntlet[-low].obj` and `guardian-wrist-lame[-low].obj` in
object space. The dorsal plate follows the palm. The lame pivots at the
solved wrist and shares the bend with the forearm. Keep the palm side
cut back so the lining clears the oval grip during a return cut.
Include the matching `Russet wrist return` or `Russet wrist return low`
in the wrist export. The leather folds sit under the steel at the same
pivot. With the return fitted, the wrist plate has 6,684 triangles up
close and 1,086 at distance. The forearm and the rotating bracer share
the roll from `armor::ForearmRight` while the palm retains its full turn.

`assets/authored/guardian-mantle-clasp.blend` contains both warrior fits.
The four yokes copied from `gothic-mantles.blend` serve as fitting guides.
Export only `guardian-mantle-clasp[-slim][-low].obj`. The slim cut fits
the female yoke. Both pairs use the chest joint with a shared local
origin at (0, 1.43, −0.21) metres. The display offsets stay in Blender.
For both files convert local positions to (X, Z, −Y) decimetres, rotate
the split normals and convert the linear `Temper` colours to RGB with an
exponent of 1/2.2. Check both detail levels with `GeometryTests`.

## Moving cloak panels

`assets/authored/guard-traveller-mantles.blend` holds the two moving
panels. The hidden yokes from `gothic-mantles.blend` are fitting guides.
Export Watch and Traveller to `assets/characters/guardian-watch-mantle.obj`
and `assets/characters/guardian-traveller-mantle.obj` respectively. Keep
the collar pin at local zero, ignore the display offset and use (X, Z, −Y)
in metres. Preserve the split vertices along the binding and smooth each
connected piece. The guard has 17,024 triangles and the lighter cut 12,832.
The two shoulder darts open into box pleats. Keep the lining, raised
side gores and split binding together when adjusting the uneven hem.
Check the back of each knee on the falling side of the stride.

Export the point attribute `Cut` directly as linear vertex RGB. Red and
green store distances in metres to the selvage and the cut hem. Blue is
the absolute coordinate across the pattern, zero at the spine. Refit
these distances when moving a dart. The mesh loader puts the smaller
distance into the opaque cloth's alpha channel. The embroidery shader
uses that margin on both faces, with the crest confined to the outer nap.

The moving panel uses five rails with seven rows. `CloakMotion` advances
the rails and angular inertia at 240 Hz. `mantle::Fit` projects the
assembled panel in shoulder space, including its rotated hem. The first
row stays fixed to the garment. Keep the two backing surfaces in
`mantle::Pattern` aligned with `BuildMesh` and `FittedCloak`. The latter
transports pleats, wool thickness and the rolled binding on the same
cubic spline in the scene and shadow passes. The solver allows gathering
and uses body contact envelopes. It does not simulate self-contact.
The binding retains velocity in actor space when the collar moves. The
fitting pass projects this travel into the rotated collar frame before
applying leg contacts. The thigh and calf use the final hip, knee and
ankle from the same pose that drives the boot. Both segments share one
pressure maximum at the knee. The heel sweep follows the back of the
sole as it rolls off the ground. The corners beyond the tapered backing follow
the spline's end tangent. Run `GeometryTests`, `AnimationTests` and
`ShaderContractTests` after changing the cut or rails. The motion pass
of `AuthoredLocomotionTests` also covers the lift and return of the
weapon arm, moving cuts at 4 and 7 m/s on both bodies, and continuity
between the ankle and its contact in the collar frame.

## Suspended thigh armour

`assets/authored/guardian-tassets.blend` holds the paired buckle straps,
upper plate and hanging lower plate for the armoured player warrior.
The hidden cuisse from `oldstyle-classes.blend` is a fitting guide only.
Each visible part has a matching distance mesh. Both legs share these
buffers, with 7,424 triangles per side up close and 1,568 at distance.

Export the six local meshes as
`assets/characters/guardian-tasset-{mount,upper,lower}[-low].obj`.
Use the arm harness convention below. The face points along Blender -Y,
the pivot runs along X and one OBJ unit represents half a metre. Keep the
lower plate origin at its own hinge. Its -91 mm Blender Z translation is
for assembly preview only. Baking this translation would double the drop.

`armor::Tasset` fixes the straps to the belt and carries the lower pin
through the upper plate's rotation. Each solved thigh can push its own
plate forwards. `FootSolver` advances the damped return once per grounded
update so multiple camera and shadow passes cannot advance the swing.
The plates need the warrior's armour, tunic, belt and trousers together.
The first two normal matrices at `visual::drapeSlot` carry the socket,
hinge axis and two plate normals in actor space. `DrapeOverLegs` uses the
same plates as the mesh pass to keep the embroidered hem under the steel.
Zero socket width disables the stop. When changing the thigh profile,
check the longitudinal ridge samples in `armor::SeatCuisse` against the
edited `WarriorThigh` mesh at maximum knee lift.
Run `AuthoredLocomotionTests --fittings-only` for both builds and sides.

## Articulated knee defence

`assets/authored/guardian-poleyn.blend` contains the knee cop and one
sliding lame at each of two detail levels. The upper slide instances
the lower mesh. The hidden class kit collection contains fitting guides
from `oldstyle-classes.blend`. The original kit remains the NPC source.

Export the local mesh of `poleyn` and `knee-lame` in each armour collection
using the arm harness OBJ convention below. Omit the rotated instance and
the guides. The origin is the knee pivot, the rivet axis is Blender X and
the finished face points along Blender -Y. The four OBJ files follow the
`assets/characters/guardian-<part>[-low].obj` naming convention.

`armor::Poleyn` orients the cop halfway between the thigh and shin. The
two slides share the rivet axis and each takes half the remaining angle.
The upper instance rotates half a turn around its outward normal. The
warrior draws 9,544 triangles per knee up close and 1,928 at distance.
The raised centre and twin bronze leaves follow the front of the cup.
Keep the lining tucked inside the rolled brass band on both detail levels.
The rivet bases on the near mesh follow the flutes of the sliding plate.
Both legs and both player builds share the same four buffers.

Run `AuthoredLocomotionTests --fittings-only` for the pivots and
`--capture-stride` for the running and cutting poses. `AnimationTests`
checks that lateral changes carry through the cloak over time and that
running backwards unloads the cloth. The torso and the final boot
positions drive the same drape in the colour and shadow passes.

## Fitted footwear and articulated sabatons

`assets/authored/guardian-sabatons.blend` contains three rigid parts in the
Sabaton collection and three matching distance meshes. The fitted boots
and the smaller instanced fittings are guides. Export the local geometry of
the two armour collections, omitting object translation. Use the arm
harness OBJ convention below. The origin is on the ground directly below
the ankle, with the toe along Blender -Y. The lined instep, sliding lame
and toe cap share that origin. They cost 5,708 triangles per foot near
the camera and 896 at distance. Both feet use the same buffers.

The v30 fitted boot files remain the source. `BuildMesh` corrects the
inverted close left female shell and straightens the last below the cuff
once at load. The Blender guides already contain those corrections.
Avoid exporting the guides over v30, which would apply them twice.
`armor::Sabaton` scales the fastenings for the smaller boot and evaluates
each plate on the tangent of the same sole curve used by the leather.
The armoured warrior needs both boots and armour equipped. Other outfits
keep the leather and share the corrected heel and toe alignment.

The editable calf extensions are in `assets/authored/guardian-gaiters.blend`.
Each right-hand pattern has 288 triangles at close range and 192 at distance.
The fitted v30 boots in the scene are guides. Export the four gaiter objects
in metres with Blender X, Z, −Y mapped to engine X, Y, Z. Omit the horizontal
display offset and retain the slim object's 6 mm offset along Blender +Y. `BuildMesh` mirrors the left piece, reverses its winding and
fits the slim pair to their separate boot centres. The top must end below
0.413 m to stay clear of knee flexion. The upper shares the boot draw,
ankle weights and shadow pass. The stitching follows bind coordinates.

In `ArticulateTorso`, the two segments of each flexible limb share a
transition centred at their bind joint. Paint the shoulder, hip and wrist
influences in the original archive. The runtime redistributes only the
combined upper and lower limb weight near the knee or elbow. Keep both
sides of material splits coincident when editing the anatomical meshes.

The field player advances the cloth once after `FootSolver` has resolved
the current collar, elbows, wrists, knees and heels. `State::UpdateCloak` uses the
sleeve velocity at each contact relative to that fold of fabric. Other
callers retain the single-update path. The attachment is sampled after
the pelvis reach correction. The five rails respond to translation and
rotation on the physics clock. A jump releases the foot
anchors while the fitted collar keeps its velocity through the flight.
Relocation clears this history. The solver samples both tapered sections
of each sleeve and resolves a shared elbow contact once. The free rows
below each clasp pick up the acceleration of that shoulder in collar space.
The first two rows stay pinned. Camera and shadow passes only read the
visible pose.

## Elbow armour and sleeve fit

The equipped player's elbow now uses `assets/authored/guardian-winged-couter.blend`.
Keep the old cup hidden as a guide. The new cup retains its back, lining and
strap, with a pair of fluted wings over the hinge. Export the four objects
with the `runtime_asset` property to
`assets/characters/guardian-{winged-couter,elbow-lame}[-low].obj`.
Use local positions `10 * (X, Z, -Y)`, rotated split normals and linear
`Paint` vertex colours to the power 1/2.2. The baked display height stays
in Blender. The cup and slide together use 14,804 triangles per arm
near the camera and 1,376 at distance. Both sides share the meshes.

The three parts rotate around the same solved elbow. The upper plate
follows the humerus, the cup bisects the bend and the slide turns halfway
between the cup and forearm. The bracer can still follow wrist pronation.
Run `GeometryTests` and `AuthoredLocomotionTests --fittings-only` after
changing the lip, origin or scale of either detail level.

### Upper plate and original fitting guides

`assets/authored/guardian-arm-harness.blend` keeps the pauldron and
bracer from `gothic-fittings.blend` as fitting guides. The four objects
with the `asset` property form the original study. For the runtime
rerebrace, include the matching `Chased lancets` or `Chased lancets low`
in the same OBJ as the shell. The resulting upper plate has 2,968
triangles up close and 416 at distance.
Only the upper plate is still used directly. The upper plate (rerebrace) and open elbow
cup (couter) each have a near and a low mesh. Their common local origin is
the elbow. Ignore the display translation in the Blender scene. For the
vertex-coloured OBJ files in `assets/characters`, use local positions
`2 * (X, Z, -Y)`, custom normals `(X, Z, -Y)` and the linear `Paint` RGB
attribute raised to the power 1/2.2. Each side of the cup returns into a
leather lining and a narrow inner strap. The two pieces together cost
5,420 triangles per arm up close and 784 at distance in the original study.

On the armoured player warrior the shoulder slot supplies the upper plate
and gloves supply the cup. `armor::Harness` seats the plate on the upper
arm and rotates the cup halfway through elbow flexion. The forearm retains
its wrist twist. Human **normal** slots 19 and 20 supply two pairs of
endpoints for cuff and sleeve clearance respectively. Zero radius disables
the corresponding fit. This leaves the joint rows used by the cape intact.

`petite-arm-fit.blend` and `petite-sleeve-fit.blend` in `assets/authored`
are the final bind meshes for the female body and the six fitted tops.
Start from the v33 sculpt for anatomy edits. Preserve these final weights
when rebuilding the runtime archives. The inner elbow follows the arm
instead of stretching towards the ribs as the sword rises. Both files keep
the original ten vertex groups in PSK1 order. Convert metres with
`(X, Z, -Y)`. The point attribute `Region` holds the body region or garment
material. The garment attribute `Surface` holds the original vertex RGB.
Keep all three body levels and both garment levels in their original
vertex order. Replace only the corresponding entries in `female-body.skin`
and `female-garments.kit`. The two JSON manifests identify the sources
and the input and output hashes. `FemaleCharacterTests` checks the posed
sleeves and elbows against the final arm axes through the attack.

## Cloak panels and sword footwork

The two hanging panels are generated by `BuildMesh` in `engine/Geometry.cpp`.
The yoke and quiver keep the Blender sources below. Keep the lower-edge
profile in sync with `MantleEmbroidery` in `engine/WorldSurfaceShader.inc`
when altering the cut. Binding vertices share the panel positions and
have their own normals.

`CloakMotion` steps five guides at 240 Hz. The first two rows stay pinned.
Air pressure and the turn impulse travel down the guides with damping at
each row. The weighted hem carries through a reversal. Both
diagonals limit shear. Two-link constraints resist sharp creases along the
edges and inner folds. `FitMantle` adjusts the guides near the solved legs
in the shoulder frame.

The slope of each strip redirects the local air pressure. When the
collar drops faster than the binding, `CloakSample::slack` stores the
excess length in metres. `FitMantle` gathers that length below the
shoulders. The fitted pins reset when tracking is lost. `CloakPoint`
rotates the fine pleats with the slope of the guide curve, taking their
depth from the rest profile in `BuildMesh`. Keep the neutral profile in
both functions aligned when changing the base cut.

Human palette slots 21–29 hold 35 contiguous `float4` displacements in
metres. Pack seven rows from collar to hem, each ordered left edge, left
fold, centre, right fold, right edge. Keep them untransposed and pad only
at the end. Both colour and shadow passes use `DrapeOffset` to interpolate
the same 4 × 4 neighbourhood and its tangents before applying `CloakPoint`.
`CloakSample::centre` restores the solved centre at every row, including
its vertical rise. It is the difference from the analytic bend and lift
already present in `CloakPoint`. Add it once to each of the five columns
before estimating leg clearance. This keeps the authored pose overlay
independent of the simulation.
Keep the length and flare in `CloakPattern` aligned with the procedural
mesh. After the torso turns, `CloakPoint` limits extension from the end of
the rolled shoulder section at 24% of the drop. Human slots 30 and 31
store each solved hip, knee, ankle and boot heel in shoulder space, with
the clearance radius in W (metres). After twist and extension limits,
`FitCloakLegs` pushes the panel behind these segments and corrects its
normal. These are local collision approximations. There is no cloth
self-collision.

After foot placement, `CloakYoke::heels` records both boot centres in
the same rotating frame used by `FitMantle`. The next update interpolates
their positions at the cloth substeps. A passing boot moves air under
the binding. A boot that reaches a rail can lift it and sweep it sideways,
including on the opposite side of the centre seam. `Sample::bootSweep`
remains a fallback for samples without these positions. This delayed
input keeps the solved legs independent of cloth forces. The shader
still handles immediate clearance.
When braking into a sword strike, the travelling step places the lead boot
once and turns the trailing boot outward before contact. The stance holds
through the follow-through if the catch is within reach.

The sword hand travels beside the hip with the point clear of the leading
knee. The fitted grip rolls with the forearm after the arm layers blend.
During ordinary short and overhead cuts, `cuttingEdge` transfers the roll
to the strike plane and follows the outgoing pose on interruption. Check
edge alignment using the velocity 80% along the blade at contact.
The shield has a shorter
arc than the free arm and rolls behind the wrist. The sword controller
shortens the withdrawal by keeping the point forward through the lift.
The hand and weapon rotate together. `SwordContactPhase` matches the
incoming and outgoing playback rates at the contact marker. Its time
offset is zero at the marker. Apply the weapon pose before solving foot
contacts. The foot
solver chooses the lead boot on braking and places it for the stroke.
Applying the take's foot translation again would slide the planted sole.
The running foot pivots over the toe before recovery. Account for this
lift once. During forward recovery, clear the lower corner of the rotated
sole as the knee passes. The pelvis settles onto each supporting leg as
the chest rolls the other way. With a free off hand, the sword gait
swings that arm behind the hip and closes the fingers towards
contact. Keep occupied grips under the equipment solver.

Run `AuthoredLocomotionTests --capture-stride` in a separate review
directory to record the stationary cut and the running overhead.
`authored-locomotion-check/stride.csv` samples the pose at 120 Hz.
The image number minus 120 gives the tick relative to attack start.
`stride` follows the cape, `power` shows the hand, `arc` frames the
whole weapon and `cut` covers the short attack.

## Shoulder mantles, baldrics and back quivers

The editable sources for this pass are `assets/authored/gothic-mantles.blend`
and `assets/authored/ranger-quivers.blend`. Both use metres and the existing
collection bind pose. Locations arrange the models for inspection. Export
local coordinates as (X, Z, -Y), including the same rotation for normals.
The distance collections start hidden. The original collection, face meshes
and animation takes are unchanged.

* In the mantle file, `VI_record` is the record number in
  `appearance06.masset` (resource 311). Keep `VI_material`, linear `Paint`,
  custom normals and the Chest and Pelvis groups. Each cut occupies four
  records in the order near tunic, distant tunic, near yoke, distant yoke.
  This source covers the warrior and ranger tunics plus all eight yokes.
  Preserve the other records when exporting. The cloak slot owns the
  shoulder covering, brooches and chains. The tunic owns the baldric.
* Both detail levels include the padded collar and rolled binding. The
  mage and priest have a gorget and a leather return under the shoulder
  trim. The rear load tab sits above the pinned seam. The ranger leaves
  this space open for the quiver. Keep these parts on the Chest joint and
  insert their geometry before the fur strips when editing a yoke.
* In fur-bearing yokes, the final vertices and triangles form individual
  strips. Store pairs from root to tip, four pairs per near strip and three
  per distant strip. The reduced set uses the first 1,160 guides in order.
  The renderer applies the root's skin weights to the whole lock, then
  drives tip motion from the wearer's cloth sample in both render passes.
* In the quiver file, the two body sizes replace the back assembly of
  ScoutBelt (part 25) in the respective kits. Retain the old belt and
  pouches below 1 m. The quiver, its straps and shafts above 1 m share
  chest joint 1. Keep the corresponding weights in resource 306 for the
  male kit and inside resource 308 for the female kit. The belt owns the
  quiver even with the cape hidden. Cape clearance is a fitted deformation
  around its footprint, without a general cloth collision solver.
* Run `AuthoredLocomotionTests --motion-only` for the guide, skin and shaft
  checks. Run `AuthoredLocomotionTests --capture-mantles` for PNGs in
  `authored-locomotion-check`. This compares outfitted and uncovered
  torsos, different viewing distances, bow draws and a running sword cut.

## Gothic fittings and motion sampling

Use `assets/authored/gothic-fittings.blend` for the warrior shield, pauldron,
bracer, thigh plate, knee and greave, plus the scout bracer and mage cuff.
The scout belt and its weights also use the quiver source described above.
The other 24 class parts retain their previous sources.
The near and distance collections share the same sockets. The distance
collections are hidden on open. Each object's location and scale stage the
parts for inspection. Export local mesh coordinates as (X, Z, -Y) and keep
`kit_index`, `lod`, the per-vertex `KIT1_material` and `Paint` attributes.
The paint attribute stores linear colour. Convert to the kit's gamma 2.2
vertex values on export. The runtime reads `oldstyle-classes.kit` from
resource 305. Its manifest records the source hashes and both mesh counts.

Both detail levels include three overlapping shoulder lames, sliding
tongues at the knee and rolled wrist bands on the three bracers. These
seven parts occupy 14 of the 66 KIT1 records. The warrior shield uses
part 4 at both detail levels. Its dark hide field follows the cambered
oak beneath the raised iron leaves. The quilted hand pad, ferrules and
two return straps are part of the rigid assembly. Keep the original bar
and all garment weights when exporting.

The shield bar runs along local Y at X = 35 mm, Z = -151 mm. In palm
space its axis is 11 mm behind the origin. The bar, fittings and wood
share one rigid transform. `armor::Leg` uses the solved hinge for the
poleyn and both adjacent plates. `armor::Bracer` follows elbow flexion
and part of the wrist twist. Normal slot 19 of the human palette carries
the two wrist/elbow pairs in actor space with radius and length in W.
Keep those rows untransposed. `FitCuff` uses the same coverage as the
rigid bracer after skinning the sleeve and forearm. A zero radius disables
this step when the gloves come off. The cloak pattern uses cloth coordinates
before the wind and movement deformation.

Run `AuthoredLocomotionTests --fittings-only` for the joint and clip checks.
`AuthoredLocomotionTests --capture-fittings` writes matched DirectX views of
both warrior body types, the scout and the mage to `authored-locomotion-check`
under the working directory. The combat contact times and movement distances
are still owned by the simulation.

## Motion Atlas VI in the client (2026-12-20)

The runtime uses parts fitted from `assets/authored/motion-atlas-v6/Heroes_Motion.blend` and
`Frontier_Motion.blend`. The original Blender libraries, Collection 01, the actor palettes
and the existing interchangeable equipment remain the sources for subsequent edits.

* `assets/characters/creator/creator.meshes` contains the fitted player face surfaces and
  hair cards. The four class studies share a facial base per sex so that changing class
  preserves the chosen face. The IDs, 41 morph channels and shaved preset (6) are stable.
  The twelve cuts have a continuous lower scalp fitted around the ears and nape at
  both detail levels. Classic brows use the same follicle rows as the other brows.
  The hair tint's alpha holds the unsilvered fraction. Both shadow passes and the
  colour pass use the same headgear fit in `BendHair`.
* `assets/authored/appearance06.masset` is embedded as resource 311. Eight hero outfits
  have independent upper layers and cape yokes. The underlying tunic, veteran equipment,
  arm pieces, dyes and cloth simulation continue to use the character rig. The warrior's
  fitted helmet shares the head attachment and uses a closed nape and trimmed rim.
  The open player fit uses the same steel mesh with a raised brim and warmer finish.
  Cloth hoods have a separate clearance profile. The resident faces and hair retain their original data.
* Eight enemy harnesses and four coats share their owner's joint palette, including
  during defeat. `game/FrontierLook.h` resolves the visible model from kind, rank and
  elite status for both the field and target portrait. Equipment and fur use the reduced fit on both distant levels.
  The guardian, archivist and equipped orcs keep the second body at range, since
  the legacy third body carries incompatible gear. The wolf's brush follows
  joints 19–21. Each fur lock takes the fitted weights at its root.

The archive starts with `VI01`, version 2, 29 parts and two detail levels. Each record
contains its sequential ID, vertex and index counts, then 32-byte packed vertices.
Records with up to 65,535 vertices retain the version 1 stream of uint16 indices.
Only the near records for parts 16–27 can exceed that limit. In those records,
when the vertex count exceeds 65,535, write consecutive pages of whole triangles.
Each page contains a uint32 base vertex, a uint32 nonzero index count divisible
by three, then that many uint16 offsets relative to the base. Counts across the
pages must sum to the record's index count. All words are little-endian.
`engine/AtlasArt.cpp` accepts both versions. It limits close enemy fittings to
180,000 vertices and 300,000 triangles each, and the version 2 file to 112 MiB.
Blender curves and Cycles shading are approximated with fitted strands, vertex colours
and native surface materials. The game never opens a Blender scene at runtime.

### Frontier fittings and pose corrections

Edit `assets/authored/nightwatch.blend` for the current 12 looks and seven
shared base meshes. `MDA1_record` selects a body in `collection01.masset`.
Linked objects share the same mesh across ranks. Export each body once from
its local geometry, using the stored float colour and material attributes.
The original `collection01.blend` is preserved. Scene properties record the
hashes of the three archives used for this edition.

Gather each overlay by `VI_record` and restore the original point and face
order using `VI_vertex` and `VI_triangle`. For each polygon, map its local
corners through `VI_vertex` before writing the indices. In particular, retain
the ordered strip layout of the animal coats and the vertex order required
by `frostfang.motion`. The nearest and reduced parts are separate collections.

Nightwatch IX uses the Blender mesh as the control surface. The game expands
large close fittings once during upload. Each shared armour edge gets a single
curved midpoint and a blend of the four strongest joint contributions. Keep
deliberately sharp seams split. On the new axe heads and pauldrons preserve
the bevels, blade edges and undercuts when adjusting the silhouettes.
The subdivision step bounds displacement against the projected areas of
all four child triangles. Inspect thin filigree at the close level before
adjusting the smoothing across an edge shared by two narrow facets.

The Township collection also holds the two fitted guild sleeves. Export
these in their local frame with the filenames in `obj_name` under
`assets/characters`. Divide coordinates in metres by `obj_unit` (0.8)
for the OBJ positions. Both use the same shoulder and elbow anchors. The
workwear follows the torso, the sleeve follows the upper arm and the cuff
follows the forearm. Use the same `CharacterHand` transform for the wrist
palette and the resident's palm. Check the thumb against the ledger and
the relaxed fingers against the apron in the resting pose.

The Road cowl and Pilgrim pin each have a close and field mesh. All
four share a torso pivot at 1.459 m. Keep the pressed area of the wool
under the clasp, centred at (0.113, 0.012, 0.236) metres. The front of the
pin points along (0.38, 0.329, 0.862) in the local pattern. Export them
without the gallery translation, using the same 0.8 m OBJ unit as the
sleeves. Keep the inner lining and the rolled lower edge together. Check
the tallest fold against the chin in the book and gathering poses. Keep
the occupant's original head, hair and expression data intact.
The workwear includes baked contact shading under the straps and fittings.
Check the hand at the sawyer's baldric and the hunter's shoulder strap from
both sides. The resting stance uses the upper body transform for the hand
targets and a two-segment solve from the pelvis to both planted ankles.

The Township collection includes the Gothic tippet and the porter's upper
arm guard. Export both detail levels from each object's local coordinates
using the stored `obj_name` and `obj_unit` values. The tippet has a folded
lining and two woven stripes. It shares the Road cowl's sternum transform.
The leather guard has three overlapping lames and uses the Guild sleeve's
elbow frame. Its gallery height only separates parts for inspection. Do
not apply that offset when exporting. Check the top layer with the elbow
forward and the cloth edge under the book, harness and pin.

When changing a kneecap, preserve the blend of thigh and shin influences
on the inner surface. Test at maximum knee flexion as well as at rest.
Check the wild boar's entire outer canine curve across the two detail
levels. Compare the cheek crossing, root and point independently. Retain
the eye centres in the shader's local corneal frame.

The last run of material 17 on an animal overlay consists of paired guide
edges. Use four rows for the close mesh and three for the field mesh. The
first pair sits just inside the hide. Preserve both its width and its skin
weights. The renderer apportions up to 136,000 fibres per close coat by
root width, with a shorter undercoat and longer guard hairs sampled along
each guide. Check the guides in Blender and the expanded coat in DirectX.
The upload step stores the ratio of fibre width to sampling width in the
low eight fractional bits of the packed fur code. The Blender data uses
the integer material ID. During upload, MapLocks also supplies a tapered
fill for wolf and boar guide meshes. `LayCoat` aligns the fibres to the
cheeks, flanks and brush and lifts the boar's shoulder bristles on the
guides shared by the colour and shadow passes. The renderer can switch to four-row
guides before selecting the three-row field mesh. Comb writes individual
coverage values on the expanded fibres. Compare the same strike with
automatic selection at 8, 10 and 14 metres at 1120 pixels high, then
force the field mesh to inspect its roots. Draw only the expanded
index range in the late colour pass with depth testing and no depth
writes. Opaque body parts and the sky must already be present. The shadow passes keep the guide
geometry. A visible instance at 155 projected
pixels per metre or higher promotes its batch to the expanded surface.
Forced close views also use the expanded mesh. Dressed animals use the
matching field hide with the field coat at both lower detail settings.
The bare distant hide stays available for standalone asset previews.

The editable wolf and boar bodies in `nightwatch.blend` use MDA1 records
15–20. VI records 48–55 hold their fitted parts, including the leader
and matriarch. Each pair of ranks shares the same body. Keep the original
vertex and triangle indices, joint bytes and weight bytes when refitting
the lips, nose, ear cups and coat roots. Preserve the dark inner ear and
lighter rim in the point colours.

Check the boar's shoulder in grazing light on both sides. The groove behind
the scapula runs diagonally down to the elbow. Carry its rounded transition
through all three body levels and both bristle levels. Leave the roots of the
tail brush inside the skin so the tuft follows the final joint through a turn.

The six generated coat textures are packed in the Blender file. Runtime
copies live in `assets/materials`. The two small surface arrays store wolf
and boar colour respectively in these layers. WIC resamples each source
to 1024 × 1024 on upload.

| Layer | Wolf | Boar | Use |
| --- | --- | --- | --- |
| 3 | 334 · `wolf-color.png` | 335 · `boar-color.png` | Short hair and local relief |
| 4 | 336 · `wolf-mask.png` | 337 · `boar-mask.png` | Frontal and profile markings |
| 5 | 338 · `wolf-flank.png` | 339 · `boar-flank.png` | Saddle, flanks and brisket |

`HeadMarkings` registers the frontal and right-facing charts to the eye
centres in bind space. Keep the eye, lip, nostril and tusk exclusions
aligned when replacing either chart. `FlankMarkings` sweeps the coat from
the rump on the left to the neck on the right. Both the guide geometry
and the expanded hairs use the same rest-space markings. `WinterCoat`
derives relief before lighting. The Blender vertex view displays the
underlying dye. Check the final forehead, ear rims, jaw and shoulder
transitions in DirectX, in profile and head-on, including the field LOD.

For these four animals, `Renderer::DrawAnimatedAsset` stores eyelid
closure in `instance.normal._34`. It uses the individual actor clock so
freezing the animation also freezes the lids. Check a full blink at
2.83 seconds for a wolf and 3.22 seconds for a boar, with no attack or
collapse. Check the silhouette in both the colour and shadow passes.
Full attack weight keeps the eyes open. Collapse closes them.

When changing paw or hoof length, check both ends of the contact shadow
in `articulation::Sole`. Wolf pads follow the toes. Boar contacts follow
the four articulated hoof joints after terrain alignment. Check a banked
foot, the airborne part of a stride and a planted foot at impact.

Check both wolves through the gathered phase of the gallop. The hind paw
passes outside the foreleg. The lateral correction rotates each unloaded
chain around its socket before terrain contacts are solved. In profile
the paws can still overlap, so check the lateral positions in the rig.
On release the forearm rotates around the elbow, carrying the toe without
changing its pitch. During a stationary bite or recoil the two stifles
drive a shared lift. The shoulders can slide to preserve planted feet at
full extension. Review both leads through the contact and recovery frames
of Snap, Maul and Stagger. The corresponding checks live in
`CreatureMotionTests`.

The current Nightwatch pass adds a return at the toe and a curved shin
plate fitted to each boot centre. Keep the two boot axes independent of the
hip centres. The engine refits the lower part to the ankle palette. The
back of the guardian's shield carries two enarmes, both following the
shield arm. Resident patterns include role-specific split fronts. The
campaign gear before part 32 still uses the original fit and colours.

For the near resident meshes, fit the skirt first, then the overlapping
panel with its piping and studs. Check the depth along each edge and at
the centre of the triangles between the folds. The steward's three keys
and the quarry worker's two tools pivot out from the belt to clear the
panel. Check the separate runtime buckle in `DrawPreparedCharacter` after
changing the cloth. The trainer wears a short coat over trousers.

#### Reviewing a character revision

1. The artist preserves the previous export and records the candidate at
   the same camera, pose, light and detail level. Include the creator hero
   beside the opponents and keep a view of each silhouette at game distance.
2. The technical reviewer checks mesh and skin data, fur attachment, foot
   contacts and the near-to-field transition. Sample both leads through the
   full action. A planted foot can lift between the contact and impact marks.
3. The art reviewer compares the silhouette, layering, material response
   and wear against the approved hero. Check that different ranks and
   occupations remain distinguishable in subdued light.
4. A separate viewer sees the moving subjects at game distance first, then
   the close-ups. Shuffle the left and right versions independently for each
   pair and keep the key out of the review folder. Record ties as well as
   preferences before sharing earlier verdicts. When a new silhouette wins
   at range but loses in close-up, keep the silhouette and rework the
   offending seam, highlight or overlap. Recheck both distances.
5. The final reviewer reproduces each reported defect by actor, camera,
   detail level and motion phase. Return unresolved frames to the artist.
   After a correction, inspect adjacent parts in the same frame and replay
   the full motion. Repeat the affected checks on packed client resources.

Keep visual observations separate from archive checks. A successful
decode alone cannot detect an occluded buckle or a misplaced joint.
Keep the previous build and the rejected candidate available as separate
comparisons. For the final replay, check the exact list of captures in each
series, including both detail levels of the strike. Compare the embedded
resources against the reviewed files and the rendered frames against the
candidate under identical lighting. Include the hero's boots in the
unchanged region of each class comparison.

Ground contact on townsfolk follows the heel and ball of each boot in
the posed sole frame. Inspect the shadow on a level stone floor first,
then check a banked sole on a slope. Only the nearest four pairs within
12 metres contribute to this shading. World-space terrain contacts take
precedence over the relaxed foot positions for each occupation.

In `CreatureRig.h`, the abdominal wall and sternum of the wolf share a
soft support region between spine joints 1–3. Match the rear pad, hock and
knee to the landmarks in `quadruped::Limb` before fitting the coat. The
throat transitions from the breastbone into the neck and scapula using
the same position-dependent weights on the coat and hide. Preserve this
transition at both levels of detail when changing the shoulder contour.
The wolf's alert posture is visible in a live Frostfang performance.
The Blender file stores the neutral mesh so the eyes and muzzle keep
their original bind coordinates. The dorsal strip above the shoulder
blades follows joints 2–5. Moving the ears must leave that strip in place.
`BeastMotion.h` raises the neck from the chest and counter-rotates the
skull at the poll. Check the side view in idle and the gathering phase of
Bound on both leads. The head settles during the lunge.

The Wolf and Leader combat poses use the same thirty Frostfang joints.
At upload, `WolfMouth.h` splits the hide along the lip seam, rolls the
chin and fits the gums and teeth at each body LOD. It moves the short
coat by its strip roots before combing. The head is joint 5 and the jaw
is joint 6, with a common hinge at (0, 0.846, 0.716) in bind space. This
cut exists in the client. Preserve the closed muzzle in the Blender
source. When changing its silhouette, check both lips at the peak of
Snap and Maul as well as in the closed pose.

Check the wolf gallop in both gathered and extended suspension. Sample
the front and back edges of every foot through the cycle. The rescued wolf
and ambient animals use the same role poses and terrain support via
`BeastLocomotion::Roam`. On a blocked bite or charge, `ShieldContact`
projects the moving jaw or inner tusk onto the player's shield.

Keep the lumbar crest on joints 1–3 through the gathering phase. Check
both edges of the crest in profile near phase 8/48. A shoulder or tail
weight here produces a step in the silhouette even on an intact mesh.
On the step back from a successful bite, compare the heel and toe against
the ground in world space throughout each planted interval.

The boar cuts up from the shoulder. The head follows the supported neck
socket at (0, 0.93, 0.48). The ordinary boar leads with the negative-X
cutter and the matriarch leads on the opposite side. Preserve the two
cutting edges used by `BeastLocomotion::Mouth` when editing the tusks.
Check the leg contact and rising stroke at the release marker using
`CreatureMotionTests`. A second pass on the way down is too late.
The crest is already laid back in the Blender guides. Keep the extra
lift in `LayCoat` within 36 mm to avoid a second ridge.

When reviewing recovery, run a standing attack and a running attack.
Test an immediate stop, a counter-hit during swing and a slow restart.
The incoming lead stays fixed through the landing. The matriarch takes
a short step with hind hoof 2 to release it after braking. Compare both
edges of the hoof with the terrain. The planted flag can remain set
while the solver carries the hoof to a new position in the air.

For wolves, `quadruped::Apply` transforms terrain targets into clip space
before the limb solve and restores the slope and lunge once at the end.
After blending towards the planted contact, `QuadrupedContacts` checks
the pad centre and both ends of `articulation::Sole` against the terrain.
The offsets follow the animated toe and the animal's heading. Keep those
landmarks aligned with the mesh when changing the claws or heel.
When checking a slope, compare joint flexion against the same flat pose
before enabling planted paw targets. The boar uses its original order.

The hind leg envelope blends back into the pelvis across the haunch and inner
thigh. The forepaw has separate pad, wrist and forearm weights. Check the
carpal bend on reach and the hock on recovery. `QuadrupedRig.h` uses the
individual touchdown markers of Bound. Each pad rolls in swing, then
returns to the ground velocity of the authored stride. The solver uses
bind lengths and shared pivots even during transitions. The lower jaw
closes across the contact key. The first lunge steps back using Retreat.
A follow-up pounce gets forward travel from the simulation and one
vertical arc from `BeastLocomotion`. The renderer draws that same pose.
For dressed wolves, the two unused tailoring
channels carry left and right thigh flexion relative to the pelvis.
`SkinBody` applies the same local volume correction to the thigh, fur
and shadow vertices before blending the joint transforms. Inspect the
inside contour of the stifle in profile during full recovery. A closed
mesh alone cannot rule out an apparent notch in a moving silhouette.
In the field mesh preserve the six cross sections through each rear
pastern and all 33 attachment edges around its patch. The index of each
vertex still addresses the original Frostfang weight bank. The fitted
hind leg takes over the patch in bind space. Check both legs at full
compression in Snap, near phase 19/31, and in the gathered gallop.
Preserve the wolf iris centre near (±0.123, 1.039,
0.716) in local metres when refitting the lids and brow markings.
Compare the skinned coat roots with the underlying triangle at both
distances across all seven beast actions. Keep the boar nostril depressions
and tusks in the muzzle section before the first fur strip. Changing strip
lengths or order breaks both the shader interpolation and the shadow pass.

The earlier `assets/authored/frontier-fittings.blend` documents the prior
version of records 32 through 55. Each collection
has a display-only guide from the original collection, the near parts, and a
hidden reduced set. Object locations space out the figures on the review floor.
Export local coordinates as (X, Z, -Y) and transform the custom normals the same
way. Exclude the guides. Group by `VI_record` and order parts by `first_vertex`.
`Dye` holds the RGB bytes in sRGB, `MaterialID` the surface, and `joint_NN` the
deformation weights. `VI_joint_bytes` and `VI_weight_bytes` preserve the original
four little-endian bytes for unedited vertices. Requantize edited groups to a
total of 255. Keep hero records 0–31 and the helmet records 56–57 unchanged.

* On raiders and axe carriers, joint 10 holds the haft, ferrules, grip and
  cutting edges. The second hand uses the same grip span as the pose solver.
  The hunter's sword is part of the original body and uses its own pivot.
* On bipeds, the renderer fits cuffs and soles to joints 11–12 and the rear
  cloak to 13–14. In a beast palette the indices have different meanings.
  The boar's six source channels supply the trunk, head and leg drivers.
  Upper legs, shanks and hooves occupy 6–9, 10–13 and 14–17 respectively.
  The pinnae use 18–19 and the two tail segments use 20–21.
* Paw details precede the continuous fur run. Keep paired strip rows together,
  four rows near and three reduced, with the root first. The upload path uses
  the root's fitted weights for the entire lock.
* `FrontierController` and `BeastPerformance` sample the existing takes.
  Secondary motion, contact and recovery live in the client. The Blender
  fitting scene contains no replacement animation bank. `CreatureMotionTests`
  checks the decoded fittings and the leg joints. `MovingCombatTests` measures
  both hands and the weapon edge during strikes and blocks.

For a visual check run `CharacterCreatorTests.exe --atlas` in a writable review directory.
It captures the 12 enemies at both detail levels and both body types with every cut,
including shaved, bareheaded, in steel and under a hood. The standard creator test
also compares helmet shots with the same appearance shaved. Authoring scripts remain
local to `.blender-local/integration-06`. Earlier creator export scripts alone do not
reproduce the fitted VI hair or face pass.

Run `CharacterCreatorTests.exe --groom` to compare the two sets of six hairstyles
and their shaved controls from both sides, behind and in three headgear fits. The
last four frames show the same cuts in the world with full and reduced attachments.
The local Blender study `.blender-local/integration-06/Creator_Hair_Fits.blend`
contains one collection per cut and detail level plus the reference heads and steel
wireframes. For a different style enable its collection and hide the previous one.
The headgear deformation and secondary motion run in the client.

## After the bell review

The repair work uses the original character rig with temporary hand grips. The handcart uses the existing rolling wheel shader, the loaded crates and lockbox use the authored exports, and the light posts and braces use the native renderer. The movie runs the same command path as the game with a scripted camera. No Blender source edit is necessary.

Build the optional SpellMotionReview target and run from its directory.

```powershell
.\SpellMotionReview.exe .\bell-stills --bell-stills
.\SpellMotionReview.exe .\bell-film --bell
```

The first take covers the carpenter, two fires, both beams, the coach and the full two-crate delivery. The second covers three lenses, the pass and the return coach. Both modes write marked PNGs and a frame log in `bell.csv`. The movie mode writes `bell.mp4` at 24 fps with 120 Hz simulation. Columns include the original gate score, post masks, beam attachment, lens progress, cart position, distance, cargo, XP and gold. Run AfterBellTests for the other delivery totals, interruptions and save validation. CameraControlsTests exercises the F8 controls. AudioTests writes a separate `after-bell.wav` audition.

## Dawnwatch under siege review

The cart, suspended beam, wheels, windlasses and split timber barricade use the native renderer. Wheel rotation follows actual distance along the road. Charge, recoil, bolt travel, damage, the chain restraint and the shock boundary follow combat state. The recovered barrels move from the scout to the east winch and disappear as spent. The game uses the same authored barrel and existing standard, lantern and terrain helpers. No Blender source or export changes are required.

Build the optional `SpellMotionReview` target. Run from the directory containing the executable.

```powershell
.\SpellMotionReview.exe .\defence-frames --defence-stills
.\SpellMotionReview.exe .\defence-film --defence
```

The first take plays the full three-wave route without a seal or powder. The second shows the forged order and the first powder shot. Both use campaign saves earned by the test driver. The capture camera follows the action independently of player input. The MP4 uses combat audio events. Compare the named PNGs with `defence.csv` for wall integrity, remaining kegs, bolt time, ram charge and enemy health.

## The broken seal review

The carter's press sits on an instance of the existing crate. Its three brass notches follow the same ring indices as the interactive dial. Footprints lead to the authored chest. The eastern yard uses the existing barrel and sack stack. Fuse length comes from the remaining burn time. The warning perimeter follows the terrain at the simulation damage radius. A triggered snare contracts and lifts, with a short burst of light. Captures reuse the native client, the campaign simulation and game audio events.

```powershell
cmake --build build-ninja-release --target SpellMotionReview
.\build-ninja-release\SpellMotionReview.exe .\build-movement\seal-review --seal
```

Use `--seal-stills` for selected frames and `seal.csv` without the movie. The first take restores the seal, the second gathers both leads and the last saves only the long fuse. The comparison uses scripted movement, panel timing and camera direction. The CSV contains zero-based frame numbers, ring completion, track count, fuse recovery, spent devices, rescued cargo and reward totals. Trial characters use the same input and save rules as campaign characters.

## Night crossing review

The fourth playtest profile uses the result of the woodland delivery. A wounded scout and bearer share a stride phase, with separate hand placement, ground heights, postures and a hooded lantern. The same two characters appear at the village on success. All assets remain in the existing collection. The two amber search sectors follow the sampled terrain and use the simulated lookout angles. Night lighting changes world illumination and sky radiance before tone mapping. The moon follows the shadow direction. Lanterns use the scene light budget and UI colours remain independent.

```powershell
cmake --build build-ninja-release --target SpellMotionReview
.\build-ninja-release\SpellMotionReview.exe .\build-movement\night-review --crossing
```

Use `--crossing-stills` to skip film encoding. The quiet and exposed runs use the same infirmary checkpoint, scripted game inputs and camera, and real guard AI. The frame table includes both detection timers, the alerted post mask, remaining breath and final payout.

## Relief convoy review

The moving handcart, chest, crate, sacks, bench and barrel use existing collection exports. The driver uses the human presentation rig with a distance-based walk and two arm solves. Shaft couplings adapt to changes in the slope. The cart measures front, rear and side ground heights. Wheel rotation uses distance travelled around the existing hub in the shared shadow and colour vertex path. Check all three mesh detail levels if the authored wheel, iron rim or axle changes.

The local `pve_raid.mp4` sequence at 00:08–00:40 informed the visible connection between opponents and the unit at risk. `pve_loc.mp4` at 00:36–00:48 informed the objective panel during travel. The [Blizzard faction overview](https://worldofwarcraft.blizzard.com/en-us/news/23823105/dragonflight-major-factions-overview) describes a travelling caravan. The ambush rules, terrain routes and signal consequences here belong to Mediterranean.

```powershell
cmake --build build-ninja-release --target SpellMotionReview
.\build-ninja-release\SpellMotionReview.exe .\build-movement\convoy-review --convoy
```

Use `--convoy-stills` for selected frames and the complete CSV without video. The 115-second film runs at 24 fps with five 120 Hz simulation steps per frame. The first 45 seconds show an interception in the woods. The ridge chapter lets three shots through to demonstrate damage, survival and repair. Both chapters start from a signal earned by the game. Movement, combat input and camera are scripted. Audio uses the game event cues mixed offline without music. The CSV distinguishes current integrity, permanent losses, interceptions and the delivery receipt. CameraControlsTests separately uses the actual F8 and mouse path.

## Northern orders review

The courier and captain use the existing raider and captain rigs. The carrier, lamp hook, road light, signal fire and animated standard are drawn by the game. The combat origin moves along the road while the identity used to bind the walk cycle remains fixed. No new Blender export is needed for this encounter.

The framed route draws on the user's local `pve_loc.mp4` recording at 00:36–00:54 and the short `pve_loc2.mp4` sequence. Review target legibility during movement and the transition from a right-hand objective to enemy health. The [Blizzard starter guide](https://worldofwarcraft.blizzard.com/en-us/news/24315280/) also provides a reference for toggling tracked objectives while retaining quest progress. The pursuit, signal choices and travel rules are specific to Mediterranean.

```powershell
cmake --build build-ninja-release --target SpellMotionReview
.\build-ninja-release\SpellMotionReview.exe .\build-movement\northern-orders --north
```

Use `--north-stills` for screenshots and CSV only. The full review uses a mage with the ledger earned by play. The silent gate leads into the first two takes. The bell has rung in the third. Chapters begin at 00:00, 00:24 and 00:58. The 98-second recording contains 2,352 rendered frames at 24 fps with five 120 Hz command steps per frame. The camera and inputs are scripted. The sound track uses event cues from the game. The CSV records each actor's health, distance, suspicion, exchange, countdown, committed attack and payment. Each take ends with an assertion on the outcome. The separate CameraControlsTests exercise real panel and tracker clicks.

## The silent bell review

The campaign contract at the southern gate adds an engine-built hollow bronze bell, a swinging yoke assembly, an alarm rope and a ledger desk. They reuse the gate masonry and existing materials. The authored character and environment models remain unchanged.

Run `SpellMotionReview <directory> --watch` for a 49-second DirectX 11 playthrough, `watch.csv` and 32 marked PNG frames. Use `--watch-stills` for the marked frames and table alone. [WatchFixture.h](../tests/WatchFixture.h) drives a level-one mage through the ordinary combat simulation at 120 Hz. Four steps produce each 30 Hz movie frame. Camera angles are scripted and the combat cues are mixed offline.

| Film time | Route | What to compare |
|---|---|---|
| 00:00 | Main road | Orders, arrival at 00:02, detection, signal, reserve, two target changes and the desk. |
| 00:27 | Western trail | Arrival at 00:28, cutting the rope in cover, drawing one guard at a time, the silent bonus. |

The local reference was the user's `pve_raid` recording, sampled over the first 88 seconds. The combat comparison focused on keeping the selected target and threat timing visible as the player changes position. The campaign scenario, prop geometry and sound were made for this project.

## Gate drill review

Enter the world and press **F6** on safe ground to try the passage between the ruined gatehouse and the watch hall. A first-level hero starts with 75% of maximum health, rounded up. The same fraction applies to later levels. F7 retries, F6 returns. The encounter retains your build and equipment and resets temporary combat state. The campaign stays in memory and supplies any save requested during the exercise.

Run `SpellMotionReview <directory> --gate` to capture a 53-second `gate.mp4` with combat cues, `gate.csv` and 62 marked PNGs. Use `--gate-stills` to omit movie encoding. Each video frame represents four simulation steps at 120 Hz. Time is measured from the beginning of the two-second countdown. The first clip includes a complete victory. The other five compare the opening exchange. All inputs are scripted in [GateFixture.h](../tests/GateFixture.h). The replay uses live enemy navigation, cover, player abilities and HUD. Audio is mixed offline from combat cues.

| Start | Hero | Watch for |
|---|---|---|
| 00:00 | Warrior | Interrupt the Reaver, guard against the lance, dash to the caster, turn back and finish the Reaver. Then pursue the Wraith. |
| 00:13 | Mage | Start Flare before the enemy cast. The projectile interrupts on contact. Finish the caster under a ward. |
| 00:21 | Scout | Interrupt from range, disengage, switch targets and fire at the approaching Reaver. |
| 00:29 | Priest | Turn Greater Heal into a ward, take both attacks and interrupt the next lance. |
| 00:37 | Priest | Step behind the left wall, finish the heal and target the guard. |
| 00:45 | Mage | Step clear on open ground. Compare the dodge and cover counters with the previous take. |

The retreat and re-entry at 00:12–00:20 in the supplied `allods_dange_fight.mp4` informed the target and warning checks. [Allods combat basics](https://allods.ru/about.php?show=base-knowledge) informed the emphasis on range and deliberate casts. [Blizzard’s UI notes](https://worldofwarcraft.blizzard.com/en-us/news/24244455) discuss highlighting dangerous casts and interrupt priorities. No recording frames, third-party game assets or changes to the authored meshes are needed.

Ground warnings use up to four nearby obstacle bounds per attack. Terrain height and the simulation sight test still decide actual contact. Compare the centre ray with the open edge of the cone near a jamb. A still image alone cannot distinguish a miss from a fully absorbed hit. Use the CSV counters alongside the cast timers.

## Old Pine pursuit review

Run `SpellMotionReview <directory> --pursuit` for `hunt.mp4`, `hunt.csv` and 84 marked frames. Use `--pursuit-stills` to skip video encoding. Each take starts a fresh level-one hero at the same location near wolf 413 and boar 414. Only the player commands, camera and initial state are scripted. Four commands at 120 Hz feed each native 30 fps frame. The review mixes event cues directly into the stereo track. Check spatial balance separately in the live client.

| Start in seconds | Hero | Lowest health | Restored | Absorbed | Health after return |
| --- | --- | --- | --- | --- | --- |
| 0 | Warrior | 72 | 28 | 30 | 83/100 |
| 21 | Mage | 57 | 23 | 35 | 63/80 |
| 42 | Scout | 49 | 41 | 0 | 73/90 |
| 63 | Priest | 56 | 39 | 16 | 95/95 |

- In the first six seconds compare both windups, target changes, the leap, the orange sweep and the sprint out of reach. The priest delays the leap, so compare the warnings as well as the contact frames.
- Follow the player uphill past the trees. Read the hunting and searching counts together. The first pursuer can see the player again before both turn back. At the tower compare completed wraps with actual health restored. The priest has already healed.
- Watch both enemy health values recover as the animals reach home. The party of two attacks again on the descent. CSV frame indices are global and start at zero. Each chapter contains 630 frames. The recorded restoration and absorption columns are cumulative per take.

The review uses the existing models and the normal game renderer. Its camera turns across the slope to keep the tower clear of the player.

## Moving priest review

Run `SpellMotionReview <directory> --prayer` for `prayer.mp4`, `prayer.csv` and the marked PNGs. Use `--prayer-stills` for just the CSV and marked images. The ten takes run for three seconds each at 30 fps. The client executes four game commands per frame at 120 Hz. The fixture starts a wounded level-one priest at 52/95 with the usual equipment and local hotbar. The player commands, starting position and camera are scripted. The native simulation resolves wildlife, collisions, absorption, healing and target selection. The capture uses the existing player mesh and hand sockets.

| Take | What to check |
| --- | --- |
| 0, 1 | At Old Pine Lodge, wolf 413 interrupts the first heal. On the second approach a 40-point ward takes 16 from the bite and 23 from boar 414. Radiance hits the boar. Votive spark hits the wolf. |
| 2, 3, 4 | Start 2.1 m further back. Resolve a full heal, move before completion, then cancel with X while stationary. Final health is 84, 36 and 13 respectively. |
| 5, 6 | At Slate Quarry, wolf 434 and boar 433 break the ward. On the second run, 1.5 m of extra space allows Greater heal to complete first. |
| 7 | A 24-point ward expires before contact. Check that no Benediction appears. |
| 8 | Repeat take 1 from the side. The vault follows the character. The collision light faces the attacker. |
| 9 | After completing the heal, queue processing commits Rebuke to boar 433. Selecting the wolf does not redirect that spell. |

The frame index starts at zero and runs across the whole film. Each named pose has a matching `<take>-<pose>.png`. Compare `selected` with `spell` for the two actor identities. The `ward` column includes temporary protection, and `prayer` isolates the timed portion. The `healed` and `absorbed` columns accumulate actual recovery and prevented damage during each take. The `source` column identifies the most recent attacker whose hit was absorbed.

## Moving scout review

Run `SpellMotionReview <directory> --arrows` for `arrows.mp4`, marked PNGs and `arrows.csv`. Use `--arrows-stills` for the marked frames and CSV alone. Each take lasts three seconds. The client runs four 120 Hz input steps per 30 fps frame. The fixture specifies the starting approach and commands. The game resolves the encounter, including movement, enemy decisions, collision, damage and the timing of sound events. The capture uses the existing character and bow.

- Takes 0 and 1 start at Old Pine Lodge with wolf 413 and boar 414. Compare the portrait with the draw target, then compare health at local frame 89.
- Takes 2 and 3 change only the retreat side in Slate Quarry. Take 8 repeats take 2 from the side at four metres. Check the hand at release, the leading leg, the landing and the next launch.
- Takes 4 and 5 pass the same pine. Compare local frame 12. Take 6 cancels a queued escape before the draw completes. Take 7 starts the step just after release and hits the chest before the arrow reaches wolf 415.
- Take 9 opens with Quick Shot and Twin Shot on the move. The scout plants to pin wolf 413, switches to boar 414 and changes the exit from right to left before releasing. The last two hits should land on the boar. ClassCombatTests also runs the same input without correcting the direction.

Both indices start at zero. Subtract 90 times `take` from `frame` for the local frame. Each nonempty `pose` corresponds to `<take>-<pose>.png`. Compare the selected actor in `selected` with the committed actor in `spell`. The `queued` column gives the pending ability or -1. The `side` column gives left (-1), straight or idle (0), or right (+1). The `root` and `pursuit` columns give the remaining seconds on the original target and the scout respectively.

## Moving mage review

Run `SpellMotionReview <directory> --ember` for a 525-frame movie with game audio, marked PNGs and `ember.csv`. Use `--ember-stills` for the CSV and marked images alone. Each take starts a fresh mage at a fixed approach, sets the ordinary camera orbit once and drives the game at 120 Hz. The movie samples every fourth step, giving 75 frames per take at 30 fps. Enemy movement, damage, collision and animation come from the game.

- Takes 0 and 1 start at Old Pine Lodge. Follow the spell from the casting hand to wolf 413 while the portrait changes to boar 414. Compare local frame 40 in both takes. Only take 1 queues a blink.
- Take 2 tracks a moving cast in Slate Quarry. Take 3 cancels after queuing the escape. Check that the hand relaxes and no arrival effect appears.
- Takes 4 and 5 use the same pine and sprint path. The second run delays the first step by 28 simulation ticks. Check the cast breaking in the first and the bolt landing behind the departing mage in the second.
- Take 6 blinks two movie frames after release. Check that the original spell stays in flight through the turn.

The CSV uses zero-based take numbers and global frame numbers. Subtract 75 times the take number for local time in frames. Compare `selected` with `spell` for the selected and committed actor IDs. The `flight`, `queued` and `health` columns give the state after the four input steps. A marked image names one event even when release and blink share a frame.

## Moving counters

Run `SpellMotionReview <directory> --counter` for a 400-frame movie at 30 fps with game sound, marked PNGs and `counter.csv`. Use `--counter-stills` to omit the movie. Each take advances the live client four steps per frame at 120 Hz. The review supplies the approach, input edges and view yaw. The normal player camera keeps its default pitch and distance. The simulation chooses the attack paths, contact order and result.

- Takes 0 and 1 use the same entry and sword timing at Old Pine Lodge. In take 1 compare `selected` with `weapon` at `switch`. Only the original wolf loses its wind-up. The guard begins at contact and `shield` identifies the other attacker during the turn.
- Take 2 in Slate Quarry queues the reply while the previous stroke is still recovering. At `answer`, queued ability 0 is a sword attack. A value of -1 means no pending command. At `counter`, check the primary victim, movement speed and consumption of the riposte.
- Take 3 at the chest loses health one recorded frame before the interrupt. It must never show a successful parry. Take 4 raises the shield directly during recovery and moves in the opposite direction for the reply.

For a frontal parry, inspect the initial cool rim glints and the warmer hilt-to-tip sweep at a quarter speed. Both use equipment sockets from the displayed pose. The persistent ready state can outlast the glints.

The CSV uses zero-based global frames. The hand, blade tip and shield boss checks in `MovingCombatTests` run at simulation frequency. Their travel limits apply to these transitions. Equipment clearance is sampled every third step. No authoring data is changed.

## Mixed wildlife review

Run `SpellMotionReview <directory> --pack-stills` for PNGs and `pack.csv`. Use `--pack` to add a 21-second, 30 fps movie. Five takes start 126 frames apart. Frame numbers in the CSV are zero-based across the entire movie. Each displayed frame advances four 120 Hz steps. The camera is for inspection. The approaches in `tests/PackFixture.h` use the campaign roster and normal commands. The two shield takes also buy and equip a shield.

- Takes 0 and 1 start at the same pine approach. Stay still, then sprint across both attacks. Take 2 covers the opposite approach with a shield. Take 3 reverses the order of impacts in the quarry.
- In take 4, `stop` marks the collision, `boar` marks the end of the committed attack and `recoil` shows the separate check in the boar's gait. The collision is a scenery event, so it has no damage outcome.
- `result` extends the hunt codes with 5 for partial absorption and 6 for a charge that struck scenery and failed to reach the hero. `threats` counts current predictions that would hit the stationary player. A later movement or change of control can invalidate them.

## Frontier wildlife motion (2026-12-20)

Run the local Blender executable from the repository root with `--background --factory-startup --disable-autoexec --python-exit-code 1 --python tools/export-beast-motion.py`. The exporter reads the armatures and actions in `assets/authored/motion-atlas-v5/Frontier_Motion.blend`, checks the catalogue in `frontier.json` and writes only `assets/authored/beasts.motion`. The original library, meshes, bind poses and weights remain editable and unchanged.

The BMA1 bank in resource 312 has four rows and seven actions per row. Prowl, Bound and Retreat use the authored stride and four touchdown times. Snap and Maul carry load, impact and return. Break and Stagger use the reaction marker instead of impact. Each little-endian record stores role, action, number of samples and joints, four zero-based markers, stride in metres and a quaternion plus displacement per skin transform per frame. The importer checks the closed loops, sample limits, marker ranges, unit rotations and exact end of the buffer.

Frostfang uses all thirty joints. The boar exporter fits each pastern
path to a rigid limb at the animated shoulder or hip in the six-channel
archive. At runtime, `BoarContacts` builds individual hoof paths in the
support plane using stride distance and contact timing. On a stagger or
break, alternate diagonal pairs step back under the shifting weight.
`BoarLegs` fits the articulated limbs to those targets after terrain
correction. The follow-up sweep rotates the shoulder and neck before
sampling contacts so the final draw preserves the planted hoof positions.

Front A and Hind A belong to the opposite side on the ordinary animals
compared with the elites. The runtime aligns each leg to its own contact
when blending from a walk to a bound. Arc length comes from successful
movement. A stop fades the last moving pose without advancing or
rephasing the feet. The ground solver releases lifted feet before the
jump and limits how far each planted leg can stretch.

The wolf commits its reach before the final 235 ms. The boar keeps running under the shoulder drive during its 400 ms rush. A presentation offset follows the support plane and fades on recovery. Navigation, warning, hit test and attack times stay on the simulation actor. A cancellation fades the current key. The release carries its own result and drives the mouth or tusk effect even if the player selects another actor.

Run `SpellMotionReview <directory> --hunt-stills` for entry, warning, load, impact, catch and settle, or `--hunt` for the same PNGs plus a 30 fps movie. The CSV uses zero-based frames across the eight takes. Outcome codes are 0 pending, 1 health hit, 2 absorption, 3 skill evasion and 4 miss. The review places one enemy at a time on the same hillside, advances live commands at 120 Hz and frames both actors with a separate camera on HUD-free snapshots. The automated tests also cover evasion from inside the attack area.

## Frontier patrols and boss motion (2026-12-20)

The read-only source for the movements is `assets/authored/motion-atlas-v5/Frontier_Motion.blend` with its neighbouring `frontier.json`. VI retains the V movements. The animation data and the fitted appearance archive are independent. To reproduce just the motion bank, run the local Blender executable from the repository root with `--background --factory-startup --disable-autoexec --python-exit-code 1 --python tools/export-frontier-motion.py`. The script opens only the named armatures and actions and writes `assets/authored/frontier.motion`. It never saves a Blender scene.

The little-endian FMA1 bank is embedded as resource 310. Its header records the role, action and channel counts. Each clip stores both indices, sample count, four zero-based timing markers and travel in metres. Each sample holds 27 floats for pelvis displacement, chest orientation, upper and lower arm directions, ankle offsets and shaft direction. Loop endpoints must match. The loader rejects missing data, invalid directions, markers outside the clip and trailing bytes.

| Actor | Performance | Weapon handling |
| --- | --- | --- |
| Raider | Raider | Spear with 38 cm between grips |
| Unranked captain | Captain | One-handed axe |
| Reaver | Reaver | Two-handed axe |
| Wraith | Hunter | Ranged gesture on the revenant |
| Captain ranks 1–3, 4–6, 7–10, 11+ | Breaker, Warden, Overlord, Regent | Warden and Overlord use a second grip |

Each actor advances its own gait and wind-up from actual travel and combat events. The renderer consumes the resulting pose by value. The actor's facing, warning, damage area and hit decision belong to simulation. A flinch can overlay a committed action. An interrupted preparation blends away without starting a new strike. The last guard point belongs to the specific attacker and is released after recoil. The shaft remains rigid through the transition. The death pose fades through the joint pivots.

Use `SpellMotionReview.exe <output-directory> --frontier` to record eight consecutive approaches at 30 fps with sound cues, event times and health in `contacts.csv`. Each take runs for 100 frames at four simulation ticks per frame. The camera and starting conditions are scripted. Warning, attack, hit and recovery come from the live game. Use `--frontier-stills` for just the six poses per opponent and the CSV, or `--clash-stills` for the separate guard and return. These fixtures never read or write the player's profile.

## Interrupted attacks (2026-12-18)

The creator's **Attack chain** plays the two builders and the basic heavy attack on the same hero motion controller as the field. The editor samples the class rates at 120 Hz. It records the local release point or a short series of root and blade-tip pairs. Seeking restores the sampled pose and reconstructs the visible effect tail. Orbiting rotates those points together. Only forward playback issues sound cues. The editor neither simulates a victim nor grants any combat benefit.

The scout cants the second shot, the mage raises the casting palm and the priest turns the sceptre inward. The warrior opens the shield side during the returning cut and braces on a ward. During short gaps the caster stays ready to gesture. Deliberate two-handed support is a separate state from a released sleeve. All changes are runtime retargeting. The Blender files and exported motion samples stay intact.

Use `CharacterCreatorTests --combo` for the deterministic pose and contact sweep. `SpellMotionReview <directory> --combo-stills` writes three marker images per class. `--combo` also records the editor in real time at 30 frames per second with game sound. These checks use model-space proxies for the shaft, opposite forearm and oriented shield bounds. Garment triangles still need visual review.

## Playing attacks on a slope (2026-12-18)

The field controller keeps the ID accepted by the attack until recovery. The target's height includes terrain and the actor's contact point. Transform it through the displayed yaw and body scale each step. The bow rotates about the cheek with its authored roll intact. A shot samples the weapon at the event time. The gait retains the pelvis and part of the mantle motion during a strike. The shoulder stays pinned while the lower folds trail a sidestep.

Run the following from the build directory with a fresh output directory for each take.

```powershell
.\SpellMotionReview.exe review/moving --hillside
.\SpellMotionReview.exe review/standing --hillside-standing
.\SpellMotionReview.exe review/stills --hillside-stills
```

The two 14.4-second movies use the same fixed enemy, camera path, attack commands and equipment. Only the moving take adds movement input. Each records 30 frames per second from a 120 Hz game, including game audio cues. Each directory gets marker PNGs and a `contacts.csv` with zero-based frame numbers. Stills mode skips movie encoding. The offline fixture equips the warrior's shield and keeps the opponent in place without touching player saves.

`MovingCombatTests` checks the held attack through selection changes, full-draw alignment and repeated samples of the same planted toe or heel. At 144 Hz it measures the nearest sampled shield or mage cuff vertex to the opposite weapon axis in model space. This is a proximity check. Inspect edge intersections and cloth between frames in the captures.

## Playable Motion Atlas V (2026-12-18)

The native resource `assets/authored/heroes.motion` is derived from `Heroes_Motion.blend`, `heroes.json` and `Clash.blend` in `assets/authored/motion-atlas-v5/`. The game uses this 541,664-byte resource through `Collection.rc` (RCDATA 309). A normal build needs neither Blender nor the demonstration scene. Player meshes, face and clothing sources and NPCs remain separate.

To reproduce the bank from the repository root with the author's Blender version, run

```powershell
blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python tools/export-hero-motion.py
```

The exporter reads the common armature, checks that both body entries reference matching takes and samples the 64 actions at 30 Hz. Bone positions change basis once, from Blender to the upright client frame. Arm channels describe the free wrist and equipped grip relative to their respective shoulders, elbow directions and ankle positions. The pelvis and chest rotations are absolute, the head is relative to the chest and the weapon uses a unit quaternion. The editable scene is never saved.

HMA5 stores four little-endian 32-bit words for magic, class count, action count and float count per sample. Each take has a class index, action index, sample count, loop flag and three zero-based marker indices, then 51 floats per key. The original 34 channels are followed by three chest-relative tail offsets (`Drape`, `Train`, `Selvedge`), the shield quaternion, the distance from the nock to the weapon grip and three expression controls. The four styles share 64 clips with 2,512 keys. The final key of a loop duplicates its first. The reader validates sizes, closed loops, timing, finite channels, nock travel, cloth bounds and unit rotations before use.

The local X, Y and Z offsets of `atlas.lids` carry blink, tension and signed eye direction in centimetres. The player keeps procedural pain and speech, and a live point of interest takes precedence over a glance. Explicit expression inspection can mute all three channels. Holding the shield does not hold the impact squint. The NPC face path still reads its own facial state.

The trailer contains a sample count, seven ordered zero-based cue indices and 116 pairs of 59 floats each. The first 51 values use the hero format. The other eight are the opponent's chest rotation, pelvis height and upper arm elevations and spreads relative to the first pose. The source actions are `Warrior | Pair • Intercept` and `Breaker | Pair • Descend`. The block, return and victim reaction are at Blender frames 40, 78 and 82. Never infer a hit from these markers. Gameplay retimes the poses to accepted guard and attack events, using actor IDs across changes of selection.

The original collection packs the orc axe and skeleton spear into the body geometry. `engine/Polearm.h` finds complete connected pieces using the bind-space materials and bounds during mesh upload. On these two rigs bone 10 owns the rigid weapon. Its grip follows forearm 9. The solved shield position in the published render frame drives a bounded shoulder and wrist correction during frontal contact. A contact beyond arm reach can leave a gap. For these two enemies the visible trail samples the same rigid weapon transform. A confirmed guard anchors sparks to the shield face for that frame, so moving after a block leaves them behind. The solver leaves root movement, hit tests, damage and source geometry intact. After a collection re-export check all three levels with `AuthoredAssetTests`, including the weapon island counts.

Run `SpellMotionReview <directory> --clash` for two gameplay exchanges followed by the four isolated idle performances at 30 Hz. The camera and inputs are scripted. The capture uses no profile save. `--clash-stills` emits just the key frames. The portrait shots suppress the extra procedural blink to make the authored lids easy to inspect.

`HeroPerformance` matches the negative-X plant marker to the native gait clock. The world controller continues to place both feet on slopes. Stationary strikes and reactions on level ground can move the lead foot. The jump uses the ballistic apex and removes vertical displacement already applied by the simulation. Release and melee contact follow the existing combat clocks. An interrupted attack carries its sampled pose into the next take. The bowstring follows the fingers before release and can return independently afterward.

Run `CharacterCreatorTests --heroes` for the numerical sweep. Run `SpellMotionReview <directory> --heroes` for a 19.2-second outdoor review or `--heroes-stills` for the sampled poses. The shots play editor motions with class cues in a scripted camera. They consume no combat input or profile saves. Use `--wardrobe` to compare the same retained pose on the stage and outside.

## Dawnwatch at the warehouse (2026-12-18)

The village uses four sets of the artist's material maps from the local `assets/authored/environment-atlas-v3` package. The adzed wood, sandstone, flaking plaster and fired tile use the original colour, normal and roughness maps. The warehouse keeps the existing collection cottage and lantern meshes. The deck, hoist and awnings are native geometry. The editable Blender scenes, their animation tracks and the original maps stay intact.

Run `./tools/CookDawnwatch.ps1` from PowerShell in the repository root when updating these maps. The optional `-Source` argument points to a directory with `textures.json` and `textures/`. The cooker verifies the SHA-256 digests of the twelve inputs and packs two runtime files, `assets/materials/dawnwatch-color.png` and `assets/materials/dawnwatch-normal.png`. Both files belong with the code. Ordinary builds need only the cooked pair. Keep the original authoring package separate.

Each 512-pixel quadrant has a 480-pixel repeating interior and a wrapped 16-pixel border. The colour alpha channel carries roughness. The second texture contains renormalized normals. The pair occupies layer 2 in the small surface arrays and adds about 10.67 MiB including mip levels. The shader measures derivatives before wrapping, limits the last sampled level to 4 and fades back to the underlying surface at distance. The four materials apply to the existing village buildings and deck. The Blender weather and season controls remain in the authoring scene.

### Review

Build `SpellMotionReview` and run `./build-ninja-release/SpellMotionReview.exe build-quay/review --landing` from the root. Use `--landing-stills` for four selected frames per shot. Both modes upload the gameplay terrain mask and draw the native map with scripted cameras. The first shot holds at the warehouse, the next two follow a controlled walk at two speeds, and the final one drives an isolated simulation with movement and jump commands. The review fails if the hero misses the landing on wood. The sound track contains contact cues only. No player saves are written.

## Foot placement and boot roll (2026-12-18)

The foot planner records anchors in body units. Convert world displacement and ground height to those units once, using the same body scale that draws the character. The editor uses a level floor and the world uses the terrain height field. For a planted foot, fit the longitudinal and lateral angles, check 33 points across the rolled and bent sole and turn the ankle around the loaded heel or toe. On release, reduce the ground tilt and carry clearance over dips. Speed along the route stays in the simulation.

The fitted boots retain the original ankle weights. The shaft follows the shin and the lower part turns with the ankle. The first 52 mm ahead of the ankle stay straight. The next 104 mm curve into a toe pad that stays flat through push-off. Keep the dimensions in `engine/Sole.h` and `BendBoot` in `engine/WardrobeShader.inc` in sync. The CPU places the contact and the vertex shader bends the original mesh before skinning in the color and shadow passes. Bare feet tilt without boot flex. No Blender export, texture download or save migration is required.

Player footfalls in the live client come from a swing completing on the support clock. Each step uses the terrain material under the heel or ball of the foot and leaves the source at that world position. A jump, landing or dash retains its own sound. The simulation-only audio adapter still uses distance because it has no animation state.

Run `SpellMotionReview.exe <output-directory> --footwork` for a twelve-second review at 1280 × 720 and 30 fps. The controlled paths use the world renderer and player motion code. Each take lasts three seconds. The warrior climbs and the scout descends at half speed. The mage crosses the slope and the priest jumps at normal speed. The jump uses a scripted preparation and the game's ballistic constants. The camera follows the jump for this recording only. The dry audio track places the game's step, jump and landing samples on the first frame showing each contact. Music, surroundings and the live spatial mix are excluded. Use `--footwork-stills` to skip video encoding and keep just frames 7, 24, 39 and 65 per take.

## Garment fit in motion (2026-12-18)

The player's warrior, scout, mage and priest outfits use the solved pose in the editor and the world. The priest uses the long mage cut with separate colors, cuffs, shoulders, stole and embroidery. A tunic controls the lining, chest and skirt. Belt, shoulder and cloak visibility follow their own equipment slots. Removing the cloak leaves the cloth motion intact. The new trim is generated on the existing garments in bind space. No source export or save conversion is needed.

The human skin palette reserves two unused joint entries starting at row 76. Each carries the leg's final hip, knee and ankle positions plus contact radii in actor space. The last row of the first entry carries flutter amplitude, phase as sine and cosine, and twist. These entries bypass matrix transposition. Never write them into an imported creature palette. The color and shadow vertex paths apply the same outward support after skinning. The correction is bounded and anchored at the waist. It models leg contact only. It does not solve collisions between folds, weapons and other clothing.

Run `SpellMotionReview.exe <output-directory> --wardrobe` from a native build. The tool advances the real editor controls, captures the preview pose once and renders it again at the world spawn without another tick. The numbered `-stage.png` and `-road.png` pairs cover the mage run and jump, priest run and jump, warrior expression and strike, then scout dodge and bow draw. The outdoor view uses a closer camera and world lighting. It reuses the editor pose, so use gameplay for terrain and movement checks. The tool never confirms the draft.

## Motion and pigment inspection (2026-12-18)

On the identity page, the top rail starts a run, a lateral dodge, a jump, an equipped attack or a facial performance. Select At rest to end a take. Hold the take or drag the timeline to inspect an instant. Click the timeline and use Left or Right for a single 1/120 s step. Drag on the stage to rotate, use the wheel to zoom, or switch to Torso. Headgear, outfit, camera, lighting and the selected pose are temporary. The action preview does not spend a resource, produce a hit or grant items.

The camera changes in the supplied `character_creating.mp4` around 00:56–01:32 informed the inspection distances. With the camera pulled back the entire jump fits inside the stage. At face distance the camera follows the moving head. During a take the face close-up hides the weapon and shield after solving the equipped pose. Zoom out to see the complete grip. The stage feeds a virtual path into the gameplay foot solver on a level floor. Time drives the weapon, face, gait, cloak and hair together. A backwards seek rebuilds those channels from the start of a 2.4 s take. The editor uses the class weapon controller for the attack. Skill demonstrations remain available separately.

Use Colors → Portrait pigments to select a source look for skin, hair, each iris, brows and, on the male body, facial hair. Zero chooses the ordinary swatch or matches the hair. Selecting a standard swatch clears the source for that channel only. Switching to another face in Blend leaves the chosen pigments in place. The second iris shows through in proportion to heterochromia.

The version 29 `IDENTITY` record adds six source indices before the equipment visibility mask. They are ordered by skin, hair, primary iris, other iris, brows and beard. Valid values are 0 through 5. Saves through version 28 default to six zeroes so existing heroes retain their colors. These indices survive restyling, saving, loading and returning to the roster.

For a reproducible visual review, build `SpellMotionReview` and run `SpellMotionReview.exe <output-directory> --portraits`. It drives the real controls at 60 Hz, captures six native takes at 30 fps and writes a silent 1280 × 720 `portrait-motion.mp4`. Choose a dedicated output directory. The encoder reuses `portrait-frame.png` and never confirms a character.

## Portraits II in the player renderer (2026-12-18)

The editable sources for the ten portraits are in `assets/authored/character-creator-v2/`. New drafts open on Bulwark. Switching to the female body while a named look is intact selects its paired portrait. After manual edits, switching bodies keeps the individual values. Choosing another named portrait replaces the facial settings in one undoable step. It preserves the body, class, name, tunic dye and item visibility. The neutral option restores the original base head.

The first and second face controls blend the five heritage keys and the neutral base. At 0% only the first contributes, at 100% only the second contributes. Equal parents accumulate to unit weight. This changes the underlying shape without interpolating scars, hairstyles or palette choices. The other 36 channels add facial planes, 31 signed feature adjustments, two age keys around the neutral age of 45 and two scar depths. The corneas and blinking share the six-millimetre eye-spacing adjustment.

The Eyes page opens a second panel for the iris pattern, two swatches, heterochromia and pupil size. The skin panel includes a separate brow scar pattern. Choosing “Same as cheek” restores the original linked mode. The Hair page offers the four legacy styles, two new cuts per body and a shaved option. Male beards and moustaches are independent. Helmets cover the scalp while the facial hair follows the head. NPCs retain their own renderer path.

### Reference points

The [Allods character guide](https://allods.ru/quickstart.php) separates choosing a class from shaping a character. The [World of Warcraft customization examples](https://worldofwarcraft.blizzard.com/en-us/news/23537372) show named character concepts built from individual features. The Mediterranean editor exposes both a complete named look and the controls needed to change it. The heads, hair, look sheets and expression map come from the supplied Mediterranean sources.

### Native data and export

The first 26 mesh records come from the original collection. The new records add eight hairstyle meshes, twelve eyebrow meshes, six beards and four moustaches, counting both detail levels. The exporter projects all 41 raw shape-key deltas onto three head levels per body. Each sampled facial hair guide uses its authored triangle and barycentric weights. Its ribbon vertices share one root delta. This follows the changing skin surface, with a small expression lift. It does not simulate each hair as a dynamic strand.

The version 2 archive has a five-word header (magic, version, mesh count, head vertex count and row count). It contains 108,466 head rows and 9,180 anchor rows. Each 12-byte row header stores an absolute element offset and two channel masks. The remaining stream contains a half-precision position/normal pair per occupied bit. The decoder checks bounds, integral row identities, contiguous mask offsets and finite packed components. Vertex shaders use the same sparse data for colour and shadows. The morph stream occupies 18,502,344 bytes in the 86,658,148-byte LFS archive. Renderer resource 343 embeds the original 2048 × 2048 expression map. The other 37 maps still share the two existing atlases. The expression map uses the original bind coordinates, so changing stature or turning the head does not slide the relief.

For a portrait-only refresh, run Blender in background mode from the project root with `--factory-startup --disable-autoexec --python-exit-code 1 --python tools/export_portraits.py`. For a full rebuild use `tools/export_character_creator.py` with the same flags. It passes the legacy meshes directly to the portrait exporter. Both paths generate `game/PortraitLooks.inc`. Running `python tools/export_looks.py` alone refreshes the named looks from the two JSON sheets. These tools read the Blender sources without saving them. Keep the LFS archive and its export report together. A game build requires neither Blender nor Python.

The export script mixes independent brow and beard colors in linear light with the weights from the supplied look sheets, then encodes all six colors as sRGB tints. Silver still mixes into the overall hair tint. Individual grey strands and mantle settings remain authoring features. Groom shading, the cap and projected shapes can differ from the source renders. Hair beneath a cowl has less travel at the nape than at the exposed temples. Hair and facial hair use the same deformations in color and depth. The player mouth, cheek and lower jaw respond to expression with a shared displacement field for the moustache and beard.

Save version 28 extends the existing `IDENTITY` record before its two-bit equipment visibility mask. Versions 26 and 27 keep their original scar, age, feature, eye and hairstyle selections. Newly introduced parameters default to a neutral face, linked scar patterns and a medium pupil. The version 27 mask remains intact. Earlier saves use the existing migrations. Out-of-range or incomplete records fail before replacing the hero.

## Original creator sources (2026-12-04)

`assets/authored/character-creator-v1/` is the editable source package: two Blender files, four hairstyles per sex, sixteen relative keys per head, and 37 original maps. These source files are read only during export. The native renderer uses `assets/characters/creator/creator.meshes`, `color.png` and `normal.png`; normal game builds do not require Blender or load `.blend` files. Source and output hashes are recorded in `export.json` and `textures.json` alongside the runtime files.

`tools/pack_creator_textures.py` packs the supplied color/mask, roughness and normal maps into two 2048x1024 atlases with padded boundaries (about 21.3 MiB with mipmaps). Original height maps remain the authoring displacement reference; the supplied normal maps represent that detail at runtime. Young inverse wrinkle height is converted into a separate normal layer. Face and scar projections use the author's native coordinates and front-facing mask; female stature and portrait zoom do not shift them. Normals retain the authored +Y convention with a UV-derived basis. Startup uses the existing bounded texture worker and cancellation contract. The binary runtime archive is covered by Git LFS; commit/push remain manual.

Run `tools/pack_creator_textures.py` with Python, Pillow and NumPy only when rebuilding these two atlases. `CharacterCreatorTests` exercises the editor and writes its native captures under the build directory's `creator-review/`.

## Fitted footwear and weapon handling (2026-11-30, v30)

Current weapon animation source: `player-motion-v30.blend`. The new
`player-boots-v30.blend` fits each shoe independently to its actual calf and
binds it to the body's shared calf/ankle joints. Sword guard/cuts and bow
stance/draw/anchor are revised; the rendered nock follows the drawing fingers.
PCL6 timing headers and 41 unaffected tracks are retained. Anatomy, faces,
wardrobe sources and the thirteen-model collection are unchanged.
See [the v30 record](player-equipment-v30.md) for sources and verification.

## Both player models: anatomy, attachment continuity and motion (2026-11-30, v29)

Current male sources are `player-anatomy-v29.blend`, `player-portrait-v29.blend`
and `player-motion-v29.blend`; the female anatomy/portrait is
`player-female-anatomy-v2.blend`. The male posterior and pectoral projection is
reduced and the existing class clothing refitted. Both bodies now use native
wrist and ankle skin joints, replacing the separate primitive wrist bridge.
The player head's lower shoulder patch is trimmed within the continuous neck
overlap. Skin variation, directional hair, relaxed standing and running arm
recovery are revised. Anatomical bare feet replace the former boot-shaped
primitive; their source is `player-feet-v29.blend`.

The PSK1 archives retain ten source influences; the native loader expands them
to 19 joints. PCL6 retains its timing markers and all 59 tracks, with 22 actions
rebaked in Blender. NPC facial assets and both copies of the thirteen-model
collection remain protected. See [the v29 record](player-refinement-v29.md).

## Separate petite female player (2026-11-28, v1)

`CharacterOutfit.model = visual::BodyModel::Female` selects the new independent
female body, portrait, hair and fitted class wardrobe. Since 2026-11-30 the
creation appearance page exposes Male / Female; save version 25 retains this
choice, and older saves default to male. The model reuses the native rig and current
clips with a 0.88 presentation scale and narrower shoulders. See
[the female model record](player-female-v1.md) for editable sources, resource
formats, selection API and validation.

## Male player anatomy and relaxed motion (2026-11-28, v28)

The current player sources are `player-anatomy-v28.blend`,
`player-portrait-v28.blend`, and `player-motion-v28.blend`. The body and three
class wardrobes have a narrower pelvis and refitted torso; the player face has
adult facial planes, folds and skin variation. Relaxed standing and directional
foot tracks replace the crouched idle and colliding lateral steps. NPC faces
and all thirteen collection assets remain preserved. See [the v28 record](player-anatomy-v28.md).
The assembled resting inspection is `assets/authored/player-hero-v28.blend`;
animation editing stays in the separate motion source.

## Connected neck and head attachment (2026-11-28, v27)

The player body retains the original continuous anatomical neck instead of the
low cut and narrow socket. A separate native neck joint connects its deformation
to the lowered frozen head assembly; collars remain attached to the chest and
have a lower front edge. Facial meshes, expressions, hair, authored clips and all
thirteen user collection assets are preserved. See [the v27 record](player-neck-v27.md).

## Anatomical shoulder refit (2026-11-27, v26)

The player's shoulder joints now span 45 cm instead of the legacy 61 cm.
The anatomical body, clavicle weights and sloped doublet have been refitted;
all three focused classes retain their own equipment with smaller shoulder
pieces. Hand paths and the shared bow grip follow the corrected proportions.
Faces, authored motion bytes and all thirteen collection models are preserved.
The assembled review source is `assets/authored/player-hero-v26.blend`; see
[the v26 record](player-anatomy-v26.md) for sources and validation.

## Continuous player tailoring (2026-11-27, v25)

The warrior's revised clothing has a continuous anatomical doublet, integral
collar and cuffs, construction seams, denser folds and fitted leather details.
Collar/cuff weights and the covered neckline prevent the tearing and protruding
edges found during native review. Both armor tiers and LODs are integrated;
the face, anatomical source and v24 motion clips are retained. The assembled
inspection copy is `assets/authored/player-hero-v25.blend`. See
[the v25 record](player-tailoring-v25.md) for sources, bounds and verification.

## Ranged grips and constructed weapons (2026-11-14, v24)

The current motion source is `assets/authored/player-motion-v24.blend`.
Twenty-six Staff/Bow Actions retain full grip orientation through travel,
flight and attacks. The native hands fit the real handles and string, and
engaging a second hand no longer switches the primary elbow plane. Two bows
and two staffs have revised construction and detail; other equipment, all
thirteen collection models, faces and body motion are preserved. See
[the v24 record](ranged-equipment-v24.md) for sources, limits and validation.

## Complete sword frames and connected cloak (2026-11-14, v23)

The preceding motion source is `assets/authored/player-motion-v23.blend`.
PCL6 retains the Blender gripping hand's full orientation, and the native sword
solver preserves its authored elbow plane. Fifteen sword Actions refine carry,
directional travel, flight and cuts. Hip roots and standing feet are narrower.
A constrained cloth strip drives the cloak, and two existing blades retain
sharper planes and more surface detail. Faces and all thirteen collection models
remain frozen. See [the v23 record](player-motion-v23.md) for scope and checks.

## Connected sword cuts, closer gait and turning cloak (2026-11-13, v22)

The preceding motion source is `assets/authored/player-motion-v22.blend`, with
53 Blender Actions and 59 native tracks. First cuts have separate entries from
low carry. Sword attacks now animate a connected arm/hand chain, and the cloak
responds to shoulder rotation and facing changes. Forward foot lanes and thigh
plate fit are narrower. Two sword blades and the warrior shield are refined;
faces, collection models and all other equipment records are preserved.
See [the v22 record](player-motion-v22.md) for sources, limits and verification.

## Fitted grasp, walking support and cloth response (2026-11-11, v21)

The preceding motion source is `assets/authored/player-motion-v21.blend`.
The sword hand now fits the actual oval hilt, with coordinated palm and arm IK
offsets. Thirty-seven existing actions refine elbow/knee tracking and walking
arms. Forward walking uses heel acceptance and toe push-off; the cloak responds
to acceleration with separate middle/hem inertia and a local back envelope.
Six existing weapon collections have revised grips, guards, fullers and vanes.
Faces, the thirteen collection models, twenty complete motion records, the other
27 equipment records and garment weights are preserved. See
[the v21 record](player-grip-cloak-v21.md) for references, limits and review.

## Sword grip, economical recovery and cloak inertia (2026-11-11, v20)

The preceding motion source is `assets/authored/player-motion-v20.blend`.
Thirty-seven existing actions revise sword grip/cutting and leg recovery.
Native presentation retains the incoming carry during attack preparation,
transports the grip and elbow frames continuously, and animates the cloak's
middle and hem separately. Six existing sword/bow/staff collections have
denser geometry and refined surface treatment; the other 27 equipment records
and garment weights are unchanged. Faces and all thirteen user-created models
remain frozen. See [the v20 record](player-grip-cloak-v20.md) for references,
preservation, limitations and the native before/after comparison.

## Loaded weapon arms and recovery (2026-11-11, v19)

The preceding motion source is `assets/authored/player-motion-v19.blend`.
Twenty-one sword/staff/bow arm actions have revised running articulation,
jump load response and attack follow-through. Equipped flight blends more
gradually; attacks retain their contact clock and have longer presentation
recovery. All native non-arm channels and headers, all Blender non-arm curves,
36 complete records and twenty-one frozen sources are preserved. See
[the v19 weapon-arm record](player-weighted-arms-v19.md) for the changes,
measurement limits and twelve-scenario local video comparison.
All twelve selected motion/art suites pass in Release and Debug, including
the corrected saved-profile capture fixture. All six game outputs embed the
current resources and pass fixture-save smoke launches; face/scalp data and
shading remain frozen.

## Running support and compact jump recovery (2026-11-11, v18)

The preceding motion source is `assets/authored/player-motion-v18.blend`.
Sixteen runs use continuous foot recovery, horizontal weight transfer and
periodic pelvis planning against source/native reach limits. Native support
timing follows directional clip metadata. Four jumps and the heavy landing
use compact leg poses and a longer arm handoff. All 36 other complete PCL5
records and twenty frozen sources are preserved, including faces and v17.
See [the v18 motion record](player-support-arcs-v18.md) for measurements,
remaining limitations and the local video comparison.
All twelve selected motion/art suites pass in Release and Debug. All six
game outputs embed the current resources and pass fixture-save smoke launches.

## Continuous support and airborne arms (2026-11-10, v17)

The preceding motion source is `assets/authored/player-motion-v17.blend`.
Sixteen running actions use a planned pelvis-support curve instead of the
old abrupt reach-clamp release. Four jumps and the heavy landing share
coherent arm recovery. Native playback preserves the outgoing arm pose
through short falls, landing and repeated takeoff; it no longer retracts
the hands through idle just before ground contact. All 36 other complete
PCL5 records and nineteen frozen source assets are preserved. See
[the v17 motion record](player-inertial-motion-v17.md) for the causes,
measurements, reference limits and local video comparison.
All twelve selected motion/art suites pass in Release and Debug. All six
game outputs embed the current resources and pass fixture-save smoke launches.

## Source/native running stride and landing (2026-11-10, v16)

The preceding motion source is `assets/authored/player-motion-v16.blend`.
Sixteen running actions now match the native 4.2-metre, 0.7-second cycle at
6 m/s. Four jumps and the heavy landing also have revised arm/leg recovery
and contact loading. All 36 other complete PCL5 records and the frozen
face/model sources are preserved. See [the v16 motion record](player-native-stride-v16.md)
for the cause of the forced crouch, changes, local comparisons and checks.
All twelve selected motion/art suites pass in Release and Debug. All six
game outputs embed the current resources and pass fixture-save smoke launches.

## Native spine and shoulder articulation (2026-11-10, v15)

The preceding motion source is `assets/authored/player-motion-v15.blend`.
The native body rig now retains the source's lower/upper spine and clavicle
motion instead of collapsing it into one chest transform. PCL5 adds those
channels while retaining PCL3/PCL4 decoding. Twenty running/jump actions have
revised support-phased arm swing, shoulder motion and trunk balance; lateral
running uses a shorter arm arc. The original forty channels of the other
37 records and all frozen face/model sources are preserved. See
[the v15 motion record](player-articulated-motion-v15.md) for implementation,
reference limits, local comparisons and validation evidence.
All twelve selected motion/art suites pass in Release and Debug; all six game
outputs embed the current archive and pass fixture-save smoke launches.

## Running support and deterministic flight (2026-11-10, v14)

The preceding motion source is `assets/authored/player-motion-v14.blend`.
Twenty running/jump actions have revised support loading, pelvis rise,
compact leg recovery and elbow motion. Native playback fixes an early-release
step wrap, discontinuous landing prediction during stops, residual procedural
wrist swing and idle-clock-dependent jump descent. Thirty-seven other records
and all frozen face/model sources are preserved. See
[the v14 motion record](player-support-motion-v14.md) for scope and review.
Twelve motion/art suites pass in Release and Debug; all six game outputs
embed the current clips and pass fixture-save smoke launches.

## Articulated running, flight and body volume (2026-11-10, v13)

The preceding motion source is `assets/authored/player-motion-v13.blend`.
Twenty-one running/jump/landing actions have revised elbow articulation,
heel recovery and flight poses. Human body and garment deformation now
preserves joint volume with dual-quaternion blending and an affine residual.
Thirty-six other native records, frozen model/face sources and the original
collection are preserved. See [the v13 motion record](player-volume-motion-v13.md)
for implementation, comparison and validation.
Twelve motion/art suites pass in Release and Debug; all six game outputs
embed the current clips and pass fixture-save smoke launches.

## Continuous bilateral gait and support (2026-11-10, v12)

The preceding motion source is `assets/authored/player-motion-v12.blend`.
Thirty-two gait actions have revised arm swing and contact loading. Native
playback uses one continuous clock for both feet and the torso, retains reach
weights through takeoff and resumes from a contact after landing. Recovering
feet no longer pull down the pelvis or cross the supporting leg. Twenty-five
other native records and all frozen face/model sources are preserved. See
[the v12 motion record](player-contact-motion-v12.md) for scope and review.

## Authored ankle and knee transport (2026-11-10, v11)

The preceding motion source is `assets/authored/player-motion-v11.blend`.
Thirty-seven gait/jump/landing actions have revised recovery and loading poses.
PCL4 preserves ankle rotations and knee bend directions through native IK;
the previous height clamp and generic recovery rotation no longer flatten the
folded running leg. Twenty retained tracks preserve their original channels.
Faces, model geometry and the original collection are unchanged. See
[the v11 motion record](player-leg-motion-v11.md) for scope and review evidence.

## Source recovery and articulated arms (2026-11-06, v10)

The preceding editable motion source is `assets/authored/player-motion-v10.blend`.
Thirty-two gait actions now use shoulder/elbow articulation and revised ankle
recovery. Native playback retains the source's horizontal recovery timing,
advances jumps from actual flight velocity and preserves the departing leading
leg. Twenty-five other native records remain byte-identical to v9. Faces,
geometry and the original collection are preserved. See
[the v10 record](player-recovery-motion-v10.md) for scope and local comparison.
The six selected motion/art suites pass in Release and Debug. All six game
outputs pass fixture-save smoke launches and contain the current exported clips.

## Player gait and flight review (2026-11-06)

The preceding editable motion source is `assets/authored/player-motion-v9.blend`.
Thirty-eight of the existing 51 actions have revised gait and flight poses.
Native integration corrects mirrored free wrists, excessive recovery reach,
upper-body/contact phase drift and the takeoff phase reset. Source toe/heel
pivots are corrected; faces, model geometry and the original collection remain
unchanged. The PCL3 archive retains all 57 identities and nineteen untouched
records. See [the motion review](player-motion-review-20261106.md) for the user's
reference footage, changes, measurements and local before/after review.
Six selected animation/art suites pass in both Release and Debug; all six game
outputs pass fixture-save smoke launches and embed the current exported clips.

## One player warrior study (2026-11-05)

The warrior now has revised fitted clothing, formed armor, articulated shoulder
lames, mail, a leather harness and repaired wool. `player-hero-study.blend`
opens the assembled character; `oldstyle-classes.blend` remains the editable
garment source. Faces, body anatomy, motion and the original collection are
preserved. See [the player study record](player-hero-revision.md) for sources,
resource budgets, preservation and native review evidence.
Release and Debug checks pass; all six game outputs embed the current exports
and pass fixture-save smoke launches. Authoring/review scripts remain local
and ignored by Git.

## Grounded locomotion and full-body weapon motion (2026-11-05)

The preceding editable motion source is `assets/authored/player-motion-v8.blend`.
It revises 44 of the 51 retained actions, with the same 57 native track identities.
PCL3 now transports pelvis orientation/translation and elbow planes as well as
the original wrist, foot, chest and weapon channels. The native retarget keeps
toe contacts during heel rise, matches recovery to actor travel, and retains
anatomical arm lengths through sword, staff and bow actions. Models, faces and
the original thirteen-model collection are unchanged. See
[grounded motion revision](grounded-motion-revision.md) for scope and validation.

## Fitted limb armor and equipped jumps (2026-11-05)

The class library now has 33 parts: six new fitted limb/cuff assemblies append
to the accepted 27 parts. Three equipped jump actions append to the 48 accepted
Blender actions, retained in `player-motion-v7.blend` as the preceding motion source.
Shield and palm orientation now follow the solved forearm. Native records,
existing source mesh objects, earlier actions, garment weights and all frozen
face/body/collection assets pass preservation checks. See
[class art](oldstyle-player-art.md#fitted-limb-equipment-and-armed-flight-2026-11-05)
for scope and `.blender-local/limbs-flight-20261105` for local evidence/review.
All six game/launcher outputs contain the new assets and corrected attachment
behavior. Final draw/release/carry/flight checks pass in Release and Debug;
fixture-save game launches and embedded-resource hashes match all six outputs.

## Upper garments and carried weapons (2026-11-05)

Six chest variants now include anatomical sleeves and connected armholes, with
chest/pelvis/arm weights in GWT2. Three shoulder fittings and six weapon meshes
are refined. The v6 source revises 27 carrying actions while preserving every
native foot, hip and torso sample and all attack/release tracks. Faces and the
original thirteen-model collection remain frozen. See
[equipment articulation](equipment-articulation-revision.md) for exact scope,
budgets, preservation and validation.
All six game/launcher outputs are synchronized. Final validation passes thirteen
Release suites, eight Debug suites, Debug garment checks and every actual game
smoke launch; embedded resource hashes match the published assets.

## Class tailoring and authored strike revision (2026-11-02)

The three focused classes now use revised chest clothing, continuous weighted
hems and fitted pouches. The retained `oldstyle-classes.blend` includes the
pre-edit parts and an editable garment bind rig; the native KIT1 export gains
the separate bounded `class-garments.weights` resource. Four weapon actions are
revised in `player-motion-v5.blend` and exported into the existing PCL2 contract.
Fifty other animation records and fifteen other equipment parts remain
byte-identical. Frozen faces, both original collection copies, body anatomy,
wolf motion and environment exports are unchanged by this pass.

See [the tailoring and motion record](class-tailoring-motion-revision.md) for
reference evidence, source preservation, geometry/animation counts and review.
This is a character art integration; it does not complete reference parity or
the remaining creature/environment art work.
All six game/launcher outputs listed below contain this revision. Embedded
resource hashes match the current exports, and every actual game EXE passes a
fixture-save smoke launch. Thirteen Release and ten Debug art/motion/integration
suites pass; the revision record includes the resolved Debug test timeout.

## Frozen faces, locomotion and surface detail (2026-11-01)

Faces are frozen by user instruction in `AGENTS.md`. The current revision fixes
the shin/bind-length mismatch, short rapid foot cycles and airborne sword carry.
It refines eleven existing environment/creature exports and introduces separate
bark and body-coat materials. Four surface sets now use approved Poly Haven CC0
photographic maps at native 2K (stone, wood, plaster, bark); roof and coat retain
the original local 1K fields. See `assets/materials/SOURCES.md` for provenance.
The original thirteen-model Blender collection and local authoring copy remain
unchanged. The editable derived study is `assets/authored/surface-detail.blend`.

See [movement and surface revision](movement-surface-revision.md) for scope,
preservation checks, budgets and the researched animation/material references.
`surface-detail.json` and `collection01.json` describe the current runtime archive;
the face-revision hashes below describe the preceding face-only adoption.
This revision is synchronized into all six game/launcher outputs listed below;
each actual executable passes a fixture-save smoke launch. The normal Ninja
Release/Debug configurations also pass the targeted motion, asset and face suites.

## Game binary synchronization (2026-11-01)

The face revision below is now embedded in all six advertised game outputs:
Ninja Release/Debug, Visual Studio `build-local/Release` / `Debug`, and
`build-frontier-expansion/native` / `debug`. Each matching launcher is rebuilt.
This closes the gap where an older executable could still display intermediate
or original faces despite the source integration being complete. Existing player
profiles retain their class, appearance choices and equipment.

The six identities, thirty LOD exports and both collection source copies were
checked against their recorded hashes before rebuilding; no Blender source was
regenerated. Build logs, runtime checks and native captures for this synchronization
are local under `.blender-local/faces-integration-20261101`. For normal play, open
`build-ninja-release/MediterraneanLauncher.exe`.

Synchronization validation: four integration suites pass in each Visual Studio
configuration (authored assets, six face identities, character selection and
launcher); launcher checks pass in both normal Ninja configurations; face checks
pass in both frontier outputs. All six actual `RPGNative.exe` files also pass
smoke launches with fixture saves (farm district or mage). This is twelve targeted
suite passes plus six actual game launches. User profiles were not modified.

## Human face revision (2026-11-01)

The player head's previous neck fitting included the mandible and stretched it
downward, removing the chin/neck separation. The corrected export confines the
fit to the lower cervical socket. Six distinct anatomical heads now derive from
the already approved Blender Studio CC0 realistic male/female foundations. Their
editable source is `assets/authored/human-faces.blend`; provenance, regional edits
and thirty bounded LOD exports are in `assets/characters/human-faces.json`.

Named residents use stable face/complexion/hair combinations, including the target
portraits. The quartermaster, keeper and training opponent also differ from the
player. Existing player customization, equipment and saved appearance fields keep
their meaning. Skin coloration follows each face's actual lips and cheeks instead
of applying one shared beard/mouth mask to everybody. The native head/scalp shadow
receiver offset removes close-up self-shadow striping; caster geometry is unchanged.

Moonweaver and Ironjaw also receive corrected necks, distinct faces and fitted
scalps within the original collection. Only their six head-containing LOD records
change. The other **96 records remain byte-identical**. Fifteen obsolete overlays
(old pupils, eyelids, nostrils, lips and the mage's neck primitive) are hidden in
the editable source and excluded from export. The new head assemblies and their
ornaments sit 65 mm lower, with the lower neck fitted into the collar and the
orc's old upper neck trimmed inside the new socket. Both collection source copies
were compared before editing and now match SHA-256
`f9742477b9e3dd2cbfc966edc751e45e33d8a24ce162c26e1f09f507e2caeb0c`.
`assets/authored/collection-face-revision.json` records the before/after hashes;
`world-art-revision.json` points to the adopted revision. The older hashes below
describe the preceding art pass. Original anatomy, equipment sources and motion
archives remain preserved. Local authoring/export helpers and backups are under
`.blender-local/faces-20261101` and are not tracked.

Validation: `HumanFaceTests`, `CharacterArtTests`, `GeometryTests`,
`AttachmentLodTests`, `ShadowTests`, `AuthoredAssetTests`, `ClassEquipmentTests`,
`CharacterSelectionTests`, `PlayerBodyTests` and `PopulationTests` pass in both
Ninja Release and Debug. The face suite captures forty native views and checks
that blinking stays inside the ocular region, distinct identities contain
different geometry, and every chin projects in front of the neck socket. Actual
game smoke launches pass in the farm district (Release) and with the mage fixture
(Debug), using only test saves. Captures and logs are in the ignored directory
above; forty close-ups are also in `build-ninja-release/human-face-check`.
Use the refreshed `build-ninja-release/MediterraneanLauncher.exe` to review.

## Runtime integration verification (2026-11-01)

All 34 collection models have live world roles through the existing population,
building, foliage and actor render paths. The normal Ninja Release/Debug outputs
and their launchers are synchronized with the populated world; Visual Studio
Debug is also verified. The previously stale Ninja Debug output now includes
the same population and version-22 save support.

`AuthoredAssetTests`, `PopulationTests`, `CharacterSelectionTests` and
`LauncherTests` pass in both Ninja configurations. Native views cover all six
districts and their accessible NPC/creature routes. The actual Release game
passes smoke checks in the farm district and with the archer/mage fixtures;
Visual Studio Debug passes in the timber district. Only build-directory fixture
saves were used. Logs, world captures and the six-location contact sheet are
under `.blender-local/integration-20261101`.

Launch `build-ninja-release/MediterraneanLauncher.exe`. Nearby places to inspect
the props are Farmer Darya at (-27,-30), southwest of the starting outpost, and
Sawyer Boris at (29,-30), southeast. The accepted Blender sources and exports
retain the hashes recorded in `world-art-revision.json`.

## Gameplay population integration (2026-10-31)

The six new frontier districts place 186 instances of fifteen authored prop
types, twelve buildings and 105 additional trees. Wells, carts, benches, fences,
supplies, braziers and cache chests now have gameplay locations and shared solid
footprints where appropriate. Together with the existing stall, dummy, foliage
and building substitutions, all twenty-one additions have runtime world roles.

Frostfang and Thornback now represent 36 persistent combat creatures, with
species attacks, targeting, loot, commission objectives and distant respawn.
The old two-animal ambient preview remains only in its isolated review/test
path. Wolf bite/head and boar head-loading/death poses layer over the current
native rigs; no Blender source, exported clip or skin-weight regeneration was
performed for this integration. See [populated frontier](populated-frontier.md)
for exact counts, controls, persistence and remaining animation/art work.

## Current world art expansion (2026-10-31)

The native collection now contains **34 models / 102 LOD records**: the thirteen
user-created foundations and twenty-one new editable models. The first thirteen
asset IDs and world roles are preserved. The MDA1 archive is 73,900,472 bytes,
bounded to 80 MiB. Each model has three strictly decreasing detail levels.

New source: `assets/authored/world-details.blend`, with collection/root names and
export budgets in `world-details.sources.json`. The additions are a barrel,
crate, ironbound chest, handcart, masonry well, bench, lantern, brazier, anvil,
firewood stack, grain sacks, signpost, fence, practice dummy, fern, shrub, hollow
stump, memorial stone, provision stall, storehouse and training hall. The two
building variants derive from the accepted cottage and inn. Timber pieces use
profiled sections; the cart has spoke wheels and iron tires, the well has stone
courses, overlapping pitched shingles, rafters, a crank and bucket, and the
anvil has a shaped waist, heel and round horn. Native review exposed incorrectly
oriented boards; the final source corrects the crate ends, lids, cart bed, bench
seat, curved chest lid and well roof before export.

The live world uses the new storehouse, training hall, provision stall, lantern,
practice dummy, waypost, fern/shrub, supply barrels/sacks and expedition brazier
in existing presentation locations. Other additions are embedded, editable and
available in the asset reviewer; the later population integration above places
the remaining prop types on the map.
Building and stall silhouettes are constrained to the existing camera bounds.
No new interactions or collision rules are introduced by these substitutions.

The original models also received a geometry/material pass: connected anatomical
faces and fitted scalps for Moonweaver/Ironjaw, recessed skeleton eye sockets,
less bulbous armor and joints, cloth tension variation, creature contour edits,
bark grooves and recessed side windows on the cottage/inn. The wolf retains
the same vertex counts, skin weights and four animation clips; its source and
runtime surfaces receive the same contour field. Normals are transformed with
the surface and checked against triangle winding after float32 export.

| Original near model | Triangles |
| --- | ---: |
| Dawnwarden / Oathless | 29,968 / 29,967 |
| Moonweaver / Ironjaw | 51,372 each |
| Ash sentry | 28,000 |
| Frostfang / Thornback | 38,708 / 35,865 |
| Oak / Pine / Dead tree | 77,184 / 19,040 / 23,978 |
| Cottage / Inn / Tower | 38,392 / 38,184 / 38,000 |

`world-art-revision.json` records the adopted hashes. Both original collection
source copies now match SHA-256
`d1bcfb6f00405bfa4e8989387a042057005e7e6f5157594e8f318bd258961564`.
Sources were compared before editing and the preceding assets were preserved
under `.blender-local/world-art-20261031/before`. Authoring, export and review
helpers stay in that ignored directory. The new prop source remains separate
from the original thirteen-model collection. Compare both source copies and
the recorded hashes before further editing; do not run the older thirteen-asset
exporters over the expanded archive. Existing detail/refinement JSON files
describe earlier passes; `world-art-revision.json` is the current provenance.

Player equipment also has fitted coat waists and softer folds in the three class
kits. The body source, 54-track player motion archive and equipment identities
are preserved. See [oldstyle-player-art.md](oldstyle-player-art.md).

Validation of this expansion: eleven relevant Release suites and five Debug
suites pass across authored assets, class geometry/equipment, player body,
hands, attachment LOD, motion, character selection and launcher startup. Two
startup suites timed out while builds ran concurrently; isolated repeats passed
in 11.09 and 8.57 seconds. After the final prop corrections, the authored-asset
suite was rerun in both configurations and the reviewer captured all 34 models.
Release smoke checks pass with Warrior, Scout and Mage fixtures; Visual Studio
Debug smoke passes with Mage. Ninja Release, Ninja Debug and Visual Studio Debug
runtime binaries are rebuilt. No player saves were used for these checks.

The final stationary-spawn 1280x720 benchmark on RTX 4060 records CPU p50/p95
1.926/2.777 ms over 240 measured frames, 4,402,340 submitted triangles including
shadow passes, and 150,400,656 immutable mesh bytes. Working set was 532.5 MiB.
Only twelve GPU observations were available, so this is not a GPU-tail or
interactive-FPS guarantee. Logs, verification results, native world captures
and model contact sheets are under `.blender-local/world-art-20261031`.

The following dated sections retain earlier export history; their counts and
hashes are historical. These are editable game assets using the native material
approximation, not photogrammetry or final photorealistic art acceptance. No new
external assets were downloaded.

## Earlier detail and carrying revision (2026-10-31)

All thirteen accepted models retain their world roles. Near LODs preserve more
of their existing sculpted geometry. The cottage, inn and tower also have
profiled timber/slate/masonry edges and small individual wear; the boar's
continuous source surface has a lowered rooting muzzle, shorter ears, reshaped
withers and compact feet. A bounded subset of its existing groom is retained
as whole tapered strands (560 / 112 / 24 per LOD). Its lowered jaw receives
smooth head weights instead of being assigned to a foreleg by height.

| Near model | Triangles |
| --- | ---: |
| Dawnwarden / Moonweaver | 23,967 each |
| Ironjaw / Oathless / Ash sentry | 24,967 / 23,967 / 15,999 |
| Frostfang / Thornback | 38,708 / 35,865 |
| Oak / Pine / Dead tree | 77,184 / 19,040 / 21,982 |
| Cottage / Inn / Tower | 38,392 / 38,183 / 38,000 |

`collection01.masset` is 34,894,696 bytes, within a bounded 40 MiB archive.
Near records allow 40,000 triangles / 120,000 split vertices; the oak alone
allows 80,000 triangles to preserve whole leaf outlines. Middle/far limits
remain 20,000 triangles / 65,536 vertices. The latest export preserves all
26 distant records byte-for-byte. It keeps 4,200 complete two-sided oak leaves
with raised midribs and smooth normals, using a separate trunk budget instead
of collapsing foliage and trunk together. Three buildings preserve more of
the existing profiled edges. The wolf retains 1,600 weighted guard-hair clumps;
their shading follows the underlying coat. Its original body vertices,
distant weights and four action clips are unchanged. `collection01.detail.json`
records this additional export pass. The anatomical source remains the separate,
unchanged `frostfang.blend`.

Tracked and local collection sources were compared before editing, backed up
under `.blender-local/refinement-20261031/before`, then synchronized to SHA-256
`63b5fb93674707a51efa0547c8ba70eacf4eb8ec5e4679b7929546e72e84f66d`.
`assets/authored/collection01.refinement.json` records provenance. All new
authoring/export scripts remain local and ignored. Do not run the older
collection exporters over these adopted exports; preserve the anatomical wolf
override and compare source hashes before any regeneration.

The player now uses 26,028 body / 15,997 head triangles near the camera and the
54-track v4 weapon/action archive. See [oldstyle-player-art.md](oldstyle-player-art.md)
and [authored-player-locomotion.md](authored-player-locomotion.md). Class rules,
world collision, progression and saves are unchanged by this presentation work.

Native review is available through `build-ninja-release/MediterraneanAssetReview.exe`.
This is a detail/anatomy refinement of the accepted sources, not photogrammetry
or a claim that all models have reached final realistic art quality. Reference
inspection included the supplied Allods images and this
[wild-boar profile photograph](https://commons.wikimedia.org/wiki/File:Wildschwein_Sus_scrofa.jpg).
No new external assets were downloaded.

## Accepted environment refinement (2026-10-26)

The reviewed v2 candidate is synchronized to the tracked source and local authoring copy: SHA-256 `5338426256f932d6be3db4fb83132adc9cae08cf9038bf7cf1b0713ebbb5f30c`. Original sources/exports remain in `.blender-local/environment-backup-20261026`; both original source hashes were checked before replacement.

Existing pine attachments now carry irregular needle shoots instead of opaque conical boughs. Whole shoot groups thin before distant export: 4570/1648/728 triangles. Cottage, inn and tower use object-linked weathered timber/limewash/slate/stone materials. Archive record hashes confirm all seven actors, oak and dead tree are unchanged. The archive is 12,655,740 bytes.

The reproducible exporter is `scripts/export-authored-collection.py`, with `assets/authored/collection01.sources.json`. Run Blender in background on the tracked source with `--python scripts/export-authored-collection.py`. Building/running does not require Blender. The refinement script writes a separate candidate and refuses an already-refined collection; do not rerun it on the accepted source.

## Source ownership and future use

The user designated this collection as the foundation for future model work on 2026-10-26. Develop all thirteen models rather than making duplicate primitive substitutes. The tracked source and `.blender-local/collection-01/Mediterranean_Collection_01.blend` were byte-identical at inspection (SHA-256 `6ccab74fa14ea87f9760ec0ab4e92d8ea5e939fd844d71c0fbede1cbd83d0d93`). The adjacent `.blend1` is a prior backup. Recheck for newer user edits before exporting or running generation scripts. The local contact sheet is an earlier Blender preview, not proof of current engine appearance.

| Blender model | Native role |
| --- | --- |
| Dawnwarden | Guardian / Warden Elian |
| Moonweaver | Mage / Archivist Serevan |
| Ironjaw | Orc / captains and reavers |
| Oathless | Revenant / wraiths |
| Ash sentry | Skeleton / raiders |
| Frostfang | Wolf / decorative wildlife |
| Thornback | Boar / decorative wildlife |
| Elder oak | Broadleaf trees |
| Highland pine | Conifer trees |
| Blighted elder | Dead trees |
| Hearth cottage | Homesteads |
| Moon inn | Watch hall |
| Border watch | Northern ruin tower |

The existing player is not yet replaced by this collection. Future playable-character work should adapt these characters with authored skin weights, action clips and equipment attachment support while retaining customization and gameplay systems.

The first collection contains thirteen original static models. `assets/authored/collection01.blend` preserves the editable source; `collection01.masset` embeds three detail levels per model in each native client executable. Blender and Python are not required to build or run the game; the authoring scripts remain in the locally ignored `.blender-local/collection-01` directory.

All thirteen assets now appear in the game. Cottage/inn replace homestead/watch-hall visuals; oak, pine and dead trees replace trees; the northern ruin uses the tower within its existing bounds. Warden Elian uses the guardian and Archivist Serevan uses the mage. Raiders use the skeleton, captains/reavers the orc, and wraiths the revenant. The wolf at (-18,17) and boar at (18,-18) are decorative wildlife. These are visual substitutions: existing enemy rules, names, collision, navigation, quests and saves are unchanged. The player retains the equipment-aware character renderer.

The seven actor models use a basic runtime presentation rig with smooth spatial weights at every LOD. Residents/wildlife breathe; enemies also swing their limbs from existing gait, travel and attack channels. Color and shadow passes use the same palette. These procedural motions are prototype animation, not artist-authored Blender actions or production skin weights. Animated actors must be queued each frame, outside the static-scene cache.

Frostfang and Thornback now have transient ambient behaviour (`game/Wildlife.h`): rest, roam, watch nearby players, flee close approaches and return toward their habitat. Their differing speeds/stride lengths drive the existing leg rig from actual travel. A fixed 120 Hz update and bounded steering probes use the shared map clearance; rendering does not advance behaviour. The controller has no combat, loot or saved progression and resets on world initialization, successful load and recovery/restart. It follows the live world's update policy, including the menu. Authored quadruped clips, foot planting and richer species behaviour remain future work.

## Review

Build with `scripts/build-native.ps1 -Backend Ninja -Configuration Release`. Run `build-ninja-release/MediterraneanAssetReview.exe` for the collection in the actual DirectX 11 renderer. Left/right selects a model, A/D rotates it, Space toggles the turntable, L cycles detail levels, and Escape closes the window. This viewer never opens or writes player saves.

`MediterraneanAssetReview --capture <directory>` writes thirty-four native-engine PNGs without a visible window. Interactive review animates actors. `AuthoredAssetTests` validates the archive, corrupt input rejection, bind-pose identity, finite normalized influences, visible deformation, animated color/shadow rendering at all three LODs, and camera-dependent LOD on cached scenery. Current captures and contact sheets are under `.blender-local/world-art-20261031`; they show the actual DirectX renderer.

## Export contract

- Coordinates are metres, Y up and +Z forward. Gallery roots, platforms, text, lights and cameras are excluded.
- Geometry is triangulated, with outward unit normals, vertex colors and a native material ID per triangle. Curve/modifier output is evaluated offline. Bounded whole groom subsets are retained for wolf and boar.
- Blender procedural shaders are approximated using the engine's existing material layers; this is not a texture bake or identical Blender shading.
- Buildings omit loose barrels and entry steps; overhangs are compressed beyond their unchanged wall footprints to fit existing camera bounds.
- Near meshes are bounded to 180,000 split vertices and 40,000 triangles (60,000 for the first five humanoids, 80,000 for the oak); middle/far meshes retain the 65,536-vertex / 20,000-triangle limits. The full archive is bounded to 80 MiB. `collection01.json` records actual counts, bounds and source/archive SHA-256 values.
- Native loading validates headers, lengths, counts, coordinates, normals, materials, index ranges, triangle winding, bounds and decreasing LOD sizes before GPU upload. No paths or external textures are opened.
- GPU geometry is uploaded once. Replayed static scenery resolves its detail level against the current camera before shared color/shadow culling.

The `MDA1` archive is little endian: magic, version, asset count, LOD count (four 32-bit values), followed by asset-major/LOD-minor records. A record contains two 32-bit vertex/index counts, six float32 bounds values, ten float32 values per vertex (position, normal, RGB, integer material ID), and uint32 triangle indices. Material IDs follow `visual::Material`; vertex alpha is a material ID only for authored draw instances.

Production retopology, artist-authored skeletons/weights, facial animation, Blender action export and interchangeable equipment for these models remain future art work. The live integration uses the native procedural presentation rig and preserves the existing player customization system.

## Combat presentation channels

Defeated skeleton/orc/revenant enemies retain their authored mesh: a 1.05-second presentation collapse blends out the captured outgoing pose, then rests on the ground until looted. The renderer applies the fall to every palette joint and normal, including the root, so color and shadows agree. Settled floor clearance uses the asset bounds. Loaded dead enemies start settled; no death timer enters save data. This is a controlled fall, not a ragdoll or corpse collision solver; inspect nearby walls and other actors manually. Trainer behaviour keeps its existing representation.

Authored enemies now consume the existing smoothed action and impact channels through `game/AuthoredActorMotion.h`. Torso pitch/twist/roll, hip offset and independent arm lift/opening supplement the simple gait and weapon swing. Arm transforms inherit the torso transform; upper-body gestures leave the planted leg chains unchanged. Color and shadow rendering share the same bounded, finite palette. The game remains authoritative for accepted actions, interruption, contact and damage timing; rendering does not run another action clock. Wildlife and neutral residents retain their previous default poses.

`AuthoredAssetTests` captures neutral/action/hit views of Ash sentry, Ironjaw and Oathless in `authored-combat-check`, checks deformation at every LOD, planted lower legs and invalid-channel sanitization. This recovers presentation previously lost during model substitution; it is not a replacement for artist-authored skeletal clips or production skin weights. Inspect shoulder, cloak, shield and weapon clearance during live attacks (manual check 277).

## Collection 03 model adoption

The editable collection and embedded archive now include the locally refined Collection 03 versions of all seven actors, Elder oak and Blighted elder. Highland pine, Hearth cottage, Moon inn and Border watch retain the newer accepted environment versions; their twelve runtime LOD records are byte-identical to the preceding archive. Both editable source copies are synchronized. The previous source and exports are backed up locally under `.blender-local/collection-02/runtime-integration/before-integration`.

The Collection 03 export contained 39 meshes and occupied 13,001,708 bytes before the wolf replacement below. High-resolution source detail remains editable in Blender; runtime exports omit individual fur/hair strands, stitches, abrasion curves and disconnected chainmail rings, whose minimum geometry exceeds the native budget. Representative shader colors feed the existing native material layers. This remains an approximation of Blender shading, not a texture bake.

The reproducible export script is local and ignored: `.blender-local/collection-02/runtime-integration/export-runtime.py`. Run it with Blender in background mode against `assets/authored/collection01.blend`; it writes candidate exports into its runtime-integration directory and validates size limits before writing. `check_runtime.py` in the parent directory checks the archive and preserved environment records before adoption. Do not rerun the older exporter against the refined source without the detail exclusions.

World roles and the native procedural presentation rig remain in place. The separate Collection 03 Blender rigs and action library are not connected to gameplay by this model update. Playable characters retain their customizable equipment-aware renderer, including the separately adopted guardian cuirass; this update does not replace every player class with the guardian body.

## Frostfang anatomical rig integration

Frostfang now overrides the older wolf in `collection01.blend`. Its editable source is `assets/authored/frostfang.blend`; preserve that source when exporting the full collection. Only the wolf's three mesh records were replaced in `collection01.masset`; the other 36 records are byte-identical. The archive is now 13,327,876 bytes, with wolf LODs of 13,918 / 5,534 / 1,906 triangles. Coat vertex colors are retained; dense individual hairs and Blender procedural shading are not reproduced by the native material layer.

`assets/authored/frostfang.motion` embeds normalized four-weight skinning for all three LODs and four looping Blender clips: Idle, Walk, Trot and Gallop. Thirty joints include scapulae, carpi, hind stifles/hocks/metatarsi, toes, jaw, ears and a segmented tail. Runtime interpolation uses quaternion slerp and translation lerp, with smooth gait blending. Existing wildlife travel selects the gait and advances phase by distance actually moved. World rules, locations and saves are unchanged. This source still needs anatomical/art polish; integration does not certify photorealism, terrain IK or production-quality motion.

The native renderer supports 32 palette joints while keeping the existing ten-joint humanoid rig and 32-actor capacity. Palettes use a structured float4 buffer, shared by color and shadow shaders, rather than exceeding the DirectX 11 constant-buffer limit. The WLF1 decoder bounds sizes, counts, weights, quaternions, translations and loop endpoints, and rejects mesh/weight count mismatches.

The local ignored exporter is `.blender-local/collection-02/export_wolf_game.py`; it reads the wolf study, creates candidate files under `wolf-study/runtime`, and preserves other archive records. Previous exports are backed up there under `before-adoption`. `AuthoredAssetTests` additionally validates malformed motion data and captures all four wolf clips across LODs. Other actors still use their existing procedural presentation; their separate Blender clips are not integrated by this change.

## Player Blender motion retargeting

The following v2 notes describe the preserved baseline. The current v4 archive
contains 54 tracks (428,772 bytes), including directional equipment carrying,
bow actions and revised weight/settle. `assets/authored/oldstyle-classes.blend` and its KIT1 export add
27 fitted parts for Warrior, Scout and Mage. See
[oldstyle-player-art.md](oldstyle-player-art.md) for current source preservation,
native formats, class equipment, budgets and review paths. Do not rerun the v2
exporter over the v4 archive.

`player.clips` now embeds 22 v2 human actions plus six preserved compatibility tracks. V2 covers idle, sword/staff guards, directional and equipped walks/runs, sword/staff attacks, jump, fall and landing. The editable action rig is `assets/authored/player-motion-v2.blend`; `player-clips.json` records source/track/archive hashes and contact markers. The ignored exporter is `.blender-local/male-study-20261028/motion-v2/runtime/export_runtime.py`. It reads the existing full v2 Blender character without rewriting it. The old Collection 04 exporters must not overwrite this archive.

The native player keeps its customizable body and equipment. Imported targets drive the existing limb IK and world-space foot contacts. Sword/staff attacks align source markers with authoritative contact/release while allowing a longer visual recovery; interrupted attacks freeze and fade. Staff orientation and both grips follow the imported motion. Class casting gestures and other ranged weapons retain their class presentation. Jump/fall/landing use the accepted airborne state. This is target-based retargeting onto the current body rig, not direct playback of all 57 source bones. See `docs/authored-player-locomotion.md` for the current contract and review paths.

The bounded PCL2 format stores 28 tracks with timing/contact metadata and 19 float32 channels per frame. V2 tracks use 60 Hz source samples; compatibility tracks keep their original sampling. Loading rejects unexpected counts, invalid timing/markers, nonfinite channels, invalid weapon directions, broken loop endpoints, truncation and trailing data. Sampling uses cubic interpolation; attacks also use an arc-length timing map. The 230,768-byte archive is embedded as resource 303; no runtime Blender installation is required.
