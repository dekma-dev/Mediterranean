// Optional playable build. The retail client never links the campaign driver.
#include "engine/Engine.h"
#include "game/CharacterSelection.h"
#include "game/Localization.h"
#include "game/ProfileStorage.h"
#include "launcher/LaunchSupport.h"
#include "tests/AfterBellFixture.h"
#include <Windows.h>
#include <filesystem>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
constexpr const char* names[]{"Синий огонь","Зелёный огонь","Янтарный огонь","Ночной дозор","Сломанная печать","Оборона ворот","Без пороха","Приказ капитана","Балки дозора","Свет дозора"};

// Each initial character has actually completed the preceding contracts.
// Keep later saves intact even when the preview application is rebuilt.
bool Prepare(const fs::path& roster) {
  ui::CharacterSelection selection;
  for(int i=0;i<int(std::size(names));++i) {
    const auto file=roster.parent_path()/("patrol-character-"+std::to_string(i+1)+".save");
    std::string data;
    const auto state=profile::Read(file,data);
    if(state==profile::ReadResult::Error)return false;
    if(state==profile::ReadResult::Missing) {
      data=i>=8?belltest::EndSiege(i==8):i>=5?defencetest::AfterRaid(i==7,i==5,i==5?3u:0u):
           i==4?sealtest::Village():i==3?nighttest::Hospital():convoytest::Signal(i);
      const auto header=data.find("\nPROFILE ");
      if(header==data.npos)return false;
      const auto name=data.find('"',header),end=data.find('"',name+1);
      if(name==data.npos || end==data.npos)return false;
      data.replace(name+1,end-name-1,names[i]);
      rpg::Simulation test;
      if(!test.Load(data) || !test.Watch().north.paid || !test.CanTakeCoach() ||
         (i>=8 ? !test.Watch().defence.Secured() || !test.Watch().after.Offer() || test.Watch().after.wood!=(i==8) :
          i>=5 ? !test.Watch().raid.Paid() || !test.Watch().defence.Dormant() || !test.Watch().atVillage :
          i==4 ? !test.Watch().night.Home() || !test.Watch().atVillage :
          i==3 ? !test.Watch().convoy.Paid() || !test.Watch().convoy.atCart :
                 test.Watch().convoy.Started() || !test.Watch().north.atRoad) ||
         profile::Write(file,data)!=profile::WriteResult::Saved)return false;
    }
    selection.Open(roster,rpg::ClassId::Mage,file);
    if(selection.SaveFile()!=file || selection.Snapshot()!=data)return false;
  }
  return true;
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR cmd,int) {
  const bool check=std::wstring(cmd)==L"--verify";
  const auto base=launch::Directory();
  const auto roster=base/"convoy-playtest"/"patrol.save";
  localization::Initialize(base);
  launch::Instance lock(launch::InstanceName(base,L"convoy-playtest"));
  if(!lock.Acquired())return 3;
  try {
    if(!Prepare(roster))throw std::runtime_error("Roster");
  } catch(const std::exception&) {
    if(!check)MessageBoxW(nullptr,L"Не удалось открыть героев дозора. Проверьте папку convoy-playtest.",L"Mediterranean",MB_OK|MB_ICONERROR);
    return 2;
  }
  if(check)return 0;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  Engine engine;
  if(!engine.Initialize(instance,1280,720,true,true,{},roster)) {
    if(engine.LoadingCancelled())return engine.ExitCode();
    MessageBoxW(nullptr,engine.Error().c_str(),L"Mediterranean",MB_OK|MB_ICONERROR);
    return 1;
  }
  return engine.Run();
}
