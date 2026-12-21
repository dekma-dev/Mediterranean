#pragma once
// Float4-row addresses used by the shared GPU palette. Skinning.h verifies
// each value against the actual CPU type; SceneShader.h embeds the same values.
#define RPG_SKIN_ROWS 302
#define RPG_SKIN_JOINT_ROWS 4
#define RPG_SKIN_NORMAL_ROW 128
#define RPG_SKIN_COLOR_ROW 256
#define RPG_SKIN_VOLUME_ROW 263
#define RPG_SKIN_VOLUME_ROWS 2
#define RPG_SKIN_DEFORMATION_ROW 301
// Human slots 19 and 20 hold the solved leg envelopes, in actor metres.
// Other actor types own all 32 slots and never select the wardrobe shader.
#define RPG_SKIN_CONTACT_ROW 76
// Row-major cloth grid. Each sample is a float4 in shoulder space.
#define RPG_SKIN_DRAPE_ROW 84
#define RPG_SKIN_DRAPE_COUNT 7
#define RPG_SKIN_DRAPE_WIDTH 5
// Two hip, knee, ankle and boot-heel chains in shoulder space.
#define RPG_SKIN_CLOAK_LEG_ROW 120
