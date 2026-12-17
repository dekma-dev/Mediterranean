# Character stage and saved heroes

## Design

The character creation recording (`character_creating.mp4`, sampled at 46, 52, 58, 64 and 70 seconds) guided the framing. Keep the middle of the scene open, let the player turn the figure, and keep the face in view when moving from an outfit to a hair or face adjustment. The lighting and staging use the project's own hall and character artwork.

Established characters can revisit appearance choices in the [Allods Room of Changes](https://allods.ru/october_patch.php?show=already_in_game) and [World of Warcraft's barber shops](https://worldofwarcraft.blizzard.com/en-us/news/23529209). Mediterranean puts this in the roster. The game charges no currency and does not require a new profile.

## Player controls

- Choose **Change appearance** for an existing hero. The editor shows the saved nickname, level and class. During editing the helmet is hidden for inspection. The equipped item stays in the inventory.
- Switch directly between the four tabs. Drag a diamond for continuous preview, roll the wheel over its track for single steps, or use Left and Right on a focused slider. The large arrows retain their coarse steps. Cheek and brow depths are independent.
- Use Ctrl+Z and Ctrl+Y or Ctrl+Shift+Z outside the name field. A complete drag occupies one of 32 undo steps. Start a different edit to replace the redo branch.
- Hold **Space** outside the name field or hold **Compare** with the mouse. The stage uses the original appearance with the current lighting, angle and outfit. The draft values remain visible in the panel. Release to return to the draft.
- Select hall, daylight or firelight. These are inspection lights. They do not change the world clock, the save or the undo stack.
- Use **Apply changes** to write to the original profile. **Cancel** reloads that profile from disk. Escape during a captured drag cancels just the drag.

## Save and input guarantees

The loaded simulation owns the complete campaign. Cosmetic edits call the validated appearance setter. The editor never builds a fresh character to apply changes to an existing hero. On Apply, the simulation serializes normally and a second simulation checks that the result loads with the expected appearance, nickname and class. The profile writer compares the bytes read at entry under its write lock. A conflicting save stays intact and the draft stays open. Applying an older profile uses the existing migration to version 26.

The initial appearance is held separately from the bounded history. During a drag the committed value stays available for rollback on focus loss, display change, right click or Escape. A captured selection frame owns its outfit, light weights and comparison state. The painter does not advance the lighting clock or re-read a live simulation.

## DirectX 11

The stage borrows the near shadow depth slice after any preceding world submission has flushed. The light uses an orthographic projection that tightens from 2.72 to 0.98 metres with zoom, scaled for the subject. The vertex receiver offset follows the texel footprint. The color pass uses the near slice with a soft border and separate key, sky, bounce and rim contributions. The next world submission rebuilds the near slice normally. The persistent far slice and its keys stay untouched.

The stage draws opaque hair first. A depth-tested, read-only blend then covers the thin strand edges and brows. The filter stays inside each of the eight UV strips in the authored atlas. This is an approximation for overlapping translucent cards. The [equipment portrait](wardrobe-motion-2026-12-17.md) now uses the edge blend without a shadow pass. World rendering and the small health-bar portraits retain their original pass counts. Player eyebrows use the existing meshes and follow the head and facial expression even under helmets. NPC faces and the Blender sources are unchanged.

The steel warrior helm rotates about the ears to clear the brows. A fixed front view with the helmet equipped must change when the hair dye changes, even though the scalp is hidden. The same test checks one blended brow draw with a helmet and two blended draws without it.

The renderer skips the pending volumetric sky when an opaque HUD rectangle covers the complete render target. A solid gradient provides the control image. Both outputs must match exactly, while a translucent or partial rectangle must still draw the sky.

In the 1280 × 720 isolated neutral warrior test, each body used 13 ordinary portrait draws and 30 lit stage draws. These break down into 13 color draws, 15 shadow draws and two strand draws. The test subtracts the preceding sky draw. These counts describe submissions for one framing and outfit. They do not measure GPU time or sustained frame rate.

## Reproduction

Build and run `CharacterCreatorTests`, `CharacterSelectionTests`, `SelectionFrameTests` and `ShadowCacheTests` in the intended configuration. The creator test writes PNG files to `creator-review/` in its working directory. Compare `restyle.png`, `inspection-0.png` through `inspection-2.png` and `inspection-full.png`. The isolated male and female hall, daylight and hearth images keep pose, projection and background fixed. Repeating hall after firelight must reproduce the same bytes. The test also prints per-pass draw counts. Different camera and lamp frusta can include different meshes.
