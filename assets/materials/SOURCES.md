# Surface sources

Imported with the user's permission on 2026-11-01. Poly Haven distributes these
assets under [CC0 1.0](https://polyhaven.com/license), permitting redistribution
and commercial use. No attribution is required; the sources are retained here
for provenance.

| Runtime layer | Source | Authors | Measured coverage |
| --- | --- | --- | --- |
| Bark | [Bark Brown 01](https://polyhaven.com/a/bark_brown_01) | Rob Tuytel | 1 × 1 m |
| Wood | [Wood Planks Dirt](https://polyhaven.com/a/wood_planks_dirt) | Rob Tuytel | 2 × 2 m |
| Stone | [Rock Boulder Dry](https://polyhaven.com/a/rock_boulder_dry) | Dimitrios Savva, Rico Cilliers | 1.8 × 1.8 m |
| Plaster | [Painted Plaster Wall](https://polyhaven.com/a/painted_plaster_wall) | Amal Kumar | 2 × 2 m |

Each import uses the original 2048 × 2048 diffuse, OpenGL normal and roughness
JPG maps. Runtime PNGs pack sRGB diffuse in RGB and linear roughness in alpha.
Normals are renormalized and their green channel is inverted for the renderer's
top-left texture-V convention. No imported map is downsampled. `surfaces.json`
records source URLs, official MD5, SHA-256, sizes and runtime output hashes.
Imported diffuse colors supply the base tone. The shader adds local weathering
and uses the joinery's direction and dye on the timber-framed buildings.
Downloaded originals and import scripts are ignored under `.blender-local`.

## Local surface fields

The 1024 × 1024 roof and fur fields use the same color, roughness and normal
packing. Both pairs were authored locally from periodic height fields.

* `roof` covers 1.18 m of split slate with mineral bands, chipped beds, lichen
  and iron deposits. The Blender roof supplies the overlapping edges. The
  projection follows both pitches to avoid imposing a second set of joints.
* `fur` covers about 0.35 m of undercoat and swept guard hairs. The shader
  combs the field in bind space for legs, flanks and back. Wolf and boar use
  this field on both original coat material IDs, including the front legs.
* `dawnwatch` holds the secondary settlement atlas. See
  [Dawnwatch](../../docs/blender-assets.md#dawnwatch-at-the-warehouse-2026-12-18)
  for the original sources and packing tool.

The renderer keeps four 2K pairs and three 1K pairs at native resolution.
The RGBA arrays with full mip chains occupy 212,511,384 bytes. Veins and
needle coverage occupy the procedural 128-square bark slot. Trunks still
sample the separate 2K bark layer. No extra texture bindings are required.

Run `MediterraneanAssetReview.exe --surfaces <directory>` for fixed-camera
DirectX captures of buildings, crowns, trunks, coats and enemy gear.
