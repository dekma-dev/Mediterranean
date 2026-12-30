cmake_minimum_required(VERSION 3.20)
project(RPGNative LANGUAGES CXX RC)

if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
endif()

if (NOT WIN32)
  message(FATAL_ERROR "Mediterranean requires Windows and DirectX 11.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Keep compiler debug records in object files instead of a shared PDB server.
# The linker still emits the executable PDB for Visual Studio debugging. This
# also permits local builds when mspdbsrv cannot be reached (MSVC C1902).
if(MSVC)
  foreach(config DEBUG RELWITHDEBINFO)
    string(REGEX REPLACE "/Z[iI]" "/Z7" CMAKE_CXX_FLAGS_${config} "${CMAKE_CXX_FLAGS_${config}}")
  endforeach()
endif()

if(MSVC AND CMAKE_GENERATOR MATCHES "Ninja")
  include(cmake/DetectMsvcIncludes.cmake)
endif()

include(cmake/QuestText.cmake)
generate_quest_text("${CMAKE_CURRENT_BINARY_DIR}/generated/QuestText.generated.h")

add_library(MediterraneanSimulation STATIC game/Simulation.cpp game/GateWatch.cpp game/NorthRoad.cpp game/ReliefConvoy.cpp game/NightCrossing.cpp game/BrokenSeal.cpp game/VillageDefence.cpp game/AfterBell.cpp game/LastVigil.cpp game/DawnTrail.cpp game/FeverWard.cpp game/DrownedQuay.cpp game/SaltMill.cpp game/Tollhouse.cpp game/Anchorage.cpp game/Lighthouse.cpp game/SaltCutters.cpp game/TideLedger.cpp game/CommandExecution.cpp game/Population.cpp game/Progression.cpp game/WorldMap.cpp game/Location.cpp game/Inventory.cpp game/Forge.cpp game/Runes.cpp game/IronBell.cpp game/Trophies.cpp game/Trade.cpp game/Quests.cpp)
target_sources(MediterraneanSimulation PRIVATE game/TuskHunt.cpp game/WolfRescue.cpp)
target_include_directories(MediterraneanSimulation PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_include_directories(MediterraneanSimulation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(SceneShaderCompiler tools/SceneShaderCompiler.cpp)
target_include_directories(SceneShaderCompiler PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(SceneShaderCompiler PRIVATE UNICODE _UNICODE NOMINMAX)
target_link_libraries(SceneShaderCompiler PRIVATE d3dcompiler)
if(MSVC)
  target_compile_options(SceneShaderCompiler PRIVATE /W4 /EHsc)
endif()
set(scene_shader_header "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>/SceneBytecode.generated.h")
add_custom_command(OUTPUT "${scene_shader_header}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>"
  COMMAND $<TARGET_FILE:SceneShaderCompiler> "${scene_shader_header}"
  DEPENDS SceneShaderCompiler engine/SceneShader.h engine/SkinPaletteLayout.h engine/WardrobeShader.inc engine/DawnwatchShader.inc
    engine/WorldSurfaceShader.inc
    engine/SpellVolumeShader.inc engine/SpellGlowShader.inc engine/SpellFieldShader.inc engine/PressureShader.inc
  COMMENT "Compiling embedded DirectX 11 shaders"
  VERBATIM)

add_library(ObjImport STATIC tools/ObjImport.cpp)
add_library(SkeletonRuntime STATIC engine/Skeleton.cpp)
add_library(GltfRigImport STATIC tools/GltfRigImport.cpp)
target_link_libraries(GltfRigImport PUBLIC SkeletonRuntime)
add_executable(RigAssetInspector tools/RigAssetInspector.cpp)
target_link_libraries(RigAssetInspector PRIVATE GltfRigImport)
if(MSVC)
  target_compile_options(GltfRigImport PRIVATE /W4 /EHsc)
endif()
target_include_directories(SkeletonRuntime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(SkeletonRuntime PUBLIC NOMINMAX)
if(MSVC)
  target_compile_options(SkeletonRuntime PRIVATE /W4 /EHsc)
endif()
target_include_directories(ObjImport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(ObjImport PUBLIC NOMINMAX)
add_executable(MeshAssetCompiler tools/MeshAssetCompiler.cpp)
target_link_libraries(MeshAssetCompiler PRIVATE ObjImport)
if(MSVC)
  target_compile_options(ObjImport PRIVATE /W4 /EHsc)
  target_compile_options(MeshAssetCompiler PRIVATE /W4 /EHsc)
endif()
set(blade_source "${CMAKE_CURRENT_SOURCE_DIR}/assets/weapons/frontier-blade.obj")
set(blade_header "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>/Blade.generated.h")
add_custom_command(OUTPUT "${blade_header}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>"
  COMMAND $<TARGET_FILE:MeshAssetCompiler> "${blade_source}" "${blade_header}" Blade
  DEPENDS MeshAssetCompiler "${blade_source}"
  COMMENT "Validating and embedding the authored blade mesh"
  VERBATIM)
# One producer shared by the client and standalone geometry checks.
set(armor_headers "")
foreach(detail IN ITEMS Cuirass CuirassLow ShoulderLeft ShoulderLeftLow ShoulderRight ShoulderRightLow Fauld FauldLow
                        Rerebrace RerebraceLow WingedCouter WingedCouterLow ElbowLame ElbowLameLow
                        GuildSleeve GuildSleeveLow RoadCowl RoadCowlLow PilgrimPin PilgrimPinLow
                        GothicTippet GothicTippetLow PorterGuard PorterGuardLow
                        Instep InstepLow SabatonLame SabatonLameLow ToeCap ToeCapLow
                        HeelCounter HeelCounterLow AnkleCuff AnkleCuffLow GreaveBack GreaveBackLow
                        Gauntlet GauntletLow WristLame WristLameLow
                        MantleClasp MantleClaspLow MantleClaspSlim MantleClaspSlimLow
                        WatchMantle TravellerMantle
                        Poleyn PoleynLow KneeLame KneeLameLow
                        TassetMount TassetMountLow TassetUpper TassetUpperLow TassetLower TassetLowerLow
                        ArmingBlade ArmingBladeLow ArmingHilt ArmingHiltLow ArmingInlay ArmingInlayLow
                        VigilBlade VigilBladeLow VigilHilt VigilHiltLow VigilInlay VigilInlayLow
                        SwordGrip SwordGripLow BracerLiner BracerLinerLow
                        Gaiter GaiterLow GaiterSlim GaiterSlimLow
                        PauldronCap PauldronCapLow PauldronCrown PauldronCrownLow PauldronSpaulder PauldronSpaulderLow
                        PauldronLame PauldronLameLow PauldronSkirt PauldronSkirtLow)
  string(REGEX REPLACE "([a-z])([A-Z])" "\\1-\\2" armor_name "${detail}")
  string(TOLOWER "${armor_name}" armor_name)
  set(armor_name "guardian-${armor_name}")
  set(armor_source "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/${armor_name}.obj")
  set(armor_header "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>/${detail}.generated.h")
  add_custom_command(OUTPUT "${armor_header}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>"
    COMMAND $<TARGET_FILE:MeshAssetCompiler> "${armor_source}" "${armor_header}" ${detail}
    DEPENDS MeshAssetCompiler "${armor_source}"
    COMMENT "Embedding authored guardian armor"
    VERBATIM)
  list(APPEND armor_headers "${armor_header}")
endforeach()
set(head_headers "")
foreach(detail IN ITEMS Head HeadMedium HeadFar Hair HairLow Eye EyeLow Hand HandMedium HandFar Boot BootLow Foot FootLow BootMaleFitted BootMaleFittedLow BootMaleFittedRight BootMaleFittedRightLow BootFemaleFitted BootFemaleFittedLow BootFemaleFittedRight BootFemaleFittedRightLow)
  string(REGEX REPLACE "([a-z])([A-Z])" "\\1-\\2" head_name "${detail}")
  string(TOLOWER "${head_name}" head_name)
  set(head_source "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/player-${head_name}.obj")
  set(head_header "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>/Player${detail}.generated.h")
  add_custom_command(OUTPUT "${head_header}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>"
    COMMAND $<TARGET_FILE:MeshAssetCompiler> "${head_source}" "${head_header}" Player${detail}
    DEPENDS MeshAssetCompiler "${head_source}"
    COMMENT "Embedding authored player detail"
    VERBATIM)
  list(APPEND head_headers "${head_header}")
endforeach()
# Distinct anatomical faces share the bounded, immutable equipment compiler.
foreach(identity IN ITEMS Broad Lean Young Mature Elder)
  foreach(part IN ITEMS Head HeadMedium HeadFar Hair HairLow)
    set(symbol "Face${identity}${part}")
    string(REGEX REPLACE "([a-z])([A-Z])" "\\1-\\2" source_name "${symbol}")
    string(TOLOWER "${source_name}" source_name)
    set(face_source "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/${source_name}.obj")
    set(face_header "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>/${symbol}.generated.h")
    add_custom_command(OUTPUT "${face_header}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>"
      COMMAND $<TARGET_FILE:MeshAssetCompiler> "${face_source}" "${face_header}" ${symbol}
      DEPENDS MeshAssetCompiler "${face_source}"
      COMMENT "Embedding anatomical face identity"
      VERBATIM)
    list(APPEND head_headers "${face_header}")
  endforeach()
endforeach()
# Female portrait is independent of the existing male/NPC face identities.
foreach(part IN ITEMS Head HeadMedium HeadFar Hair HairLow)
  string(REGEX REPLACE "([a-z])([A-Z])" "\\1-\\2" female_name "${part}")
  string(TOLOWER "${female_name}" female_name)
  set(female_source "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/female-${female_name}.obj")
  set(female_header "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>/Female${part}.generated.h")
  add_custom_command(OUTPUT "${female_header}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>"
    COMMAND $<TARGET_FILE:MeshAssetCompiler> "${female_source}" "${female_header}" Female${part}
    DEPENDS MeshAssetCompiler "${female_source}"
    COMMENT "Embedding female player portrait" VERBATIM)
  list(APPEND head_headers "${female_header}")
endforeach()
add_custom_target(EmbeddedMeshes DEPENDS "${blade_header}" ${armor_headers} ${head_headers})

add_library(MediterraneanClient STATIC
  "${scene_shader_header}"
  engine/Engine.cpp
  engine/Audio.cpp
  engine/AudioDelivery.cpp
  engine/AudioFrame.cpp
  engine/AcousticDesign.cpp
  engine/WorldAcoustics.cpp
  engine/RoomReverb.cpp
  engine/RecordedAudio.cpp
  engine/Renderer.cpp
  engine/TexturePreparation.cpp
  engine/RenderBindings.cpp
  engine/RendererGlow.cpp
  engine/RendererPressure.cpp
  engine/RendererField.cpp
  game/SpellVfx.cpp
  game/SpellFlight.cpp
  game/ClassImpact.cpp
  game/ClassCharge.cpp
  game/ClassOpportunity.cpp
  game/SpellFields.cpp
  game/CastEffects.cpp
  game/SustainedEffects.cpp
  engine/AuthoredAssets.cpp
  engine/AtlasArt.cpp
  engine/WolfAnimation.cpp
  engine/PlayerClips.cpp
  engine/HeroMotion.cpp
  engine/FrontierMotion.cpp
  engine/BeastClips.cpp
  game/FrontierController.cpp
  engine/ClassArt.cpp
  engine/CreatorArt.cpp
  engine/FemaleArt.cpp
  engine/GpuTimer.cpp
  engine/Geometry.cpp
  engine/Skinning.cpp
  engine/PlayerBody.cpp
  engine/HandSkinning.cpp
  engine/FontAtlas.cpp
  platform/Win32Window.cpp
  game/RenderFrame.cpp
  game/SceneSnapshot.cpp
  game/HudSnapshot.cpp
  game/Game.cpp
  game/CharacterSelection.cpp
  game/SelectionFrame.cpp
  game/ProfileStorage.cpp
  game/WorldView.cpp
  game/LandmarkView.cpp
  game/CharacterView.cpp
  game/CharacterPose.cpp
  game/HandPose.cpp
  game/CharacterRig.cpp
  game/CombatEffects.cpp
  game/ImpactParticles.cpp
  game/ImpactPressure.cpp
  game/ClassEffects.cpp
  game/Interface.cpp
  game/InterfaceState.cpp
  game/MapArtwork.cpp
  game/TerrainSurface.cpp
)
add_dependencies(MediterraneanClient EmbeddedMeshes)
if(MSVC)
  set_property(SOURCE engine/Geometry.cpp APPEND PROPERTY COMPILE_OPTIONS /bigobj)
endif()
# Embed artwork in every native client host (including offscreen test hosts).
# Resource include paths make RC independent of the build working directory.
set(collection_rc "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/Collection.rc")
set(artwork_rc "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/UiArtwork.rc"
               "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/AudioArtwork.rc")
if(MSVC AND CMAKE_GENERATOR MATCHES "^Ninja")
  # Each INTERFACE source otherwise runs rc.exe in every consuming target.
  # Pass the .res objects directly to the linker. A static library would
  # discard them because the resources have no referenced C++ symbols.
  add_library(MediterraneanCollection OBJECT ${collection_rc})
  target_include_directories(MediterraneanCollection PRIVATE assets/authored)
  add_library(MediterraneanArtwork OBJECT ${artwork_rc})
  target_include_directories(MediterraneanArtwork PRIVATE assets/ui assets/audio assets/effects)
  set(collection_rc "$<TARGET_OBJECTS:MediterraneanCollection>")
  set(artwork_rc "$<TARGET_OBJECTS:MediterraneanArtwork>")
endif()
target_sources(MediterraneanClient INTERFACE ${collection_rc} ${artwork_rc})
set_source_files_properties(assets/ui/UiArtwork.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/antique-frame.png;${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/chapter-hall.png;${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/equipment-icons.png;${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/combat-spells.png;${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/class-spells.png;${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/priest-disciplines.png")
file(GLOB SURFACE_MATERIAL_MAPS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/*-color.png" "${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/*-normal.png")
set_source_files_properties(assets/authored/Collection.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/collection01.masset;${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/frostfang.motion;${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/player.clips;${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/heroes.motion;${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/frontier.motion;${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/beasts.motion;${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/player-body.skin;${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/oldstyle-classes.kit")
set_property(SOURCE assets/authored/Collection.rc APPEND PROPERTY OBJECT_DEPENDS ${SURFACE_MATERIAL_MAPS} "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/campaign.kit")
set_property(SOURCE assets/authored/Collection.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/appearance06.masset")
set_property(SOURCE assets/authored/Collection.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/creator/creator.meshes" "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/creator/color.png" "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/creator/normal.png" "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/character-creator-v2/textures/II_expression.png")
set_property(SOURCE assets/authored/Collection.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/class-garments.weights" "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/female-body.skin" "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored/female-garments.kit")
target_include_directories(MediterraneanClient INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/assets/authored")
target_include_directories(MediterraneanClient INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui")

target_include_directories(MediterraneanClient INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio")
set_source_files_properties(assets/audio/AudioArtwork.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/combat-recordings.bank;${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/menu-choir.wav;${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/world-choir.wav;${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/combat-choir.wav")
target_include_directories(MediterraneanClient INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/assets/effects")
set_property(SOURCE assets/ui/UiArtwork.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/effects/combat-vfx.png")
add_library(LaunchSupport STATIC launcher/LaunchSupport.cpp)
target_include_directories(LaunchSupport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(LaunchSupport PUBLIC UNICODE _UNICODE NOMINMAX)
target_compile_definitions(LaunchSupport PRIVATE RPG_SAVE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/saves" RPG_PROJECT_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(MediterraneanLauncher WIN32 launcher/Main.cpp launcher/Launcher.rc)
target_include_directories(MediterraneanLauncher PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/launcher)
target_link_libraries(MediterraneanLauncher PRIVATE LaunchSupport gdiplus shlwapi shell32 user32 gdi32 ole32 uxtheme comctl32)
if(MSVC)
  target_compile_options(LaunchSupport PRIVATE /W4 /EHsc)
  target_compile_options(MediterraneanLauncher PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
endif()
add_executable(RPGNative WIN32 main.cpp)
target_link_libraries(RPGNative PRIVATE MediterraneanClient LaunchSupport)
add_dependencies(MediterraneanLauncher RPGNative)
add_executable(MediterraneanAssetReview tools/AssetReview.cpp)
target_link_libraries(MediterraneanAssetReview PRIVATE MediterraneanClient)

target_include_directories(MediterraneanClient PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(MediterraneanClient PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")

target_compile_definitions(MediterraneanClient PUBLIC UNICODE _UNICODE NOMINMAX)
target_compile_definitions(MediterraneanClient PRIVATE RPG_SAVE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/saves")

if (MSVC)
  target_compile_options(MediterraneanClient PRIVATE /W4 /EHsc)
endif()

target_link_libraries(MediterraneanClient PUBLIC MediterraneanSimulation d3d11 dxgi dxguid d3dcompiler user32 gdi32 windowscodecs ole32 shell32 psapi xaudio2)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT RPGNative)

include(CTest)
if (BUILD_TESTING)
  add_executable(LocalizationTests tests/LocalizationTests.cpp)
  target_include_directories(LocalizationTests PRIVATE .)
  target_link_libraries(LocalizationTests PRIVATE MediterraneanSimulation)
  add_test(NAME LocalizationTests COMMAND LocalizationTests)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME LocalizationCoverage COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-localization.py")
    set_tests_properties(LocalizationCoverage PROPERTIES ENVIRONMENT "PYTHONIOENCODING=utf-8")
  endif()

  add_executable(AuthoredAssetTests tests/AuthoredAssetTests.cpp)
  target_link_libraries(AuthoredAssetTests PRIVATE MediterraneanClient)
  add_test(NAME AuthoredAssetTests COMMAND AuthoredAssetTests)
  add_executable(ActorPresentationTests tests/ActorPresentationTests.cpp)
  target_link_libraries(ActorPresentationTests PRIVATE MediterraneanClient)
  add_test(NAME ActorPresentationTests COMMAND ActorPresentationTests)
  add_executable(ImportedBodyTests tests/ImportedBodyTests.cpp)
  target_link_libraries(ImportedBodyTests PRIVATE MediterraneanClient GltfRigImport)
  target_compile_definitions(ImportedBodyTests PRIVATE RPG_MESH_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/hinge-mesh.glb")
  add_test(NAME ImportedBodyTests COMMAND ImportedBodyTests)
  add_executable(GltfRigImportTests tests/GltfRigImportTests.cpp)
  target_link_libraries(GltfRigImportTests PRIVATE GltfRigImport)
  target_compile_definitions(GltfRigImportTests PRIVATE RPG_RIG_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/hinge-rig.glb")
  target_compile_definitions(GltfRigImportTests PRIVATE RPG_MOTION_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/hinge-motion.glb")
  target_compile_definitions(GltfRigImportTests PRIVATE RPG_MESH_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/hinge-mesh.glb")
  add_test(NAME GltfRigImportTests COMMAND GltfRigImportTests)
  add_test(NAME RigAssetInspectorFixture COMMAND RigAssetInspector "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/hinge-rig.glb")
  set_tests_properties(RigAssetInspectorFixture PROPERTIES PASS_REGULAR_EXPRESSION "Validated rig joints: 2")
  add_test(NAME RigAssetInspectorMotion COMMAND RigAssetInspector "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/hinge-motion.glb")
  set_tests_properties(RigAssetInspectorMotion PROPERTIES PASS_REGULAR_EXPRESSION "Validated clips: 1")
  add_test(NAME RigAssetInspectorMesh COMMAND RigAssetInspector "${CMAKE_CURRENT_SOURCE_DIR}/assets/characters/hinge-mesh.glb")
  set_tests_properties(RigAssetInspectorMesh PROPERTIES PASS_REGULAR_EXPRESSION "Validated mesh vertices: 6; triangles: 4")
  add_executable(SkeletonTests tests/SkeletonTests.cpp)
  target_link_libraries(SkeletonTests PRIVATE SkeletonRuntime)
  add_test(NAME SkeletonTests COMMAND SkeletonTests)
  add_executable(GpuFrameQueueTests tests/GpuFrameQueueTests.cpp)
  target_include_directories(GpuFrameQueueTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_definitions(GpuFrameQueueTests PRIVATE NOMINMAX)
  target_link_libraries(GpuFrameQueueTests PRIVATE d3d11 dxgi user32)
  add_test(NAME GpuFrameQueueTests COMMAND GpuFrameQueueTests)
  set_tests_properties(GpuFrameQueueTests PROPERTIES TIMEOUT 30)
  add_executable(FramePacingTests tests/FramePacingTests.cpp)
  target_include_directories(FramePacingTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_definitions(FramePacingTests PRIVATE NOMINMAX UNICODE _UNICODE)
  target_link_libraries(FramePacingTests PRIVATE user32)
  add_test(NAME FramePacingTests COMMAND FramePacingTests)
  set_tests_properties(FramePacingTests PROPERTIES TIMEOUT 20)
  add_executable(ShadowCacheTests tests/ShadowCacheTests.cpp)
  target_link_libraries(ShadowCacheTests PRIVATE MediterraneanClient)
  add_test(NAME ShadowCacheTests COMMAND ShadowCacheTests)
  set_tests_properties(ShadowCacheTests PROPERTIES TIMEOUT 120)
  add_executable(MemoryLifetimeTests tests/MemoryLifetimeTests.cpp)
  target_link_libraries(MemoryLifetimeTests PRIVATE MediterraneanClient)
  add_test(NAME MemoryLifetimeTests COMMAND MemoryLifetimeTests)
  set_tests_properties(MemoryLifetimeTests PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE)
  add_executable(GraphicsLifecycleTests tests/GraphicsLifecycleTests.cpp)
  add_executable(TexturePreparationTests tests/TexturePreparationTests.cpp)
  add_executable(CharacterCreatorTests tests/CharacterCreatorTests.cpp)
  target_link_libraries(CharacterCreatorTests PRIVATE MediterraneanClient)
  add_test(NAME CharacterCreatorTests COMMAND CharacterCreatorTests)
  set_tests_properties(CharacterCreatorTests PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
  add_executable(CommandExecutionTests tests/CommandExecutionTests.cpp)
  target_link_libraries(CommandExecutionTests PRIVATE MediterraneanClient)
  add_test(NAME CommandExecutionTests COMMAND CommandExecutionTests)
  set_tests_properties(CommandExecutionTests PROPERTIES TIMEOUT 90)
  add_executable(RenderFrameTests tests/RenderFrameTests.cpp)
  add_executable(RenderLayoutTests tests/RenderLayoutTests.cpp)
  target_link_libraries(RenderLayoutTests PRIVATE MediterraneanClient)
  add_test(NAME RenderLayoutTests COMMAND RenderLayoutTests)
  set_tests_properties(RenderLayoutTests PROPERTIES TIMEOUT 180)
  add_executable(SelectionFrameTests tests/SelectionFrameTests.cpp)
  target_link_libraries(SelectionFrameTests PRIVATE MediterraneanClient)
  add_test(NAME SelectionFrameTests COMMAND SelectionFrameTests)
  set_tests_properties(SelectionFrameTests PROPERTIES TIMEOUT 180)
  target_link_libraries(RenderFrameTests PRIVATE MediterraneanClient)
  add_test(NAME RenderFrameTests COMMAND RenderFrameTests)
  set_tests_properties(RenderFrameTests PROPERTIES TIMEOUT 120)
  add_executable(ScenePublicationTests tests/ScenePublicationTests.cpp)
  target_link_libraries(ScenePublicationTests PRIVATE MediterraneanClient)
  add_test(NAME ScenePublicationTests COMMAND ScenePublicationTests)
  set_tests_properties(ScenePublicationTests PROPERTIES TIMEOUT 120)
  target_link_libraries(TexturePreparationTests PRIVATE MediterraneanClient)
  add_test(NAME TexturePreparationTests COMMAND TexturePreparationTests)
  set_tests_properties(TexturePreparationTests PROPERTIES TIMEOUT 90)
  add_executable(ExecutionTests tests/ExecutionTests.cpp)
  add_executable(FrameAdmissionTests tests/FrameAdmissionTests.cpp)
  target_link_libraries(FrameAdmissionTests PRIVATE MediterraneanClient)
  add_test(NAME FrameAdmissionTests COMMAND FrameAdmissionTests)
  set_tests_properties(FrameAdmissionTests PROPERTIES TIMEOUT 90)
  target_link_libraries(ExecutionTests PRIVATE MediterraneanClient)
  add_test(NAME ExecutionTests COMMAND ExecutionTests)
  set_tests_properties(ExecutionTests PROPERTIES TIMEOUT 60)
  add_executable(RenderBindingsTests tests/RenderBindingsTests.cpp engine/RenderBindings.cpp)
  target_include_directories(RenderBindingsTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_definitions(RenderBindingsTests PRIVATE NOMINMAX UNICODE _UNICODE)
  target_link_libraries(RenderBindingsTests PRIVATE d3d11 dxgi user32)
  add_test(NAME RenderBindingsTests COMMAND RenderBindingsTests)
  set_tests_properties(RenderBindingsTests PROPERTIES TIMEOUT 45)
  target_link_libraries(GraphicsLifecycleTests PRIVATE MediterraneanClient)
  add_test(NAME GraphicsLifecycleTests COMMAND GraphicsLifecycleTests)
  set_tests_properties(GraphicsLifecycleTests PROPERTIES TIMEOUT 180)
  add_executable(ShaderContractTests tests/ShaderContractTests.cpp)
  target_include_directories(ShaderContractTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_definitions(ShaderContractTests PRIVATE NOMINMAX)
  target_link_libraries(ShaderContractTests PRIVATE d3dcompiler)
  add_test(NAME ShaderContractTests COMMAND ShaderContractTests)
  set_tests_properties(ShaderContractTests PROPERTIES TIMEOUT 90)
  add_executable(SurfaceStorageTests tests/SurfaceStorageTests.cpp)
  target_include_directories(SurfaceStorageTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME SurfaceStorageTests COMMAND SurfaceStorageTests)
  add_executable(BenchmarkStatsTests tests/BenchmarkStatsTests.cpp)
  target_include_directories(BenchmarkStatsTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME BenchmarkStatsTests COMMAND BenchmarkStatsTests)
  add_executable(ClassEquipmentTests tests/ClassEquipmentTests.cpp)
  target_link_libraries(ClassEquipmentTests PRIVATE MediterraneanClient)
  add_test(NAME ClassEquipmentTests COMMAND ClassEquipmentTests)
  set_tests_properties(ClassEquipmentTests PROPERTIES TIMEOUT "$<IF:$<CONFIG:Debug>,120,45>")
  add_executable(ActionClipTests tests/ActionClipTests.cpp)
  add_executable(CharacterArtTests tests/CharacterArtTests.cpp)
  target_link_libraries(CharacterArtTests PRIVATE MediterraneanClient)
  add_test(NAME CharacterArtTests COMMAND CharacterArtTests)
  add_executable(HumanFaceTests tests/HumanFaceTests.cpp)
  target_link_libraries(HumanFaceTests PRIVATE MediterraneanClient)
  add_test(NAME HumanFaceTests COMMAND HumanFaceTests)
  target_link_libraries(ActionClipTests PRIVATE MediterraneanClient)
  add_test(NAME ActionClipTests COMMAND ActionClipTests)
  # Debug also sweeps every invocation with/without the authored weapon layer.
  set_tests_properties(ActionClipTests PROPERTIES TIMEOUT "$<IF:$<CONFIG:Debug>,120,45>")
  add_executable(ClassCampaignTests tests/ClassCampaignTests.cpp)
  target_link_libraries(ClassCampaignTests PRIVATE MediterraneanClient)
  target_compile_definitions(ClassCampaignTests PRIVATE RPG_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  add_test(NAME ClassCampaignTests COMMAND ClassCampaignTests)
  set_tests_properties(ClassCampaignTests PROPERTIES TIMEOUT 45)
  add_executable(CharacterSelectionTests tests/CharacterSelectionTests.cpp)
  add_executable(WildlifeTests tests/WildlifeTests.cpp)
  target_link_libraries(WildlifeTests PRIVATE MediterraneanClient)
  add_test(NAME WildlifeTests COMMAND WildlifeTests)
  target_link_libraries(CharacterSelectionTests PRIVATE MediterraneanClient)
  target_compile_definitions(CharacterSelectionTests PRIVATE RPG_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  add_test(NAME CharacterSelectionTests COMMAND CharacterSelectionTests)
  set_tests_properties(CharacterSelectionTests PROPERTIES TIMEOUT 120)
  add_executable(LauncherTests tests/LauncherTests.cpp)
  target_link_libraries(LauncherTests PRIVATE LaunchSupport MediterraneanClient)
  add_dependencies(LauncherTests RPGNative)
  target_compile_definitions(LauncherTests PRIVATE RPG_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  add_test(NAME LauncherTests COMMAND LauncherTests)
  add_test(NAME LauncherUiTests COMMAND MediterraneanLauncher --self-test "${CMAKE_CURRENT_BINARY_DIR}/launcher-ui-check/$<CONFIG>")
  set_tests_properties(LauncherTests LauncherUiTests PROPERTIES TIMEOUT 45)
  add_executable(ObjImportTests tests/ObjImportTests.cpp)
  target_link_libraries(ObjImportTests PRIVATE ObjImport MediterraneanClient)
  target_compile_definitions(ObjImportTests PRIVATE RPG_BLADE_SOURCE="${blade_source}")
  add_test(NAME ObjImportTests COMMAND ObjImportTests)
  add_test(NAME MeshAssetCompilerTests COMMAND ${CMAKE_COMMAND}
    "-DASSET_COMPILER=$<TARGET_FILE:MeshAssetCompiler>"
    "-DASSET_SOURCE=${blade_source}"
    "-DASSET_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/asset-compiler-check/$<CONFIG>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/MeshAssetCompilerTests.cmake")
  add_executable(HandSkinningTests tests/HandSkinningTests.cpp)
  target_link_libraries(HandSkinningTests PRIVATE MediterraneanClient)
  add_test(NAME HandSkinningTests COMMAND HandSkinningTests)
  add_executable(AttachmentLodTests tests/AttachmentLodTests.cpp)
  target_link_libraries(AttachmentLodTests PRIVATE MediterraneanClient)
  add_test(NAME AttachmentLodTests COMMAND AttachmentLodTests)
  add_executable(HandTests tests/HandTests.cpp)
  target_link_libraries(HandTests PRIVATE MediterraneanClient)
  add_test(NAME HandTests COMMAND HandTests)
  add_executable(FaceTests tests/FaceTests.cpp)
  target_link_libraries(FaceTests PRIVATE MediterraneanClient)
  target_compile_definitions(FaceTests PRIVATE RPG_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  add_test(NAME FaceTests COMMAND FaceTests)
  add_executable(SkinningTests tests/SkinningTests.cpp)
  target_link_libraries(SkinningTests PRIVATE MediterraneanClient)
  add_test(NAME SkinningTests COMMAND SkinningTests)
  add_executable(PlayerBodyTests tests/PlayerBodyTests.cpp)
  add_executable(FemaleCharacterTests tests/FemaleCharacterTests.cpp)
  target_link_libraries(FemaleCharacterTests PRIVATE MediterraneanClient)
  add_test(NAME FemaleCharacterTests COMMAND FemaleCharacterTests)
  add_executable(OldStyleArtTests tests/OldStyleArtTests.cpp)
  target_link_libraries(OldStyleArtTests PRIVATE MediterraneanClient)
  add_test(NAME OldStyleArtTests COMMAND OldStyleArtTests)
  target_link_libraries(PlayerBodyTests PRIVATE MediterraneanClient)
  add_test(NAME PlayerBodyTests COMMAND PlayerBodyTests)
  add_executable(AudioTests tests/AudioTests.cpp tests/AcousticsTests.cpp)
  target_link_libraries(AudioTests PRIVATE MediterraneanClient)
  add_test(NAME AudioTests COMMAND AudioTests)
  add_executable(AudioFrameTests tests/AudioFrameTests.cpp)
  target_link_libraries(AudioFrameTests PRIVATE MediterraneanClient)
  add_test(NAME AudioFrameTests COMMAND AudioFrameTests)
  set_tests_properties(AudioFrameTests PROPERTIES TIMEOUT 90)
  add_executable(HudPublicationTests tests/HudPublicationTests.cpp)
  target_link_libraries(HudPublicationTests PRIVATE MediterraneanClient)
  add_test(NAME HudPublicationTests COMMAND HudPublicationTests)
  set_tests_properties(HudPublicationTests PROPERTIES TIMEOUT 120)
  add_executable(RecordedAudioTests tests/RecordedAudioTests.cpp)
  target_link_libraries(RecordedAudioTests PRIVATE MediterraneanClient)
  add_test(NAME RecordedAudioTests COMMAND RecordedAudioTests)
  add_executable(CreatureMotionTests tests/CreatureMotionTests.cpp)
  target_link_libraries(CreatureMotionTests PRIVATE MediterraneanClient)
  add_test(NAME CreatureMotionTests COMMAND CreatureMotionTests)
  set_tests_properties(CreatureMotionTests PROPERTIES TIMEOUT 60)
  add_executable(FootPlacementTests tests/FootPlacementTests.cpp)
  target_link_libraries(FootPlacementTests PRIVATE MediterraneanClient)
  add_test(NAME FootPlacementTests COMMAND FootPlacementTests)
  add_executable(CombatEffectsTests tests/CombatEffectsTests.cpp)
  add_executable(ParticlePhysicsTests tests/ParticlePhysicsTests.cpp)
  target_include_directories(ParticlePhysicsTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME ParticlePhysicsTests COMMAND ParticlePhysicsTests)
  add_executable(PressureEffectsTests tests/PressureEffectsTests.cpp)
  target_link_libraries(PressureEffectsTests PRIVATE MediterraneanClient)
  add_test(NAME PressureEffectsTests COMMAND PressureEffectsTests)
  add_executable(ImpactParticlesTests tests/ImpactParticlesTests.cpp)
  target_link_libraries(ImpactParticlesTests PRIVATE MediterraneanClient)
  add_test(NAME ImpactParticlesTests COMMAND ImpactParticlesTests)
  target_link_libraries(CombatEffectsTests PRIVATE MediterraneanClient)
  add_test(NAME CombatEffectsTests COMMAND CombatEffectsTests)
  add_executable(ClassEffectsTests tests/ClassEffectsTests.cpp)
  target_link_libraries(ClassEffectsTests PRIVATE MediterraneanClient)
  add_test(NAME ClassEffectsTests COMMAND ClassEffectsTests)
  add_executable(SpellChainsTests tests/SpellChainsTests.cpp)
  target_link_libraries(SpellChainsTests PRIVATE MediterraneanClient)
  add_test(NAME SpellChainsTests COMMAND SpellChainsTests)
  set_tests_properties(SpellChainsTests PROPERTIES TIMEOUT 90)
  add_executable(VfxMaterialsTests tests/VfxMaterialsTests.cpp)
  target_link_libraries(VfxMaterialsTests PRIVATE MediterraneanClient)
  add_test(NAME VfxMaterialsTests COMMAND VfxMaterialsTests vfx-material-review --materials)
  add_test(NAME VfxMartialWorldTests COMMAND VfxMaterialsTests vfx-martial-review --martial-world)
  add_test(NAME VfxCasterWorldTests COMMAND VfxMaterialsTests vfx-caster-review --caster-world)
  add_test(NAME PriestEffectsTests COMMAND VfxMaterialsTests priest-effect-review --priest-contacts)
  set_tests_properties(VfxMaterialsTests VfxMartialWorldTests VfxCasterWorldTests PriestEffectsTests PROPERTIES TIMEOUT 120)
  add_executable(SpellVolumeTests tests/SpellVolumeTests.cpp)
  target_link_libraries(SpellVolumeTests PRIVATE MediterraneanClient)
  add_test(NAME SpellVolumeTests COMMAND SpellVolumeTests)
  set_tests_properties(SpellVolumeTests PROPERTIES TIMEOUT 120)
  add_executable(ConvoyPlay WIN32 EXCLUDE_FROM_ALL tools/ConvoyPlay.cpp)
  target_link_libraries(ConvoyPlay PRIVATE MediterraneanClient LaunchSupport)
  add_executable(SpellMotionReview tools/SpellMotionReview.cpp)
  add_executable(TrailerCapture tools/TrailerCapture.cpp)
  add_executable(BellsTrailer EXCLUDE_FROM_ALL tools/BellsTrailer.cpp)
  target_link_libraries(BellsTrailer PRIVATE MediterraneanClient mfplat mfreadwrite mfuuid d3dcompiler)
  target_link_libraries(TrailerCapture PRIVATE MediterraneanClient mfplat mfreadwrite mfuuid)
  target_link_libraries(SpellMotionReview PRIVATE MediterraneanClient mfplat mfreadwrite mfuuid)
  add_executable(MovingCombatTests tests/MovingCombatTests.cpp)
  target_link_libraries(MovingCombatTests PRIVATE MediterraneanClient)
  add_test(NAME MovingCombatTests COMMAND MovingCombatTests)
  set_tests_properties(MovingCombatTests PROPERTIES TIMEOUT 120)
  add_executable(SustainedEffectsTests tests/SustainedEffectsTests.cpp)
  target_link_libraries(SustainedEffectsTests PRIVATE MediterraneanClient)
  add_test(NAME SustainedEffectsTests COMMAND SustainedEffectsTests)
  set_tests_properties(SustainedEffectsTests PROPERTIES TIMEOUT 120)
  add_executable(CombatReleaseTests tests/CombatReleaseTests.cpp)
  add_executable(SignaturePresentationTests tests/SignaturePresentationTests.cpp)
  target_link_libraries(SignaturePresentationTests PRIVATE MediterraneanClient)
  add_test(NAME SignaturePresentationTests COMMAND SignaturePresentationTests --materials)
  add_test(NAME SignatureMartialWorldTests COMMAND SignaturePresentationTests --martial-world)
  add_test(NAME SignatureCasterWorldTests COMMAND SignaturePresentationTests --caster-world)
  # Keep the complete 1 ms pose audit and every native/world assertion.
  # Bounded material, world and pose groups avoid one combined Debug timeout.
  foreach(style RANGE 0 3)
    add_test(NAME SignatureMotion${style}Tests COMMAND SignaturePresentationTests --motion-${style})
    set_tests_properties(SignatureMotion${style}Tests PROPERTIES TIMEOUT 180)
  endforeach()
  set_tests_properties(SignaturePresentationTests SignatureMartialWorldTests SignatureCasterWorldTests PROPERTIES TIMEOUT 180)
  target_link_libraries(CombatReleaseTests PRIVATE MediterraneanClient)
  add_test(NAME CombatReleaseTests COMMAND CombatReleaseTests)
  set_tests_properties(CombatReleaseTests PROPERTIES TIMEOUT 120)
  add_executable(CastingEffectsTests tests/CastingEffectsTests.cpp)
  target_link_libraries(CastingEffectsTests PRIVATE MediterraneanClient)
  add_test(NAME CastingEffectsTests COMMAND CastingEffectsTests)
  set_tests_properties(CastingEffectsTests PROPERTIES TIMEOUT 120)
  add_executable(ClassDisciplineTests tests/ClassDisciplineTests.cpp)
  target_link_libraries(ClassDisciplineTests PRIVATE MediterraneanClient)
  add_test(NAME ClassDisciplineTests COMMAND ClassDisciplineTests)
  set_tests_properties(ClassDisciplineTests PROPERTIES TIMEOUT 120)
  add_executable(FrontierExpansionTests tests/FrontierExpansionTests.cpp)
  target_link_libraries(FrontierExpansionTests PRIVATE MediterraneanClient)
  target_compile_definitions(FrontierExpansionTests PRIVATE RPG_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  add_test(NAME FrontierExpansionTests COMMAND FrontierExpansionTests)
  set_tests_properties(FrontierExpansionTests PROPERTIES TIMEOUT 90)
  add_executable(AnimationTests tests/AnimationTests.cpp)
  add_executable(AuthoredLocomotionTests tests/AuthoredLocomotionTests.cpp)
  target_link_libraries(AuthoredLocomotionTests PRIVATE MediterraneanClient)
  add_test(NAME AuthoredLocomotionTests COMMAND AuthoredLocomotionTests --motion-only)
  # Keep the 98 gait and 84 + 84 weapon frames, with independent GPU diagnostics.
  # The combined --capture-only command is still available for manual review.
  add_test(NAME AuthoredLocomotionCaptureTests COMMAND AuthoredLocomotionTests --capture-gait)
  add_test(NAME AuthoredSwordCaptureTests COMMAND AuthoredLocomotionTests --capture-sword)
  add_test(NAME AuthoredStaffCaptureTests COMMAND AuthoredLocomotionTests --capture-staff)
  set_tests_properties(AuthoredLocomotionCaptureTests AuthoredSwordCaptureTests AuthoredStaffCaptureTests
    PROPERTIES RUN_SERIAL TRUE TIMEOUT "$<IF:$<CONFIG:Debug>,180,60>")
  set_tests_properties(AuthoredLocomotionTests PROPERTIES TIMEOUT "$<IF:$<CONFIG:Debug>,180,60>")
  target_link_libraries(AnimationTests PRIVATE MediterraneanClient)
  add_test(NAME AnimationTests COMMAND AnimationTests)
  add_executable(ShadowTests tests/ShadowTests.cpp)
  target_link_libraries(ShadowTests PRIVATE MediterraneanClient)
  add_test(NAME ShadowTests COMMAND ShadowTests)
  add_executable(MotionTests tests/MotionTests.cpp)
  target_link_libraries(MotionTests PRIVATE MediterraneanClient)
  add_test(NAME MotionTests COMMAND MotionTests)
  add_executable(CameraControlsTests tests/CameraControlsTests.cpp)
  target_link_libraries(CameraControlsTests PRIVATE MediterraneanClient)
  add_test(NAME CameraControlsTests COMMAND CameraControlsTests)
  add_executable(InterfaceTests tests/InterfaceTests.cpp)
  target_link_libraries(InterfaceTests PRIVATE MediterraneanClient)
  target_compile_definitions(InterfaceTests PRIVATE RPG_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  add_test(NAME InterfaceTests COMMAND InterfaceTests)
  add_executable(CombatHudTests tests/CombatHudTests.cpp)
  target_link_libraries(CombatHudTests PRIVATE MediterraneanClient)
  add_test(NAME CombatHudTests COMMAND CombatHudTests combat-hud-review --controls)
  add_test(NAME CombatHudWorldTests COMMAND CombatHudTests combat-hud-world-review --world)
  set_tests_properties(CombatHudTests CombatHudWorldTests PROPERTIES TIMEOUT 60)
  add_executable(GeometryTests tests/GeometryTests.cpp engine/CreatorArt.cpp engine/FemaleArt.cpp engine/ClassArt.cpp engine/Geometry.cpp engine/Skinning.cpp engine/PlayerBody.cpp engine/HandSkinning.cpp game/CharacterPose.cpp game/HandPose.cpp engine/PlayerClips.cpp engine/HeroMotion.cpp ${collection_rc})
  target_include_directories(GeometryTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_include_directories(GeometryTests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
  add_dependencies(GeometryTests EmbeddedMeshes)
  target_compile_definitions(GeometryTests PRIVATE NOMINMAX)
  add_test(NAME GeometryTests COMMAND GeometryTests)
  add_executable(SimulationTests tests/SimulationTests.cpp)
  target_link_libraries(SimulationTests PRIVATE MediterraneanSimulation)
  add_test(NAME SimulationTests COMMAND SimulationTests)
  add_executable(NavigationTests tests/NavigationTests.cpp)
  target_link_libraries(NavigationTests PRIVATE MediterraneanSimulation)
  add_test(NAME NavigationTests COMMAND NavigationTests)
  add_executable(RunesTests tests/RunesTests.cpp)
  target_link_libraries(RunesTests PRIVATE MediterraneanSimulation)
  add_test(NAME RunesTests COMMAND RunesTests)
  add_executable(IronBellTests tests/IronBellTests.cpp)
  target_link_libraries(IronBellTests PRIVATE MediterraneanSimulation)
  add_test(NAME IronBellTests COMMAND IronBellTests)
  add_executable(ForgeTests tests/ForgeTests.cpp)
  target_link_libraries(ForgeTests PRIVATE MediterraneanSimulation)
  add_test(NAME ForgeTests COMMAND ForgeTests)
  add_executable(InventoryTests tests/InventoryTests.cpp)
  add_executable(AreaLootTests tests/AreaLootTests.cpp)
  target_link_libraries(AreaLootTests PRIVATE MediterraneanClient)
  add_test(NAME AreaLootTests COMMAND AreaLootTests)

  add_executable(QuestTrackingTests tests/QuestTrackingTests.cpp)
  target_link_libraries(QuestTrackingTests PRIVATE MediterraneanClient)
  add_test(NAME QuestTrackingTests COMMAND QuestTrackingTests)
  target_link_libraries(InventoryTests PRIVATE MediterraneanSimulation)
  add_test(NAME InventoryTests COMMAND InventoryTests)
  add_executable(TargetDashTests tests/TargetDashTests.cpp)
  target_link_libraries(TargetDashTests PRIVATE MediterraneanSimulation)
  add_test(NAME TargetDashTests COMMAND TargetDashTests)
  add_executable(CombatTests tests/CombatTests.cpp)
  add_executable(AfterBellTests tests/AfterBellTests.cpp)
  target_link_libraries(AfterBellTests PRIVATE MediterraneanSimulation)
  add_test(NAME AfterBellTests COMMAND AfterBellTests)
  add_executable(LighthouseTests tests/LighthouseTests.cpp)
  target_link_libraries(LighthouseTests PRIVATE MediterraneanSimulation)
  add_test(NAME LighthouseTests COMMAND LighthouseTests)
  add_executable(TideLedgerTests tests/TideLedgerTests.cpp game/ProfileStorage.cpp)
  target_compile_definitions(TideLedgerTests PRIVATE UNICODE _UNICODE NOMINMAX)
  target_link_libraries(TideLedgerTests PRIVATE MediterraneanSimulation)
  add_test(NAME TideLedgerTests COMMAND TideLedgerTests)

  add_executable(SaltCuttersTests tests/SaltCuttersTests.cpp game/ProfileStorage.cpp)
  target_compile_definitions(SaltCuttersTests PRIVATE UNICODE _UNICODE NOMINMAX)
  target_link_libraries(SaltCuttersTests PRIVATE MediterraneanSimulation)
  add_test(NAME SaltCuttersTests COMMAND SaltCuttersTests)

  add_executable(AnchorageTests tests/AnchorageTests.cpp)
  target_link_libraries(AnchorageTests PRIVATE MediterraneanSimulation)
  add_test(NAME AnchorageTests COMMAND AnchorageTests)
  add_executable(TollhouseTests tests/TollhouseTests.cpp)
  target_link_libraries(TollhouseTests PRIVATE MediterraneanSimulation)
  add_test(NAME TollhouseTests COMMAND TollhouseTests)
  add_executable(SaltMillTests tests/SaltMillTests.cpp)
  target_link_libraries(SaltMillTests PRIVATE MediterraneanSimulation)
  add_test(NAME SaltMillTests COMMAND SaltMillTests)
  add_executable(DrownedQuayTests tests/DrownedQuayTests.cpp)
  target_link_libraries(DrownedQuayTests PRIVATE MediterraneanSimulation)
  add_test(NAME DrownedQuayTests COMMAND DrownedQuayTests)
  add_executable(FeverWardTests tests/FeverWardTests.cpp)
  target_link_libraries(FeverWardTests PRIVATE MediterraneanSimulation)
  add_test(NAME FeverWardTests COMMAND FeverWardTests)
  add_executable(DawnTrailTests tests/DawnTrailTests.cpp)
  target_link_libraries(DawnTrailTests PRIVATE MediterraneanSimulation)
  add_test(NAME DawnTrailTests COMMAND DawnTrailTests)
  add_executable(LastVigilTests tests/LastVigilTests.cpp)
  target_link_libraries(LastVigilTests PRIVATE MediterraneanSimulation)
  add_test(NAME LastVigilTests COMMAND LastVigilTests)
  add_executable(VillageDefenceTests tests/VillageDefenceTests.cpp)
  target_link_libraries(VillageDefenceTests PRIVATE MediterraneanSimulation)
  add_test(NAME VillageDefenceTests COMMAND VillageDefenceTests)
  add_executable(BrokenSealTests tests/BrokenSealTests.cpp)
  target_link_libraries(BrokenSealTests PRIVATE MediterraneanSimulation)
  add_test(NAME BrokenSealTests COMMAND BrokenSealTests)
  add_executable(NightCrossingTests tests/NightCrossingTests.cpp)
  target_link_libraries(NightCrossingTests PRIVATE MediterraneanSimulation)
  add_test(NAME NightCrossingTests COMMAND NightCrossingTests)
  add_executable(ReliefConvoyTests tests/ReliefConvoyTests.cpp)
  target_link_libraries(ReliefConvoyTests PRIVATE MediterraneanSimulation)
  add_test(NAME ReliefConvoyTests COMMAND ReliefConvoyTests)
  add_executable(NorthRoadTests tests/NorthRoadTests.cpp)
  target_link_libraries(NorthRoadTests PRIVATE MediterraneanSimulation)
  add_test(NAME NorthRoadTests COMMAND NorthRoadTests)
  add_executable(WatchPatrolTests tests/WatchPatrolTests.cpp)
  target_link_libraries(WatchPatrolTests PRIVATE MediterraneanSimulation)
  add_test(NAME WatchPatrolTests COMMAND WatchPatrolTests)
  add_executable(EnemyTacticsTests tests/EnemyTacticsTests.cpp)
  add_executable(EnemyTacticsReview tools/EnemyTacticsReview.cpp)
  target_link_libraries(EnemyTacticsReview PRIVATE MediterraneanClient)
  target_link_libraries(EnemyTacticsTests PRIVATE MediterraneanSimulation)
  add_test(NAME EnemyTacticsTests COMMAND EnemyTacticsTests)
  add_executable(ClassCombatTests tests/ClassCombatTests.cpp)
  target_link_libraries(ClassCombatTests PRIVATE MediterraneanSimulation)
  add_test(NAME ClassCombatTests COMMAND ClassCombatTests)
  add_executable(PriestCombatTests tests/PriestCombatTests.cpp)
  target_link_libraries(PriestCombatTests PRIVATE MediterraneanSimulation)
  add_test(NAME PriestCombatTests COMMAND PriestCombatTests)
  target_link_libraries(CombatTests PRIVATE MediterraneanSimulation)
  add_test(NAME CombatTests COMMAND CombatTests)
  add_executable(AttackTimelineTests tests/AttackTimelineTests.cpp)
  target_link_libraries(AttackTimelineTests PRIVATE MediterraneanSimulation)
  add_test(NAME AttackTimelineTests COMMAND AttackTimelineTests)
  add_executable(TalentTests tests/TalentTests.cpp)
  target_link_libraries(TalentTests PRIVATE MediterraneanSimulation)
  add_test(NAME TalentTests COMMAND TalentTests)
  add_executable(LoadoutTests tests/LoadoutTests.cpp)
  target_link_libraries(LoadoutTests PRIVATE MediterraneanSimulation)
  add_test(NAME LoadoutTests COMMAND LoadoutTests)
  add_executable(QuestDialogueTests tests/QuestDialogueTests.cpp)
  add_executable(HighlandsTests tests/HighlandsTests.cpp)
  add_executable(LocationTests tests/LocationTests.cpp)
  target_link_libraries(LocationTests PRIVATE MediterraneanClient)
  add_test(NAME LocationTests COMMAND LocationTests)
  add_executable(PopulationTests tests/PopulationTests.cpp)
  target_link_libraries(PopulationTests PRIVATE MediterraneanClient)
  add_test(NAME PopulationTests COMMAND PopulationTests)
  add_executable(SouthernTests tests/SouthernTests.cpp)
  add_executable(RouteGuidanceTests tests/RouteGuidanceTests.cpp)
  target_link_libraries(RouteGuidanceTests PRIVATE MediterraneanSimulation)
  add_test(NAME RouteGuidanceTests COMMAND RouteGuidanceTests)
  target_link_libraries(SouthernTests PRIVATE MediterraneanClient)
  add_test(NAME SouthernTests COMMAND SouthernTests)
  target_link_libraries(HighlandsTests PRIVATE MediterraneanClient)
  add_test(NAME HighlandsTests COMMAND HighlandsTests)
  add_executable(ClassArtDecoderTests tests/ClassArtDecoderTests.cpp)
  target_link_libraries(ClassArtDecoderTests PRIVATE MediterraneanClient)
  add_test(NAME ClassArtDecoderTests COMMAND ClassArtDecoderTests)
  target_link_libraries(QuestDialogueTests PRIVATE MediterraneanSimulation)
  add_test(NAME QuestDialogueTests COMMAND QuestDialogueTests)
  add_test(NAME QuestTextTests COMMAND ${CMAKE_COMMAND}
    "-DQUEST_TEST_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/quest-text-check"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/QuestTextTests.cmake")
  add_executable(ProgressionTests tests/ProgressionTests.cpp)
  target_link_libraries(ProgressionTests PRIVATE MediterraneanSimulation)
  add_test(NAME ProgressionTests COMMAND ProgressionTests)
  add_executable(TrainingTests tests/TrainingTests.cpp)
  target_link_libraries(TrainingTests PRIVATE MediterraneanSimulation)
  add_test(NAME TrainingTests COMMAND TrainingTests)
  add_executable(TradeTests tests/TradeTests.cpp)
  target_link_libraries(TradeTests PRIVATE MediterraneanSimulation)
  add_test(NAME TradeTests COMMAND TradeTests)
endif()
