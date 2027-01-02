#pragma once
#include "engine/TexturePreparation.h"
#include "game/HudPortrait.h"
#include <d3d11.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include "engine/GpuTimer.h"
#include "engine/WorldTiming.h"
#include "engine/GpuFrameQueue.h"
#include "engine/Geometry.h"
#include "engine/Skinning.h"
#include "engine/HandSkinning.h"
#include "engine/FontAtlas.h"
#include "engine/StaticScene.h"
#include "engine/TransientLights.h"
#include "engine/ShaderData.h"
#include "engine/RenderBindings.h"
#include <array>
#include <algorithm>
#include <functional>
namespace rpg {struct Appearance;}
class Renderer {
public:
  ~Renderer();
  bool GpuQueueAvailable() const {return gpuQueue_.Available();}
  double GpuQueueWaitMilliseconds() const {return gpuQueue_.WaitMilliseconds();}
  // All three visibility passes share a single upload. Larger pan shots
  // grow the buffer on demand, with a hard bound on retained storage.
  static constexpr unsigned initialWorldInstances=8192,maxWorldInstances=32768;
  unsigned WorldInstanceCapacity()const{return instanceCapacity_;}
  // Optional immutable preview mesh replaces all three body LODs for this
  // renderer only. Read synchronously; no borrowed pointer survives this call.
  bool Initialize(HWND window, int width, int height,const visual::BodyGeometry* previewBody=nullptr,
    const std::function<bool()>& keepLoading={},bool driverDefault=false);
  const resources::TexturePreparationStats& TextureLoadingStats()const{return textureLoadingStats_;}
  bool Resize(int width, int height);
  enum class FrameCapacity {Ready,Deferred,Failed};
  // Idle-owner admission only. A wait may yield to messages; pump/revalidate
  // lifecycle before sampling input. BeginFrame retains its blocking fallback.
  FrameCapacity PollFrameCapacity();
  FrameCapacity WaitFrameCapacity();
  bool BeginFrame();
  bool EndFrame(bool vsync = true);
  // Keep the loading screen on the front buffer until the first complete
  // world image is ready. The caller pumps messages before presenting it.
  enum class EntryImage { None, Submitted, Ready };
  EntryImage WorldEntryImage() const {return entryImage_;}
  bool SubmitWorldEntry();
  FrameCapacity WaitForWorldEntry();
  bool PresentWorldEntry();
  bool FrameActive() const { return ready_ && frameActive_ && !frameFailed_; }
  HRESULT FailureCode() const { return failureCode_; }
  HRESULT DeviceRemovedReason() const { return removedReason_; }
  const RenderBindings::Statistics& BindingStats() const {return bindings_.Stats();}
  void SetSpecializedSurfaces(bool enabled) {specializedSurfaces_=enabled;}
  void SetRigidShadersEnabled(bool enabled) {rigidShaders_=enabled;}
  // Legacy footprint for same-device comparisons on identical frames.
  void SetProvinceCloudLight(bool enabled) {
    if(provinceLight_!=enabled){provinceLight_=enabled;cloudLightPhase_=-1;}
  }
  void SetShadowVisibilityEnabled(bool enabled) {shadowVisibility_=enabled;}
  void MeasureGpuPasses(bool enable){measureGpuPasses_=enable;}
  diagnostics::WorldTiming& WorldTiming() {return worldTiming_;}
  double GpuMilliseconds() const { return gpuTimer_.Milliseconds(); }
  std::uint64_t GpuSamples() const { return gpuTimer_.Samples(); }
  std::uint64_t GpuFrame() const { return gpuTimer_.Frame(); }
  const std::array<GpuObservation,4>& GpuReady() const { return gpuTimer_.Ready(); }
  std::size_t GpuReadyCount() const { return gpuTimer_.ReadyCount(); }
  std::string AdapterDiagnostics() const;
  std::string MemoryDiagnostics() const;
  UINT Triangles() const { return triangles_; }
  std::size_t MeshBytes() const { return meshBytes_; }
  std::size_t MaterialBytes() const { return materialBytes_+terrainBytes_; }
  void SetCamera(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& target);
  // Optional world-camera sight lines. xyz is the centre of a subject
  // and w the radius in metres. SetCamera clears both for other views.
  void SetCanopySubjects(DirectX::XMFLOAT4 player,DirectX::XMFLOAT4 opponent={}) {
    canopyPlayer_=player;canopyOpponent_=opponent;
  }
  void SetShadowFocus(const DirectX::XMFLOAT3& focus);
  void SetAtmosphereTime(double seconds);
  void SetSearchBeam(unsigned index,DirectX::XMFLOAT3 origin,float radius,float yaw,float halfArc,float alert);
  void SetNight(float weight){night_=std::clamp(weight,0.f,1.f);}
  void AddCombatLight(DirectX::XMFLOAT3 position,float radius,DirectX::XMFLOAT3 color,float power){combatLights_.Add(position,radius,color,power,eye_);}
  unsigned CombatLightCount() const {return combatLights_.Count();}
  void SetCombatLightingEnabled(bool value){combatLightingEnabled_=value;}
  // Compare the shared field with the original per-vertex integration.
  void SetCloudLightFieldEnabled(bool enabled) { cloudLightFieldEnabled_=enabled; }
  unsigned CloudLightUpdates() const { return cloudLightUpdates_; }
  struct ShadowCacheStatistics {
    unsigned hits=0,rebuilds=0,keyUpdates=0,skippedUploads=0;
    unsigned replayHits=0,reusedViews=0,filteredRecords=0;
    double prepareMs=0;
    std::uint64_t avoidedTriangles=0,culledTriangles=0;
    std::uint64_t culledColorTriangles=0,detailOnlyTriangles=0;
  };
  const ShadowCacheStatistics& ShadowCacheStats()const{return shadowCacheStats_;}
  struct StageDrawStatistics {unsigned shadow=0,color=0,strands=0;};
  const StageDrawStatistics& StageDraws()const{return stageDraws_;}
  std::size_t ShadowCacheKeyBytes()const{return staticShadowKeys_.capacity()*sizeof(ShadowKey);}
  void SetStaticShadowCacheEnabled(bool enabled){staticShadowCacheEnabled_=enabled;}
  void SetSceneryFilteringEnabled(bool enabled){sceneryFiltering_=enabled;}
  void MeasureWorldPreparation(bool enabled){measureWorldPreparation_=enabled;}
  std::size_t SceneryVisibilityBytes()const{return sceneryMasks_.capacity();}
  bool Project(const DirectX::XMFLOAT3& world, DirectX::XMFLOAT2& screen,float* depth=nullptr) const;
  void DrawTidalBasin(const DirectX::XMFLOAT3& centre,float radiusX,float radiusZ);
  void DrawMarkerBox(const DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& scale,
    const DirectX::XMFLOAT4& color, float yaw = 0);
  void DrawMesh(visual::Mesh mesh,const DirectX::XMFLOAT3& position,const DirectX::XMFLOAT3& scale,
    const DirectX::XMFLOAT4& color,visual::Material material,float yaw = 0,float pitch = 0,
    visual::ShadowMode shadow = visual::ShadowMode::Cast,float roll = 0,unsigned maxDetail=2);
  void DrawCloak(const DirectX::XMFLOAT3& shoulder,float yaw,float pitch,float roll,float side,float back,bool guard=false,
                 const DirectX::XMFLOAT4& tint={1,1,1,1},const DirectX::XMFLOAT4& profile={},const DirectX::XMFLOAT3& ripple={},
                 float chestTurn=0,atlas::Cut cut=atlas::Cut::Count,bool quiver=false);
  void DrawBow(visual::Mesh mesh,const DirectX::XMMATRIX& transform,float draw,float arrow,float pull=-1,DirectX::XMFLOAT2 nockShift={});
  void DrawCoatPanel(visual::Mesh mesh,DirectX::XMFLOAT3 hem,DirectX::XMFLOAT3 waist,DirectX::XMFLOAT3 knee,
    float width,float depth,DirectX::XMFLOAT3 facing,const DirectX::XMFLOAT4& paint={1,1,1,1});
  void DrawHead(const DirectX::XMMATRIX& transform,const DirectX::XMFLOAT4& color,float blink,float expression,
    visual::Mesh mesh=visual::Mesh::Head,const rpg::Appearance* appearance=nullptr);
  // Player cornea/iris share one globe, so gaze and eyelid occlusion agree.
  void DrawEye(const DirectX::XMMATRIX& transform,const DirectX::XMFLOAT3& iris,DirectX::XMFLOAT2 gaze,int pattern=0,int pupil=50);
  void DrawFacialHair(visual::Mesh mesh,const DirectX::XMMATRIX& transform,const DirectX::XMFLOAT4& tint,float expression=0);
  enum class HairFit : unsigned { Free=1,Hood,Steel,OpenHelm };
  void DrawHair(visual::Mesh mesh,const DirectX::XMMATRIX& transform,const DirectX::XMFLOAT4& tint,
                float length,DirectX::XMFLOAT3 mid,DirectX::XMFLOAT3 tip,HairFit fit=HairFit::Free);
  void DrawAtlasPiece(atlas::Cut cut,atlas::Piece piece,unsigned body,const DirectX::XMMATRIX& transform,
                      const DirectX::XMFLOAT4& paint);
  void DrawMeshTransformed(visual::Mesh mesh,const DirectX::XMMATRIX& transform,
    const DirectX::XMFLOAT4& color,visual::Material material,visual::ShadowMode shadow=visual::ShadowMode::Cast,unsigned maxDetail=2) {
    Queue(mesh,transform,color,material,shadow,maxDetail);
  }
  unsigned DrawBody(DirectX::XMFLOAT3 position,float yaw,const visual::BodyPalette& palette,std::uint64_t actor=0,visual::BodyModel model=visual::BodyModel::Male,bool player=false);
  void DrawGarment(visual::Mesh mesh,unsigned body,const DirectX::XMMATRIX& transform,
    const DirectX::XMFLOAT4& paint,float side,float back,float hem);
  void DrawBoot(unsigned side,unsigned body,const DirectX::XMMATRIX& transform,const DirectX::XMFLOAT4& color,float flex=0);
  void AddSoleContacts(const std::array<DirectX::XMFLOAT3,4>& points) {
    if(!portrait_)soleContacts_.Add(eye_,points);
  }
  void DrawHand(const DirectX::XMMATRIX& transform,const visual::HandPalette& palette,bool mirrored,
    const DirectX::XMFLOAT4& color,visual::Material material);
  // Only mesh draws belong inside this scope; flushes/portraits begin outside.
  class AttachmentScope {
    friend class Renderer;
    Renderer& renderer_; std::uint8_t previous_;
    AttachmentScope(Renderer& renderer,unsigned body):renderer_(renderer),previous_(renderer.attachmentBody_) {
      renderer_.attachmentBody_=body<renderer.bodyCount_?std::uint8_t(body):255;
    }
  public:
    AttachmentScope(const AttachmentScope&)=delete;
    ~AttachmentScope() { renderer_.attachmentBody_=previous_; }
  };
  [[nodiscard]] AttachmentScope AttachToBody(unsigned body) { return {*this,body}; }
  // Uniform visual stature about the actor root. RAII also covers all nested
  // equipment/eyes/hands; UI and subsequent actors cannot inherit this scale.
  class ModelScaleScope {
    Renderer& renderer_;DirectX::XMFLOAT4X4 previous_;
  public:
    ModelScaleScope(Renderer& r,DirectX::XMFLOAT3 root,float scale):renderer_(r),previous_(r.modelTransform_) {
      using namespace DirectX;
      if(scale!=1.f)XMStoreFloat4x4(&r.modelTransform_,XMMatrixTranslation(-root.x,-root.y,-root.z)*
        XMMatrixScaling(scale,scale,scale)*XMMatrixTranslation(root.x,root.y,root.z)*XMLoadFloat4x4(&previous_));
    }
    ModelScaleScope(const ModelScaleScope&)=delete;
    ~ModelScaleScope(){renderer_.modelTransform_=previous_;}
  };
  [[nodiscard]] ModelScaleScope ScaleModel(DirectX::XMFLOAT3 root,float scale){return {*this,root,scale};}
  class ElevationScope {
    Renderer& renderer_;float previous_;
  public:
    ElevationScope(Renderer& r,float h):renderer_(r),previous_(r.elevation_) {r.elevation_+=h;}
    ElevationScope(const ElevationScope&)=delete;
    ~ElevationScope(){renderer_.elevation_=previous_;}
  };
  [[nodiscard]] ElevationScope Elevate(float h) {return {*this,h};}
  void SetAttachmentLodEnabled(bool enabled) { attachmentLodEnabled_=enabled; }
  // detail=3 chooses a camera-dependent LOD; 0..2 force a review level.
  void DrawRollingCart(const DirectX::XMFLOAT3& position,float yaw,float pitch,float roll,float scale,float travel);
  void DrawAuthoredAsset(authored::Asset asset,const DirectX::XMFLOAT3& position,
    const DirectX::XMFLOAT3& scale={1,1,1},float yaw=0,unsigned detail=3,float pitch=0,float roll=0);
  // The returned palette can also drive a fitted garment on this actor.
  // maxBodies means no animated instance was submitted.
  unsigned DrawAnimatedAsset(authored::Asset asset,const DirectX::XMFLOAT3& position,float yaw,
    float time,float gait=0,float attack=0,float travel=0,unsigned detail=3,
    const DirectX::XMFLOAT4& tint={1,1,1,1},authored::Gesture gesture={},atlas::Frontier model=atlas::Frontier::Count);
  // Remapped/omitted queued world attachments, excluding portraits.
  const std::array<unsigned,2>& AttachmentLodCounts() const { return attachmentLodCounts_; }
  const std::array<unsigned,2>& LastAttachmentLodCounts() const { return lastAttachmentLodCounts_; }
  // Diagnostics can compare against full detail without changing game state.
  void SetBodyLodEnabled(bool enabled) { bodyLodEnabled_=enabled; bodyLodHistory_.Reset(); }
  const std::array<unsigned,visual::bodyLodCount>& BodyLodCounts() const { return bodyLodCounts_; }
  const std::array<unsigned,visual::bodyLodCount>& LastBodyLodCounts() const { return lastBodyLodCounts_; }
  void DrawSegment(const DirectX::XMFLOAT3& from,const DirectX::XMFLOAT3& to,float width,float depth,
    const DirectX::XMFLOAT4& color,visual::Material material);
  void DrawMeshBetween(visual::Mesh mesh,const DirectX::XMFLOAT3& from,const DirectX::XMFLOAT3& to,float width,float depth,
    const DirectX::XMFLOAT4& color,visual::Material material,DirectX::XMFLOAT3 facing={0,0,1});
  // Emit only immutable mesh draws here: no effects, portraits, HUD or flushes.
  // Invalidate the scene when its authored geometry changes.
  void DrawStaticScene(visual::StaticScene& scene,const std::function<void()>& emit);
  // Texture-free, additive world effects: depth tested, no depth writes/shadows.
  static constexpr unsigned maxEffectVertices=6144;
  void DrawEffectRibbon(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 c,DirectX::XMFLOAT3 d,
    DirectX::XMFLOAT4 color,float startAlpha=1,float endAlpha=1);
  // Continuous material coordinates across joined quads; phase is the accepted
  // effect age, never a renderer clock. Shares the bounded additive batch.
  void DrawFlameRibbon(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 c,DirectX::XMFLOAT3 d,
    float from,float to,float phase,DirectX::XMFLOAT4 color,float startAlpha=1,float endAlpha=1);
  void DrawFilamentRibbon(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 c,DirectX::XMFLOAT3 d,
    float from,float to,float phase,DirectX::XMFLOAT4 color,float startAlpha=1,float endAlpha=1);
  void DrawEffectGlow(DirectX::XMFLOAT3 center,float radius,DirectX::XMFLOAT4 color);
  void DrawGroundMark(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 c,DirectX::XMFLOAT3 d,DirectX::XMFLOAT4 color);
  void DrawEffectRing(DirectX::XMFLOAT3 center,float radius,DirectX::XMFLOAT4 color);
  void DrawEffectStreak(DirectX::XMFLOAT3 from,DirectX::XMFLOAT3 to,float width,DirectX::XMFLOAT4 color);
  void DrawPressureRibbon(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 c,DirectX::XMFLOAT3 d,
    float from,float to,float age,DirectX::XMFLOAT4 color);
  enum class EffectArt { Flame, Smoke, Dust, Ice, Arcane, Slash, Sparks, Seal };
  enum class SpellMedium { Fire, Frost, Arcane, Holy };
  // Oriented participating media, evaluated along the viewing ray rather than
  // painted onto a camera-facing image. The proxy shares the effect batch.
  void DrawSpellVolume(SpellMedium medium,DirectX::XMFLOAT3 center,DirectX::XMFLOAT3 direction,
    DirectX::XMFLOAT3 radii,float phase,DirectX::XMFLOAT4 tint,unsigned seed=0);
  unsigned SpellVolumeCount() const { return spellVolumeCount_; }
  enum class SpellField { Frost, Ember, Holy, Arcane };
  // A terrain-conforming 4x4 patch; height samples are world Y, row-major Z/X.
  void DrawSpellField(SpellField kind,DirectX::XMFLOAT2 center,float radius,float age,
    DirectX::XMFLOAT4 tint,const std::array<float,25>& heights,unsigned seed=0);
  unsigned SpellFieldCount() const { return spellFieldCount_; }
  enum class AttackTrace { Standard, Bite, Charge, Lance };
  struct AttackField {
    float reach=0,halfAngle=0,facing=0,inner=0,outer=0,progress=0;
    bool interruptible=true,threatens=false;
    float advance=0; // Position of the projected attack apex along facing.
    AttackTrace trace=AttackTrace::Standard;
    std::array<std::array<float,4>,4> cover{};
    float Extent() const { return std::max(reach,outer)+.16f; }
  };
  struct AttackSurface {
    DirectX::XMFLOAT2 origin{};
    float step=2;
    unsigned columns=0,rows=0;
    std::array<float,121> heights{};
  };
  // Exact cone/annulus union over the caller's terrain grid/diagonal. Alpha
  // blended without bloom; cells outside the footprint are never submitted.
  void DrawAttackField(DirectX::XMFLOAT2 center,const AttackField&,const AttackSurface&);
  void SetSpellGlowEnabled(bool enabled) { spellGlowEnabled_=enabled; }
  // World-only, depth-clipped air displacement. UI and danger geometry are
  // composed afterwards. Eight ellipsoids share one scissored scene-copy pass.
  void DrawPressureWave(DirectX::XMFLOAT3 center,DirectX::XMFLOAT3 radii,float facing,float age,float strength,unsigned style=0);
  void SetPressureEnabled(bool enabled){pressureEnabled_=enabled;}
  unsigned PressureWaveCount()const{return pressureSubmitted_;}
  unsigned PressurePasses()const{return pressurePasses_;}
  std::size_t PressureBytes()const{return pressureCopy_?std::size_t(width_)*height_*4:0;}
  unsigned SpellGlowPasses() const { return spellGlowPasses_; }
  std::size_t SpellGlowBytes() const { return std::size_t(glowWidth_)*glowHeight_*8*3; }
  // Half extents in metres. Cloud sprites use sorted alpha; luminous sprites
  // share the additive batch. All share the existing per-frame vertex ceiling.
  void DrawEffectSprite(EffectArt art,DirectX::XMFLOAT3 center,float width,float height,float rotation,
    DirectX::XMFLOAT4 color,bool cloud=false);
  void DrawEffectSurface(EffectArt art,DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 c,
    DirectX::XMFLOAT3 d,DirectX::XMFLOAT4 color);
  std::size_t EffectTextureBytes() const {return effectTextureBytes_;}
  unsigned EffectVertices() const { return effectVertices_+static_cast<unsigned>(effects_.size()+groundMarks_.size()+attackMarks_.size()+cloudSprites_.size()*6); }
  UINT LastDrawCalls() const { return lastDrawCalls_; }
  // Top-down BGRA8. Reuses caller storage for offline recording.
  bool CapturePixels(std::vector<std::uint8_t>& pixels);
  bool Capture(const std::wstring& path);
  bool ValidateDebugMessages();
  int Width() const { return width_; }
  int Height() const { return height_; }
  bool BeginPortrait(float x,float y,float width,float height,float closeup=0,bool effects=false,float subjectScale=1,
                     const visual::StageLighting* stage=nullptr);
  bool EndPortrait();
  bool DrawHudPortrait(float x,float y,float width,float height,float closeup,float scale,
                       const ui::PortraitIdentity& identity,const std::function<void()>& submit);
  unsigned HudPortraitHits() const {return portraitHits_;}
  UINT DrawCalls() const { return drawCalls_ + static_cast<UINT>((hud_.size()+16379)/16380) + UINT(!effects_.empty())+UINT(!cloudSprites_.empty())+UINT(!groundMarks_.empty())+UINT(!attackMarks_.empty()); }
  void DrawHudRect(float x, float y, float width, float height, const DirectX::XMFLOAT4& color);
  void DrawHudGradient(float x,float y,float width,float height,DirectX::XMFLOAT4 top,DirectX::XMFLOAT4 bottom);
  void DrawHudTriangle(DirectX::XMFLOAT2 a,DirectX::XMFLOAT2 b,DirectX::XMFLOAT2 c,const DirectX::XMFLOAT4& color);
  enum class UiArt { Frame, Hall, Icons, CombatSpells, ClassSpells, PriestSpells };
  // Artwork joins the existing HUD batch; no texture swaps or per-panel upload.
  void DrawUiArt(UiArt art,float x,float y,float width,float height,
    DirectX::XMFLOAT4 uv={0,0,1,1},DirectX::XMFLOAT4 tint={1,1,1,1});
  float TextWidth(const std::string& text,float size,bool literal=false) const;
  bool HasMapArtwork() const { return mapView_!=nullptr; }
  bool HasTerrainSurface() const { return terrainView_!=nullptr; }
  bool SetTerrainSurface(const std::vector<std::uint8_t>& pixels,unsigned size);
  bool SetMapArtwork(const std::vector<std::uint8_t>& pixels,unsigned size);
  void DrawMapArtwork(float x,float y,float width,float height);
  void DrawRoundMapArtwork(float x,float y,float width,float height);
  std::size_t InterfaceBytes() const { return 512*512+mapBytes_+uiBytes_; }
  void DrawText(float x, float y, const std::string& text, const DirectX::XMFLOAT4& color, float size = 2,bool literal=false);
  const std::wstring& Error() const { return error_; }
private:
  friend struct GraphicsLifecycleTestAccess;
  friend struct FrameAdmissionTestAccess;
  enum class Admission { Poll, Wait, Entry };
  FrameCapacity AcquireFrameCapacity(Admission mode);
  enum class Delivery { Immediate, VSync, Entry };
  bool FinishFrame(Delivery delivery);
  EntryImage entryImage_=EntryImage::None;
  friend struct MemoryLifetimeTestAccess;
  bool Check(HRESULT result, const wchar_t* operation);
  void BindResources(RenderBindings::Stage stage,UINT first,UINT count,ID3D11ShaderResourceView* const* views) {
    if(frameFailed_)return;
    Check(bindings_.Resources(stage,first,count,views),L"Bind shader resources");
  }
  void BindSamplers(RenderBindings::Stage stage,UINT first,UINT count,ID3D11SamplerState* const* states) {
    if(frameFailed_)return;
    Check(bindings_.Samplers(stage,first,count,states),L"Bind shader samplers");
  }
  bool BindTargets(UINT count,ID3D11RenderTargetView* const* targets,ID3D11DepthStencilView* depth) {
    return !frameFailed_ && Check(bindings_.Targets(count,targets,depth),L"Bind render targets");
  }
  RenderBindings bindings_;
  bool ready_=false,frameActive_=false;
  HRESULT failureCode_=S_OK,removedReason_=S_OK;
  bool CreateTargets(int width, int height);
  resources::TexturePreparationStats textureLoadingStats_;
  DWORD loadingThread_=0;
  bool ContinueLoading(const std::function<bool()>& keepLoading);
  bool TakeTexture(resources::TexturePreparation& preparation,const resources::TextureRequest& expected,
    resources::PreparedTexture& texture,const std::function<bool()>& keepLoading);
  bool CreatePipeline(const visual::BodyGeometry* previewBody,resources::TexturePreparation& preparation,const std::function<bool()>& keepLoading);
  visual::TransientLights combatLights_;
  std::array<visual::SearchBeam,2> searchBeams_{};
  visual::SoleContacts soleContacts_{};
  bool combatLightingEnabled_=true;
  Microsoft::WRL::ComPtr<ID3D11Buffer> combatLightConstants_;
  bool FlushHud();
  bool CreateMaterials(resources::TexturePreparation& preparation,const std::function<bool()>& keepLoading);
  bool CreateSurfaceMaterials(resources::TexturePreparation& preparation,const std::function<bool()>& keepLoading);
  bool CreateUiArtwork(resources::TexturePreparation& preparation,const std::function<bool()>& keepLoading);
  bool CreateCreatorResources(resources::TexturePreparation&,const std::function<bool()>&);
  Microsoft::WRL::ComPtr<ID3D11Buffer> creatorDeltaBuffer_,creatorWeightBuffer_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> creatorDeltaView_;
  std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>,3> creatorTextures_;
  shader::CreatorWeights creatorWeights_{};
  unsigned creatorCount_=0;
  void DrawSky();
  void PrepareCloudLight();
  bool FlushWorld();
  void ReplayScenery(bool filter);
  bool FlushEffects();
  bool CompositePressure();
  using PressureWave=shader::PressureWave;
  shader::PressureWaves pressureWaves_{};
  unsigned pressureCount_=0,pressureSubmitted_=0,pressurePasses_=0;
  bool pressureEnabled_=true,pressureClosed_=false;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> pressureCopy_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pressureView_;
  Microsoft::WRL::ComPtr<ID3D11Buffer> pressureConstants_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> pressureVertex_;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> pressurePixel_;
  Microsoft::WRL::ComPtr<ID3D11RasterizerState> pressureRasterizer_;
  bool CreateSpellGlow();
  void EmitSpellGlow(UINT vertices);
  void CompositeSpellGlow();
  bool spellGlowEnabled_=true;
  unsigned spellGlowPasses_=0,glowWidth_=0,glowHeight_=0;
  std::array<Microsoft::WRL::ComPtr<ID3D11RenderTargetView>,3> glowTargets_;
  std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>,3> glowViews_;
  Microsoft::WRL::ComPtr<ID3D11Buffer> glowConstants_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> glowVertex_;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> glowSource_,glowHorizontal_,glowVertical_,glowComposite_;
  void EffectQuad(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 c,DirectX::XMFLOAT3 d,
    DirectX::XMFLOAT4 color,float startAlpha,float endAlpha,float radial);
  void EffectBillboard(DirectX::XMFLOAT3 center,float radius,DirectX::XMFLOAT4 color,float shape);
  void Queue(visual::Mesh mesh,const DirectX::XMMATRIX& world,const DirectX::XMFLOAT4& color,visual::Material material,
    visual::ShadowMode shadow = visual::ShadowMode::Cast,unsigned maxDetail=2);
  static constexpr unsigned meshCount = atlas::end;
  static constexpr unsigned maxInstances = maxWorldInstances;
  using Instance=visual::SceneInstance;
  using Item=visual::SceneItem;
  struct MeshRange {
    UINT start=0,count=0;
    UINT controlStart=0,controlCount=0,fibreCount=0;
    UINT ShadowIndices() const {return controlCount?controlCount:count;}
    INT base=0;
    float radius=0;
    DirectX::XMFLOAT3 center{},half{};
    bool narrow=false;
  };
  std::array<MeshRange,meshCount> meshes_{};
  std::array<std::vector<Item>,meshCount> world_;
  using Scenery=visual::StaticScene::Batches;
  struct QueuedScenery {
    std::shared_ptr<const Scenery> source;
    std::array<std::size_t,meshCount> starts{};
    bool deferred=false,multiple=false;
  } scenery_;
  std::weak_ptr<const Scenery> shadowSource_,visibilitySource_;
  std::vector<std::uint8_t> sceneryMasks_;
  DirectX::XMFLOAT4X4 visibilityCamera_{},visibilityNear_{},visibilityFar_{};
  std::uint64_t cachedStaticTriangles_=0;
  bool sceneryFiltering_=true,measureWorldPreparation_=false;
  unsigned instanceCapacity_=initialWorldInstances;
  std::vector<Instance> instanceScratch_;
  enum class FarCaster : std::uint8_t { Live, Fixed, FixedSource, DetailCandidate };
  std::vector<FarCaster> farCasters_;
  struct ShadowBatch {unsigned mesh;UINT first,count;};
  // VSShadow for immutable (surface.w == 0), unskinned geometry depends only
  // on mesh, world transform and light projection. No tint/normal/material copy.
  struct ShadowKey {unsigned mesh;DirectX::XMFLOAT4X4 world;};
  std::vector<ShadowBatch> staticShadowBatches_,dynamicShadowBatches_;
  std::vector<ShadowKey> staticShadowKeys_;
  DirectX::XMFLOAT4X4 staticShadowProjection_{};
  bool staticShadowValid_=false,staticShadowCacheEnabled_=true;
  bool shadowVisibility_=true;
  ShadowCacheStatistics shadowCacheStats_;
  StageDrawStatistics stageDraws_;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> shadowTexture_,staticShadowTexture_;
  Microsoft::WRL::ComPtr<ID3D11DepthStencilView> staticShadowDepth_;
  // Bounded staging storage lives on the heap. Keeping both palettes inline
  // consumed over 100 KiB of each caller's stack before nested UI/pose work.
  std::vector<visual::BodyPalette> bodyPalettes_=std::vector<visual::BodyPalette>(visual::maxBodies);
  unsigned bodyCount_=0;
  std::array<visual::BodyModel,visual::maxBodies> bodyModels_{};
  DirectX::XMFLOAT4X4 modelTransform_{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
  float previewBodyRadius_=0,elevation_=0;
  std::vector<visual::HandPalette> handPalettes_=std::vector<visual::HandPalette>(visual::maxHands);
  unsigned handCount_=0;
  Microsoft::WRL::ComPtr<ID3D11Buffer> handConstants_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> handShader_,handShadowShader_;
  std::array<std::uint64_t,visual::maxBodies> bodyActors_{};
  std::array<bool,visual::maxBodies> playerBodies_{};
  visual::BodyLodHistory bodyLodHistory_;
  std::array<unsigned,visual::bodyLodCount> bodyLodCounts_{},lastBodyLodCounts_{};
  bool bodyLodEnabled_=true;
  bool attachmentLodEnabled_=true;
  std::uint8_t attachmentBody_=255;
  std::array<unsigned,2> attachmentLodCounts_{},lastAttachmentLodCounts_{};
  Microsoft::WRL::ComPtr<ID3D11Buffer> skinWeights_,skinConstants_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> skinPaletteView_,blendWeightView_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> bodyShader_,bodyShadowShader_;
  Microsoft::WRL::ComPtr<ID3D11InputLayout> bodyLayout_;
  std::vector<visual::Vertex> hud_;
  std::vector<visual::Vertex> effects_;
  std::vector<visual::Vertex> groundMarks_,attackMarks_;
  struct CloudSprite {std::array<visual::Vertex,6> vertices;float depth;};
  std::vector<CloudSprite> cloudSprites_;
  using SpellVolume=shader::Volume;
  static constexpr unsigned maxSpellVolumes=24;
  shader::Volumes spellVolumes_{};
  unsigned spellVolumeCount_=0;
  float spellVolumeCoverage_=0;
  Microsoft::WRL::ComPtr<ID3D11Buffer> spellVolumeConstants_;
  using SpellFieldData=shader::Field;
  shader::Fields spellFields_{};
  unsigned spellFieldCount_=0;
  Microsoft::WRL::ComPtr<ID3D11Buffer> spellFieldConstants_;
  std::vector<visual::Vertex> cloudVertices_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> effectAtlas_;
  std::size_t effectTextureBytes_=0;
  unsigned effectVertices_=0;
  FontAtlas font_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> mapView_;
  std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>,6> uiViews_;
  std::size_t uiBytes_=0;
  std::size_t mapBytes_ = 0;
  Microsoft::WRL::ComPtr<ID3D11SamplerState> fontSampler_;
  Microsoft::WRL::ComPtr<ID3D11BlendState> hudBlend_;
  Microsoft::WRL::ComPtr<ID3D11BlendState> effectBlend_;
  Microsoft::WRL::ComPtr<ID3D11RasterizerState> effectRasterizer_;
  Microsoft::WRL::ComPtr<ID3D11DepthStencilState> effectDepth_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> effectVertexShader_;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> effectPixelShader_;
  bool portrait_ = false,portraitEffects_ = false,frameFailed_ = false,skyPending_ = false;
  D3D11_VIEWPORT portraitViewport_{};
  bool stageLit_=false;
  visual::StageLighting stageLight_{};
  DirectX::XMFLOAT4X4 stageProjection_{};
  float stageTexel_=0;
  DirectX::XMFLOAT4X4 savedCamera_{};
  DirectX::XMFLOAT3 savedEye_{};
  Microsoft::WRL::ComPtr<ID3D11Device> device_;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
  struct PortraitTile {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    ui::PortraitIdentity identity;
    std::array<float,6> viewport{};
    UINT width=0,height=0;
  };
  std::array<PortraitTile,2> portraits_{};
  unsigned portraitHits_=0;
  diagnostics::WorldTiming worldTiming_;
  Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain_;
  bool offlineReadback_=false;
  GpuFrameQueue gpuQueue_;
  Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target_;
  Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depth_;
  Microsoft::WRL::ComPtr<ID3D11DepthStencilView> effectDepthView_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> effectDepthResource_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader_;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader_,groundPixel_,sceneryPixel_,hudPixel_;
  bool specializedSurfaces_=true,rigidShaders_=true;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> hairShadowPixel_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> hairShadowVertex_;
  Microsoft::WRL::ComPtr<ID3D11InputLayout> layout_;
  Microsoft::WRL::ComPtr<ID3D11Buffer> vertices_, constants_, hudVertices_;
  Microsoft::WRL::ComPtr<ID3D11Buffer> indices_,smallIndices_,instances_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> worldShader_,shadowShader_,skyShader_;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> rigidShader_,rigidShadowShader_;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> skyPixel_;
  static constexpr unsigned cloudLightSize=256;
  bool provinceLight_=true;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> cloudLightShader_;
  Microsoft::WRL::ComPtr<ID3D11Buffer> cloudLightConstants_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> cloudLightView_;
  Microsoft::WRL::ComPtr<ID3D11RenderTargetView> cloudLightTarget_;
  bool cloudLightFieldEnabled_=true;
  float cloudLightPhase_=-1;
  unsigned cloudLightUpdates_=0;
  Microsoft::WRL::ComPtr<ID3D11InputLayout> worldLayout_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> materialView_,shadowView_;
  std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>,4> surfaceViews_;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> terrainView_;
  std::array<Microsoft::WRL::ComPtr<ID3D11DepthStencilView>,visual::shadowLayers> shadowDepth_;
  Microsoft::WRL::ComPtr<ID3D11SamplerState> surfaceSampler_,shadowSampler_;
  Microsoft::WRL::ComPtr<ID3D11RasterizerState> shadowRasterizer_;
  Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer_;
  Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depthOn_, depthOff_;
  DirectX::XMFLOAT4X4 viewProjection_{};
  std::array<DirectX::XMFLOAT4X4,visual::shadowLayers> shadowProjection_{};
  DirectX::XMFLOAT3 eye_{};
  DirectX::XMFLOAT4 canopyPlayer_{},canopyOpponent_{};
  float atmospherePhase_=0,night_=0;
  int width_ = 1, height_ = 1;
  UINT drawCalls_ = 0;
  UINT triangles_ = 0;
  UINT lastDrawCalls_ = 0;
  std::size_t meshBytes_ = 0, materialBytes_ = 0;
  std::size_t terrainBytes_ = 0;
  GpuTimer gpuTimer_;
  bool measureGpuPasses_=false;
  std::wstring error_;
};
