#include "platform/LocalizedText.h"
#include "game/Localization.h"
#include <Windows.h>
#include <shellapi.h>
#include <fstream>
#include <filesystem>
#include <sstream>

#include "engine/Engine.h"
#include "launcher/LaunchSupport.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
  localization::Initialize(launch::Directory());
  // Process-local DPI awareness keeps fullscreen and UI pixels crisp. This does
  // not change the monitor resolution, scaling preference or any system setting.
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  int count=0;
  wchar_t** args=CommandLineToArgvW(GetCommandLineW(),&count);
  const bool smoke=args && count>=2 && std::wstring(args[1])==L"--smoke-test";
  const bool verifyCommands=args && count>=2 && std::wstring(args[1])==L"--verify-command-replay";
  const bool benchmark=verifyCommands || (args && count>=2 && std::wstring(args[1])==L"--benchmark");
  const bool uncached=args && count>=2 && std::wstring(args[1])==L"--benchmark-suite-1080p-uncached";
  const bool fullScenery=args && count>=2 && std::wstring(args[1])==L"--benchmark-suite-1080p-full-scenery";
  const bool driverDefault=args && count>=2 && std::wstring(args[1])==L"--benchmark-suite-1080p-driver-default";
  const bool fullHd=uncached || fullScenery || driverDefault || (args && count>=2 && std::wstring(args[1])==L"--benchmark-suite-1080p");
  const bool suite=fullHd || (args && count>=2 && std::wstring(args[1])==L"--benchmark-suite");
  const std::wstring report=(benchmark || suite) && count==3?args[2]:L"";
  const std::wstring capture=smoke && (count==3 || count==4)?args[2]:L"";
  const std::wstring snapshotPath=smoke && count==4?args[3]:L"";
  const bool ledger=args && count>=2 && std::wstring(args[1])==L"--ledger-preview";
  const bool reef=args && count>=2 && std::wstring(args[1])==L"--reef-preview";
  const bool profile=args && count>=2 && std::wstring(args[1])==L"--profile-session";
  const std::wstring sessionReport=profile && count>=3?args[2]:L"";
  std::vector<std::wstring> playArguments;
  if(args) for(int i=profile?3:(reef || ledger)?2:1;i<count;++i) playArguments.emplace_back(args[i]);
  if (args) LocalFree(args);
  if (smoke && capture.empty()) return 2;
  if ((benchmark || suite) && report.empty()) return 2;
  if(profile && sessionReport.empty())return 2;
  launch::Options options;std::wstring optionError;
  const bool diagnostic=smoke || benchmark || suite;
  if(!diagnostic && !launch::Parse(playArguments,options,optionError)) {
    localization::Message(nullptr,optionError.c_str(),L"Mediterranean launch options",MB_OK|MB_ICONERROR);return 2;
  }
  std::unique_ptr<launch::Instance> instanceLock;
  if(!diagnostic) {
    instanceLock=std::make_unique<launch::Instance>(launch::InstanceName(launch::Directory(),L"game"));
    if(!instanceLock->Acquired()) {localization::Message(nullptr,L"The game is already running from this folder.",L"Mediterranean",MB_OK|MB_ICONINFORMATION);return 3;}
  }
  std::string snapshot;
  if (!snapshotPath.empty()) {
    std::error_code error;
    const auto length=std::filesystem::file_size(snapshotPath,error);
    std::ifstream input{std::filesystem::path(snapshotPath),std::ios::binary};
    if (error || length==0 || length>16384 || !input) {
      std::wofstream log(std::filesystem::path(capture+L".log")); log << L"Invalid smoke-test snapshot file."; return 2;
    }
    std::ostringstream data; data << input.rdbuf(); snapshot=data.str();
    if (!input) return 2;
  }
  // A separate roster keeps F5, F9, hotbars and character creation in the
  // test directory even after a return to the character selection screen.
  std::filesystem::path roster;
  if(reef || ledger) {
    roster=launch::Directory()/(ledger?L"ledger-preview":L"reef-preview")/L"patrol.save";
    std::error_code error;
    if(!std::filesystem::is_regular_file(roster,error)) {
      localization::Message(nullptr,ledger?L"Prepare the ledger preview profiles first. See START_AND_DEBUG.md.":L"Prepare the reef preview profiles first. See START_AND_DEBUG.md.",L"Mediterranean",MB_OK|MB_ICONERROR);
      return 2;
    }
  }
  Engine engine;
  const auto resolution=diagnostic?launch::resolutions[0]:launch::resolutions[options.resolution];
  if (!engine.Initialize(instance, resolution.width, resolution.height, !diagnostic,!diagnostic && options.fullscreen,{},roster,driverDefault)) {
    if(engine.LoadingCancelled())return engine.ExitCode();
    if (smoke) { std::wofstream log(std::filesystem::path(capture+L".log")); log << engine.Error(); }
    else if (benchmark || suite) { std::wofstream log(std::filesystem::path(report+L".log")); log << engine.Error(); }
    else if (!benchmark) localization::Message(nullptr, engine.Error().c_str(), L"RPG Native", MB_OK | MB_ICONERROR);
    return -1;
  }
  if (benchmark || suite) {
    if (suite?engine.BenchmarkSuite(report,fullHd,!uncached,!fullScenery):engine.Benchmark(report,verifyCommands)) return 0;
    std::wofstream log(std::filesystem::path(report+L".log")); log << engine.Error(); return 1;
  }
  if (smoke) {
    const bool passed=engine.SmokeTest(capture,snapshot);
    std::wofstream log(std::filesystem::path(capture+L".log"));
    log << (passed?L"PASS: hidden fullscreen restoration, device, shaders, resize, world/UI rendering, PNG capture.":engine.Error());
    return passed?0:1;
  }
  if(profile)engine.ProfileSession(sessionReport);
  return engine.Run(options.fps);
}
