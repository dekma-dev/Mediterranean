# Fitting equipment in motion

The camera changes in the supplied `character_creating.mp4` at 55, 67, 79 and 91 seconds informed the transition between the head, the hands and a full view of the weapon. The early fight in `pve_loc2.mp4` also shows how little screen space a hero occupies in the world. This pass keeps fine inspection in the side window and improves the silhouette in the world. Independent helmet and cloak controls follow the precedent described in [Blizzard's appearance overview](https://worldofwarcraft.blizzard.com/en-gb/news/24303313).

## Playing

Open **C**. Drag the figure horizontally to turn it, roll the wheel over the figure to approach the face, and right-click or choose **Front** to reset. Right-click during a turn cancels that gesture. Movement in the world remains available. Two checkboxes control the actual hero's helmet and cloak, including their appearance on the roster. They never move the item or take away its attributes.

Open **I** and select an unequipped item. Choose **Try on** or drop the item on the figure in **C**. Dropping it on its equipment slot still equips it. Combine several slots, or repeat a selection to remove that piece from the preview. A highlighted bag entry and a banner identify the trial. The armor and damage numbers remain the live values, with signed differences alongside them. Trying a hidden cloak or helmet reveals that piece in the preview only.

Use **Basic** or **Heavy** under the figure to play a weapon movement in the trial outfit. Both return to full-body framing. The animation uses the same weapon clips, class action channels and hand alignment as the roster demonstration. Only the preview moves. **Clear fitting** or closing **C** discards the trial. Equipping an item remains a separate inventory action.

## Runtime ownership

- `FittingRoom` keeps one item type per equipment slot. Its temporary inventory copy uses the same equip rules as the campaign. Sorting the bag keeps a selection. Removing the last copy drops it. The preview, animation clocks, turn and zoom are local to the interface. Rendering consumes the published pose and cannot tick the springs or issue combat commands.
- Save version 27 appends a validated mask to `IDENTITY`. Bit 0 hides the helmet and bit 1 hides the cloak. Older saves show equipped items by default. Invalid masks reject the load. Visibility changes go through the ordinary command and replay path. As with other campaign changes, save with F5 before testing a reload.
- Two coupled damped springs drive the middle and ends of long hair in head space. They respond to angular velocity, acceleration, air motion and landing. The cap, brows and short styles remain fixed. A shared vertex deformation and normal correction drive color and shadow output. The tied styles tuck under the existing root socket on both LODs. The response is bounded and has no per-strand collision solver.
- The hero's attachments inherit the body marker through LOD selection. Shaded surfaces receive additional reflected light. The small inspection window uses the stage lighting and alpha edges for hair and brows while leaving both world shadow maps alone. The large editor retains its dedicated self-shadow view.
- Open cowls retain the selected hair with motion constrained under the lining. Steel helmets leave the brows visible. The cloak rolls over the shoulders. Multi-piece shoulder ornaments share an arm-relative pivot. The source meshes and NPC faces are unchanged.

## Validation and measurement

`CharacterCreatorTests` renders both bodies in a heavy attack for warrior, scout, mage and priest. It checks the separate hair and brow passes, visibility replay, save migration, bag sorting and removal, projection of equipment stats, gesture cancellation, world motion, fixed styles and changing hair at matched times. It writes the `wardrobe-*`, `gear-*`, `cowl-*`, `locks-*` and `tie-*` images under `creator-review` in its working directory. The images support visual checks. These tests do not certify collision-free cloth through every animation frame.

Run the Release executable from its build directory with `--character-profile` for 360 measured frames per scene or `--character-profile-long` for 3,600. Both warm up for 45 frames per scene. The diagnostic uses a hidden 1280 × 720 DirectX 11 window, fixed input steps and unsynchronized presentation. It turns the female hero with long hair in the editor, then orbits in the world with and without the character window. GPU timestamps are attributed to their source frame. The diagnostic collects available samples without waiting for late queries.

| Scene | Short before GPU median / p95, ms | Short after GPU median / p95, ms | Long after GPU median / p95, ms | Long after mean draws |
| --- | ---: | ---: | ---: | ---: |
| Editor | 1.43 / 1.82 | 1.78 / 2.15 | 1.20 / 1.83 | 34.00 |
| World | 13.17 / 18.40 | 6.92 / 8.57 | 5.90 / 6.94 | 212.43 |
| World with C | 13.64 / 14.87 | 6.64 / 7.23 | 6.52 / 7.21 | 230.43 |

All requested GPU samples arrived. The short runs varied substantially, including in the editor. The extended orbit visits more camera angles. These numbers do not establish a speedup, an FPS guarantee or thermal behavior. The short runs recorded the same world and editor draw counts before and after. The equipment view added two strand-edge draws. The long run measured about 0.63 ms between the two world medians on this machine.

The Release memory test exercised six generations of graphics, window and audio resources, 24 resize and class changes and a 2,880-frame session. Private bytes rose from 986,558,464 at sample 7 to 986,718,208 at sample 15. Samples 11 through 15 had identical private bytes, working set and handle counts. The test's ownership and growth checks passed. This covers a short diagnostic session with a substantial resident footprint. It cannot rule out leaks on longer routes or in untested menus.
