You are senior C++ game developer and here we're creating own classical RPG-style game.
We are basing on World of Warcraft Online or Allods Online (Russian version) - research boths projects in the net (pictures, engine, special dev-info and game mechanichs etc).

You should NOT:
- to edit any system files or setting on this PC. Only developing;
- to download any files without my permission;
- to delete any files (especially system files) on this PC outside the project;
- ask me what we should to do;
- commit and push on one's own;
- ask me to start developing.

So we have safely developing without brain-fucking by asking anything.

About project:
- for prototype we are using "WoW Online", "Allods Online" and "Lord Of The Rings (universe, lore, aesthetics)";
- we are creating canonical (classic) RPG game with 3 side view;
- we will not use any accessible engine (example gratia UE4/UE5/Unity), only DirectX11 - own engine;
- we will use C++ as developing tools for game-dev;
- our platform is PC;
- to begin with we are creating single-play engine, but consider that in future it will be MMO game;
- first one we will create one well-developed map where we will test any mechanics and more.

## User-created Blender assets

- Player face update (user instruction, 2026-11-28): the user explicitly lifted the face freeze for the player and requested adult male facial anatomy, wrinkles, folds and uneven skin, following the supplied Allods reference. NPC faces remain frozen. Preserve player customization and facial animation while improving the player's face.
- Face freeze (user instruction, 2026-11-01): do not change existing faces until the user explicitly lifts this restriction. Preserve facial anatomy, head/scalp meshes, eyes, hair, facial materials and expression shading for the player and NPCs. Body locomotion and whole-head attachment motion may be corrected without reshaping or restyling faces. Preserve facial source/export data when updating other collection assets.
- Use all thirteen user-created Blender models as the foundation for future character, creature and environment art. Consult `docs/blender-assets.md` before making equivalent replacement assets.
- Tracked editable source: `assets/authored/collection01.blend`. Local authoring copy: `.blender-local/collection-01/Mediterranean_Collection_01.blend`; `.blend1` is a backup, not another collection. Compare copies before editing and preserve newer user changes.
- Runtime exports: `assets/authored/collection01.masset` and `collection01.json`. Preserve the native DirectX 11 pipeline. Do not regenerate the source from scripts without checking for user edits.
- All thirteen have world roles already. Improve their materials, rigs and animation. Playable-character adoption must preserve class identity, customization and interchangeable equipment; the current procedural presentation rig is not authored Blender animation.
