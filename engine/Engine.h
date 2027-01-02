#pragma once

#include <cstdint>
#include <memory>
#include <chrono>
#include <functional>
#include <filesystem>
#include "engine/Input.h"
#include "engine/GraphicsRecovery.h"
#include "engine/FrameClock.h"
#include "engine/FramePacing.h"
#include "engine/GpuObservation.h"
#include "engine/SessionPerformance.h"
#include <string>

class Win32Window;
class Renderer;
class Game;
class Audio;

class Engine {
public:
  Engine();
  ~Engine();

  bool Initialize(HINSTANCE instance, int width, int height, bool visible = true, bool fullscreen = true,
                  const std::string& snapshot = {}, const std::filesystem::path& roster = {},bool driverDefault=false);
  bool StartupTest(bool fullscreen,int width,int height,const std::string& snapshot,const std::wstring& capturePath);
  bool SmokeTest(const std::wstring& capturePath,const std::string& snapshot = {});
  bool Benchmark(const std::wstring& reportPath,bool verifyCommands=false);
  bool BenchmarkSuite(const std::wstring& reportPath,bool fullHd=false,bool shadowCache=true,bool optimizedScenery=true);
  int Run(unsigned gameplayHz=execution::FramePacing::gameplayHz);
  const std::wstring& Error() const { return error_; }
  bool LoadingCancelled()const{return loadingCancelled_;}
  int ExitCode()const{return exitCode_;}
  std::string ExecutionDiagnostics()const;
  void ProfileSession(const std::wstring& path){profilePath_=path;profile_=std::make_unique<diagnostics::SessionPerformance>();}

private:
  friend struct GraphicsLifecycleTestAccess;
  friend struct ExecutionTestAccess;
  friend struct FrameAdmissionTestAccess;
  // Only the hidden integration driver may supply a frame. Interactive
  // callers always sample Win32 after frame admission.
  using Playback=std::function<bool(Game&,Input::Frame&,double)>;
  int RunLoop(const Playback& playback);
  unsigned gameplayLimit_=execution::FramePacing::gameplayHz;
  bool PrepareFrame();
  void DrawChronicles();
  void StartWorldEntry();
  void AdvanceWorldEntry();
  struct WorldEntry {
    bool pending=false;
    std::chrono::steady_clock::time_point started{};
    double submissionMs=0,waitMs=0,presentMs=0,elapsedMs=0;
    unsigned wakes=0,resizes=0;
    unsigned shadowHits=0,shadowRebuilds=0;
    std::uint64_t frame=0;
    GpuObservation gpu{};
  } entry_;
  unsigned completedEntries_=0;
  void Tick(double deltaSeconds);
  std::wstring profilePath_;
  std::unique_ptr<diagnostics::SessionPerformance> profile_;
  bool PumpLoadingMessages();
  bool loadingCancelled_=false;
  bool driverDefault_=false;
  bool TryRecoverGraphics();
  void HandleGraphicsFailure();
  graphics::RecoveryBudget graphicsRecovery_;
  bool resetFrameClock_=false;
  unsigned graphicsRecoveries_=0;
  execution::FrameClock frameClock_{0};
  std::uint64_t pumpedMessages_=0,pumpBudgetYields_=0;
  double pumpSeconds_=0;
  std::uint64_t pacingWaits_=0,pacedFrames_=0;
  double pacingWaitSeconds_=0;
  std::uint64_t capacityWaits_=0,capacityMessageWakes_=0;
  double capacityWaitSeconds_=0,pendingCapacityMilliseconds_=0;
  std::uint64_t pendingCapacityFrame_=0;
  struct StartupPhase {
    const char* name=nullptr;
    double elapsed=0,threadMs=-1;
    std::int64_t faults=-1,readBytes=-1;
  };
  std::array<StartupPhase,9> startup_{};
  std::chrono::steady_clock::time_point inputSampleTime_{};
  double inputDeadlineLateness_=0;

  std::unique_ptr<Win32Window> window_;
  std::unique_ptr<Renderer> renderer_;
  std::unique_ptr<Game> game_;
  std::unique_ptr<Audio> audio_;
  bool running_ = false;
  Input input_;
  int exitCode_ = 0;
  std::wstring error_;
};
