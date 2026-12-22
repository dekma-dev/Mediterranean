// Optional playable build. The retail client never links the campaign driver.
#include "engine/Engine.h"
#include "game/CharacterSelection.h"
#include "game/Localization.h"
#include "game/ProfileStorage.h"
#include "launcher/LaunchSupport.h"
#include "tests/LighthouseFixture.h"
#include <Windows.h>
#include <filesystem>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
constexpr const char* names[]{"Синий огонь","Зелёный огонь","Янтарный огонь","Ночной дозор","Сломанная печать","Оборона ворот","Без пороха","Приказ капитана","Балки дозора","Свет дозора","Два огня","Без припасов","Ясный рассвет","Один огонь","Три склянки","Пустой обоз","Морской гром","Тихая бухта","Печать соли","Голос шлюза","Ордер дозора","Свидетель","Книга пошлин","Судовая опись","Тайный пароль","Судебная печать","Три фонаря"};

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
      data=i>=25?lighttest::Released(i==26,true,i==26):i>=23?anchortest::Verdict(i==24):i>=20?tolltest::Papers(i==21,i!=20):i>=18?milltest::Evidence(i==19,i==19):i>=16?quaytest::Chart(i==17):i>=14?fevertest::Manifest(i==14?0:7):i>=12?dawntest::Dawn(i==12?0:21):i>=10?vigiltest::Delivery(i==10?3:0,i==11):i>=8?belltest::EndSiege(i==8):i>=5?defencetest::AfterRaid(i==7,i==5,i==5?3u:0u):
           i==4?sealtest::Village():i==3?nighttest::Hospital():convoytest::Signal(i);
      const auto header=data.find("\nPROFILE ");
      if(header==data.npos)return false;
      const auto name=data.find('"',header),end=data.find('"',name+1);
      if(name==data.npos || end==data.npos)return false;
      data.replace(name+1,end-name-1,names[i]);
      rpg::Simulation test;
      if(!test.Load(data) || !test.Watch().north.paid || !test.CanTakeCoach() ||
         (i>=25 ? !test.Watch().harbour.Paid() || test.Watch().toll.Deal()!=(i==26) ||
                   !test.Watch().harbour.nearby || !test.Watch().light.Offer() :
          i>=23 ? !test.Watch().toll.Paid() || test.Watch().toll.Deal()!=(i==24) ||
                  !test.Watch().toll.nearby || !test.Watch().harbour.Offer() :
          i>=20 ? !test.Watch().mill.Paid() || !test.Watch().toll.Offer() || !test.Watch().mill.atLea ||
                  int(test.Watch().toll.proof)!=i-20 :
          i>=18 ? !test.Watch().quay.Paid() || !test.Watch().mill.Offer() || !test.Watch().mill.atLea ||
                  test.Watch().quay.beacon!=(i==19) :
          i>=16 ? !test.Watch().fever.Paid() || !test.Watch().quay.Offer() || !test.Watch().quay.atLea ||
                  test.Watch().fever.thunder!=(i==16) :
          i>=14 ? !test.Watch().wagon.Paid() || !test.Watch().fever.Offer() || !test.Watch().atVillage ||
                  test.Watch().wagon.Stock()!=(i==14?3u:0u) :
          i>=12 ? !test.Watch().vigil.Paid() || !test.Watch().wagon.Offer() || !test.Watch().atVillage ||
                  (test.Watch().vigil.light[0]>0)!=(i==12) :
          i>=10 ? !test.Watch().after.cargo.Done() || !test.Watch().vigil.Offer() || !test.Watch().atVillage :
          i>=8 ? !test.Watch().defence.Secured() || !test.Watch().after.Offer() || test.Watch().after.wood!=(i==8) :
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
