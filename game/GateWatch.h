#pragma once
#include "game/WorldMap.h"
#include "game/ReliefConvoy.h"
#include "game/NightCrossing.h"
#include "game/BrokenSeal.h"
#include "game/VillageDefence.h"
#include "game/AfterBell.h"
#include "game/LastVigil.h"
#include "game/DawnTrail.h"
#include "game/FeverWard.h"
#include "game/DrownedQuay.h"
#include "game/SaltMill.h"
#include "game/Tollhouse.h"
#include "game/Anchorage.h"
#include "game/SaltCutters.h"
#include "game/TideLedger.h"
#include "game/LanternRun.h"
#include "game/BreadRun.h"
#include "game/TrailCamp.h"
#include "game/WolfRescue.h"

namespace rpg {
// Optional expedition in the ordinary world. Its roster never replaces
// the current quest, hunt, or the two actors used by the F6 rehearsal.
enum class WatchOrder { None, Road, Trail, Track, Untrack, Home, North, Trace, Ridge, Hollow, Rejoin, Infirmary, Night,
  Investigate, SealLead, TrackLead, OuterRing, MiddleRing, InnerRing, WestRoad, EastYard, Muster, DivertBow, DivertBlade, JoinWork, Sawmill, MillHome,
  LampOil, SplitStores, RepairKits, Bearings, WheelTracks, Manifest, Refuge, Thunder, Chart, Ford, Beacon, SaltRoad, Warrant, Medicine, TollRoad, Trial, Informant, BlackSail, Lightship, Publish, Decoy, TidePassage, Lanterns,
  Bread, VillageOven, GateOven, FarmCoach, FarmHome, Hunt, Tempest, Rescue, CallWolf, RestWolf };
inline bool TurnSeal(WatchOrder o){return o>=WatchOrder::OuterRing && o<=WatchOrder::InnerRing;}
// The gate ledger unlocks a second encounter on the existing northern road.
// Positions and timers belong to the simulation. The renderer consumes a copy.
struct NorthRoad {
  enum class Phase { None, Waiting, Shadow, Running, Exchange, Intercept, Exposed, Password };
  static constexpr Vec2 drop{12.2f,30.75f},start{8,36},meeting{-5.6f,53};
  static constexpr Vec2 captain{-7.2f,53.35f},signal{-8.53f,51.9f};
  static constexpr unsigned messenger=113,officer=114;
  static constexpr float warning=1.15f,listen=2.2f,window=6.f,recall=2.4f,signalTime=1.35f;
  static constexpr int xp=60;
  Phase phase=Phase::None;
  // Elapsed route time includes two stops. Intercept freezes the contact point.
  float clock=0,suspicion=0,observed=0,heard=0,exchange=0,withdraw=0,raising=0;
  bool paid=false;
  bool Started() const {return phase!=Phase::None;}
  bool Active() const {return Started() && !paid;}
  bool Fight() const {return phase==Phase::Intercept || phase==Phase::Exposed;}
  bool Moving() const {return phase==Phase::Shadow || phase==Phase::Running;}
  bool Busy() const {return Moving() || phase==Phase::Exchange || raising>0;}
  int Reward() const {return phase==Phase::Password?35:phase==Phase::Intercept?30:20;}
  static bool Member(unsigned id) {return id==messenger || id==officer;}
  // Derived for HUD, map and the signal post.
  Vec2 mark=start;
  float range=0,radius=0;
  bool looking=false,seen=false,nearSignal=false,atRoad=false;
  unsigned fallen=0;
  bool Clear() const {return phase==Phase::Password || (Fight() && fallen==3);}
};

struct GateWatch {
  static constexpr Vec2 road{19.56f,-66.6f},trail{13.75f,-63.45f};
  static constexpr Vec2 bell{17,-62.05f},ledger{22,-57};
  static constexpr unsigned first=110;
  static constexpr float soundTime=3.2f,arrivalTime=2.5f,cutTime=1.2f;
  enum class Stage { Available, Posted, Paid };
  NorthRoad north;
  ReliefConvoy convoy;
  NightCrossing night;
  BrokenSeal raid;
  VillageDefence defence;
  AfterBell after;
  LastVigil vigil;
  DawnTrail wagon;
  FeverWard fever;
  DrownedQuay quay;
  SaltMill mill;
  Tollhouse toll;
  Anchorage harbour;
  Lighthouse light;
  SaltCutters cutters;
  TideLedger inquest;
  LanternRun lanterns;
  BreadRun bread;
  TrailCamp camp;
  TuskHunt hunt;
  WolfRescue rescue;
  unsigned Ambushers() const {
    if(!convoy.Defending())return 0;
    return !convoy.cleared && north.phase==NorthRoad::Phase::Password?1u:2u;
  }
  Stage stage=Stage::Available;
  bool tracking=false,cut=false,rung=false;
  float alarm=0,delay=0,arrival=0,work=0;
  // A copied view of the live roster for UI and rendering.
  unsigned fallen=0;
  bool nearBell=false,nearLedger=false,atVillage=false,atPass=false;
  bool Posted() const {return stage==Stage::Posted;}
  bool Paid() const {return stage==Stage::Paid;}
  // A field hunt shares the campaign roster. Do not strand an escort,
  // accept a second timed encounter or change the slot of a selected actor.
  bool OtherFieldWork()const {
    return lanterns.Busy() || bread.Busy() || inquest.Fighting() || cutters.Busy() || light.Busy() ||
      harbour.Busy() || toll.Busy() || mill.Fighting() || quay.Fighting() || fever.Fighting() ||
      wagon.Busy() || vigil.InField() || after.Busy() || defence.Assault() || north.Busy() || convoy.work>0;
  }
  bool HuntConflict()const {
    return OtherFieldWork() || camp.Busy() || convoy.Defending() || night.Active() || raid.Fighting() ||
      work>0 || alarm>0 || arrival>0 || delay>0;
  }
  const char* GateReport()const {
    if(rung)return lanterns.diversionUsed?"Iva bought us time. The second alarm brought the reserve.":
      "The bell rang. Reinforcements reached the pass.";
    if(cut)return lanterns.diversionUsed?"Iva stalled the lookout. You cut the rope.":"You cut the rope. No one heard the bell.";
    if(Paid() || (fallen&1))return lanterns.diversionUsed?"Iva sent the false signal. You silenced the lookout.":
      "You brought the lookout down before the bell rang.";
    if(lanterns.diversionUsed)return "Iva sent her signal. The lookout can call again.";
    return lanterns.Paid()?"Iva will mislead the lookout once.":"The watch is waiting for news.";
  }
  bool Called() const {return rung && arrival<=0;}
  bool CanRing() const {return Posted() && !cut && !rung && !(fallen&1);}
  int Required() const {return rung?3:2;}
  int Defeated() const {return int(fallen&1)+int((fallen>>1)&1)+int((fallen>>2)&1);}
  bool Clear() const {return Posted() && Defeated()==Required();}
  int Reward() const {return rung?15:25;}
  static constexpr int xp=40;
  static bool Member(unsigned id) {return id>=first && id<first+3;}
};
}
