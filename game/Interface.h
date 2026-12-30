#pragma once
#include "game/HudSnapshot.h"
#include "game/HealthTrail.h"
#include "game/DamageDirection.h"
#include "game/CombatHud.h"
#include "game/ComboPractice.h"
#include "game/WorldInteraction.h"
#include "game/NavigationRoute.h"
#include "game/QuestTracking.h"
#include "game/FittingRoom.h"
#include "game/TrialReview.h"
#include <vector>
#include <cstdint>
class Renderer;
namespace ui {
enum class LoadingStage { World,Chronicles,Sound,Entering };
void RenderLoading(Renderer& renderer,LoadingStage stage);
enum class Panel { None,Menu,Character,Inventory,Map,Journal,Merchant,Build,Quest,Dispatch,Trials,Runes,Review };
enum class SpellFilter { All, Learned, Missing };
enum class Action { None,Hotbar,Close,Menu,Character,Inventory,Map,Journal,Save,Load,Fullscreen,Quit,SelectItem,UseItem,Ability,ClearWaypoint,PlaceWaypoint,InventoryChange,Purchase,Sell,Buyback,RotatePreview,MusicVolume,EffectsVolume,Build,Spellbook,FilterSpells,BindSpell,SelectTalent,LearnTalent,QuestConfirm,QuestPage,SelectSpell,ConfirmTalentReset,ResetTalents,CancelTalentReset,BuildPage,SelectLoadout,SelectBuildPreset,RequestBuildApply,RequestBuildStore,ConfirmBuild,CancelBuild,PlanBuild,EditBuild,DraftTalent,CharacterSelection,SelectJournal,InspectStat,InspectStatus,SelectThreat,SelectActor,Language,EndReplay,TrackHunt,ActionBarSize,CollectLoot,
  InspectOutfit,TryOn,ClearFitting,ShowGear,PreviewStrike,FieldDressing,GateTarget,Dispatch,WatchOrder,WatchTarget,SpellDetails,TurnBook,UnbindSpell,InspectChain,Trophies,InspectTrophy,BuybackPage,ForgeWindow,ForgeStyle,ForgeGrade,Trials,EnterTrial,Runes,Inscribe,Invoke,Rehearse,
  CompareKits,EditKit,StartPair,SwapKit,Review,ReviewPlay,ReviewStep,ReviewSwap,ReviewSeek,ReviewStage,ReviewLeadIn,
  PracticeMoment,PracticeBegin,PracticeAgain,PracticeBack,PracticePath,PracticeNext,CampTrail };
using Item=rpg::Item;
struct Rect { float x,y,w,h; bool Contains(float px,float py) const { return px>=x && py>=y && px<x+w && py<y+h; } };
struct Layout {
  float scale,x,y;
  Layout(float width,float height);
  float LocalX(float px) const { return (px-x)/scale; }
  float LocalY(float py) const { return (py-y)/scale; }
};
struct Event { Action action=Action::None; int value=0; rpg::InventoryCommand inventory; };
struct Region {
  Rect rect; Event event; bool enabled; int bag=-1,gear=-1; const char* hint=nullptr;
  // A nonnegative inner radius makes the rectangular bounds an annulus.
  // Using a ratio keeps input and hover aligned when the layout scales.
  float innerRatio=-1;
  bool Contains(float x,float y)const {
    if(!rect.Contains(x,y))return false;
    if(innerRatio<0)return true;
    const auto dx=2*(x-rect.x)/rect.w-1,dy=2*(y-rect.y)/rect.h-1;
    const auto d2=dx*dx+dy*dy;
    return d2>=innerRatio*innerRatio && d2<=1;
  }
};
// Render output only: hit geometry and display reconciliation. Never contains
// hotbars, drag/hover state, panel choices, clocks, notices or navigation state.
struct HudLayout {
  bool valid=false;
  std::uint64_t source=0,revision=0,publication=0,state=0;
  float width=0,height=0;
  rpg::ClassId school=rpg::ClassId::Warrior;
  int level=1;
  Item selected=Item::None;
  int selectedBag=-1,selectedTalent=0,questPage=0,questTextKey=-1;
  bool reconcile=false;
  std::vector<Region> regions;
  void Reset() {valid=reconcile=false;source=revision=publication=state=0;width=height=0;regions.clear();}
};
using ItemInfo=rpg::ItemInfo;
const ItemInfo& Describe(Item item);
bool Owned(const rpg::Simulation& simulation,Item item);
bool Equipped(const rpg::Simulation& simulation,Item item);
bool CanUse(const rpg::Simulation& simulation,Item item);
struct ItemSummary { std::string stats,comparison; float difference=0; };
struct StatusEffect { const char* name; const char* description; int icon; float seconds; int slot=0; };
std::vector<StatusEffect> TargetStatusEffects(const rpg::Enemy& enemy);
ItemSummary SummarizeItem(const rpg::Simulation& simulation,Item item);
void ApplyItem(rpg::Command& command,const rpg::Simulation& simulation,Item item,int bagSlot=-1);
bool Owned(const HudSnapshot&,Item);
bool Equipped(const HudSnapshot&,Item);
bool CanUse(const HudSnapshot&,Item);
ItemSummary SummarizeItem(const HudSnapshot&,Item);
std::vector<StatusEffect> TargetStatusEffects(const HudActor&);
class Interface {
public:
  static constexpr int hotbarSlots=20;
  // Keep the full-size dressing room above the upper action row even at 120%.
  static constexpr int sheetOffsetY=-60;
  int ActionBarPercent() const { return actionBarPercent_; }
  static constexpr Rect invokeButton{943,593,66,72};
  bool previewHeld=false,choirPage=false;
  bool pairPage=false;
  int pairTier=1;
  rpg::TrialPair::Kits pairKits=rpg::TrialPair{}.kits;
  TrialReview review;
  KairStudy kair;
  static constexpr Rect reviewClock{216,513,848,57};
  void CompareKits(const rpg::BellRecords& book);
  void EditKit(int key,const rpg::BellRecords& book);
  bool PreviewInvocation(float width,float height)const {
    return !HasPanels() && !dragging_ && (previewHeld ||
      ActionHudLayout::At(width,height,ActionBarPercent()).bars.Map(invokeButton).Contains(mouseX_,mouseY_));
  }
  void SetActionBarPercent(int percent) {
    percent=std::clamp(percent,80,120);
    if(percent==actionBarPercent_) return;
    actionBarPercent_=percent;CancelDrag();InvalidateHitRegions();hoverTime_=0;
  }
  static std::string BindingLabel(int slot) {
    if(slot<0 || slot>=hotbarSlots) return {};
    return std::string(slot>=10?"Ctrl+":"")+(slot%10==9?"0":std::to_string(slot%10+1));
  }
  void Escape() { CancelDrag(); InvalidateHitRegions(); CancelBuildConfirmation(); panel=panel==Panel::Menu?Panel::None:Panel::Menu; }
  void Toggle(Panel next);
  void Show(Panel next);
  void SetOnly(Panel next);
  void Close(Panel next);
  bool IsOpen(Panel next) const;
  bool EditingSpells() const {
    return panel==Panel::Build && !loadoutsPage && !confirmTalentReset && rpg::ValidSpell(selectedSpell);
  }
  bool HasPanels() const { return panel!=Panel::None || characterOpen || inventoryOpen; }
  std::uint64_t StateKey() const {
    const std::uint64_t view=(unsigned(panel)*4+unsigned(characterOpen)*2+unsigned(inventoryOpen))*32+
      unsigned(selectedSpell+1)*2+unsigned(confirmTalentReset);
    const auto page=(((view*2+unsigned(loadoutsPage))*3+unsigned(pendingBuild.action))*262145+
      unsigned(previewBuild+1))*4+unsigned(selectedLoadout+1);
    const auto book=((page*3+unsigned(spellFilter))*2+unsigned(spellDetails))*2+unsigned(planningBuild);
    const auto bag=((book*2+unsigned(trophyBuyback))*2+unsigned(trophiesOpen))*(rpg::trophyCount+1)+unsigned(trophyIndex+1);
    auto state=((bag*2+unsigned(forgeOpen))*4+unsigned(forgeStyle))*(int(rpg::Quality::Count)+1)+unsigned(forgeGrade);
    unsigned trials=unsigned(choirPage)+2*unsigned(pairPage);
    if(pairPage) {
      trials=trials*4+unsigned(pairTier-1);
      for(auto kit:pairKits)trials=trials*16+4*unsigned(kit.temper)+unsigned(kit.rune);
    }
    return state*4096+(panel==Panel::Trials?trials:panel==Panel::Review?unsigned(review.side):
      unsigned(review.practice.phase)*2+unsigned(review.practice.Active() && review.practice.path));
  }
  void CancelBuildConfirmation() {
    if (confirmTalentReset || pendingBuild.action!=rpg::BuildAction::None) InvalidateHitRegions();
    confirmTalentReset=false; pendingBuild={};
  }
  bool PointerOverWindow() const;
  static Rect WindowBounds(Panel);
  bool PointerOverUi() const;
  std::size_t HitRegionCount() const {return regions_.size();}
  Event Pointer(float x,float y,float width,float height,bool clicked,bool rightClicked,bool held=false,bool released=false,float wheel=0);
  void CancelDrag() {
    if(turningHero_)previewYaw=pressYaw_;
    turningHero_=false;dragSpell_=dragHotbar_=-1; dragBag_=dragGear_=-1; dragItem_=Item::None; dragging_=false;
  }
  void ResetFitting(){CancelDrag();fitting={};previewYaw=0;}
  void InvalidateHitRegions() { regions_.clear(); renderedState_=~std::uint64_t(0); }
  bool Dragging() const { return dragging_ || turningHero_; }
  void Render(Renderer& renderer,const rpg::Simulation& simulation,float time,bool debug,float cameraYaw=0);
  void Render(Renderer& renderer,const HudSnapshot& snapshot,float time,bool debug,float cameraYaw=0);
  bool Draw(Renderer&,const HudSnapshot&,float time,bool debug,float cameraYaw,HudLayout&,
    const std::vector<rpg::CombatFeedback>& feedbacks={}) const;
  // Synchronous/local use. Game additionally validates the source, generation,
  // latest publication and viewport before installing any result.
  bool ApplyLayout(const HudLayout&);
  bool ApplyLayout(HudLayout&&);
  void AdvanceHud(float seconds,const HudSnapshot& snapshot);
  const HealthTrail& PlayerHealthSignal()const{return playerHealth_;}
  const NavigationRoute& Navigation()const{return navigation_;}
  template<class State> void UpdateCombatFeedback(float dt,const State& simulation) {
    castReceipt_.Update(dt,simulation);
    releaseMeter_.Update(dt,simulation);
    prayer_.Update(dt,simulation);
    worldInteraction_.Update(dt,simulation);
    questActivity_.Update(dt,simulation);
    targetCastReceipt_.Update(dt,simulation);
    counterReceipt_.Update(dt,simulation);
    abilityFeedback_.Update(dt,simulation);
    practice_.Update(dt,simulation);
    damageDirection_.Advance(dt,simulation.Health()>0);
    if(simulation.Health()<=0 || !std::isfinite(dt) || dt<=0 || dt>.25f) return;
    for(std::size_t i=0;i<simulation.VisualEventCount();++i) {
      const auto& event=simulation.VisualEvents()[i];
      if(event.kind==rpg::CombatVisualKind::Hurt && event.actor==0)
        damageDirection_.Hit(event.facing,std::clamp(event.elapsed,0.f,dt));
    }
  }
  void ResetCombatFeedback() { navigation_.Reset();questActivity_.Reset();playerHealth_.Reset();targetHealth_.Reset();damageDirection_.Reset();castReceipt_.Reset();releaseMeter_.Reset();prayer_.Reset();worldInteraction_.Reset();targetCastReceipt_.Reset();counterReceipt_.Reset();abilityFeedback_.Reset();practice_={}; }
  const ComboPractice& Practice()const{return practice_;}
  int PracticeSlot(rpg::ClassId id)const {
    const int skill=practice_.Next();
    if(skill>=0)for(int i=0;i<hotbarSlots;++i)if(HotbarSpell(i,id)==skill)return i;
    return -1;
  }
  const AbilityFeedback& AbilitySignals() const {return abilityFeedback_;}
  const PrayerReceipt& PrayerSignal()const{return prayer_;}
  const ReleaseMeter& ReleaseSignal()const{return releaseMeter_;}
  const TargetCastReceipt& TargetCastSignal() const {return targetCastReceipt_;}
  bool CapturesMovement() const { return panel==Panel::Menu; }
  // Layouts are independent per class and saved with expedition settings.
  std::string SaveHotbars() const;
  std::string OpportunityBindings(const rpg::Simulation& state) const;
  std::string OpportunityBindings(const HudSnapshot& state) const;
  bool LoadHotbars(const std::string& data);
  int HotbarSpell(int slot,rpg::ClassId id) const {
    return slot>=0 && slot<hotbarSlots?hotbars_[rpg::ValidClass(id)?int(id):0][slot]:-1;
  }
  void MoveHotbar(int from,int to,rpg::ClassId id) {
    if(from<0 || from>=hotbarSlots || to<0 || to>=hotbarSlots || !rpg::ValidClass(id)) return;
    std::swap(hotbars_[int(id)][from],hotbars_[int(id)][to]);
  }
  void AssignHotbar(int spell,int to,rpg::ClassId id) {
    if(spell<0 || spell>=int(rpg::spells.size()) || to<0 || to>=hotbarSlots || !rpg::ValidClass(id)) return;
    hotbars_[int(id)][to]=spell;
  }
  void ClearHotbar(int slot,rpg::ClassId id) {
    if(slot>=0 && slot<hotbarSlots && rpg::ValidClass(id)) hotbars_[int(id)][slot]=-1;
  }
  // Central panels share one window; only the Esc menu captures movement.
  Panel panel=Panel::None;
  bool characterOpen=false,inventoryOpen=false;
  int selectedTalent=0;
  SpellFilter spellFilter=SpellFilter::All;
  bool spellDetails=false;
  struct SpellList {
    std::array<int,14> ids{};
    int count=0;
    int Index(int id) const {
      for(int i=0;i<count;++i)if(ids[i]==id)return i;
      return -1;
    }
    bool Contains(int id) const {return Index(id)>=0;}
    int PageStart(int selected) const;
    int Turn(int selected,int direction) const;
  };
  SpellList ListedSpells(rpg::ClassId school,int level,SpellFilter filter) const;
  SpellList ListedSpells(rpg::ClassId school,int level) const {return ListedSpells(school,level,spellFilter);}
  void PlaceSpell(int spell,int slot,rpg::ClassId school,int level);
  void RemoveBinding(int slot,rpg::ClassId school,int level);
  void FilterBook(SpellFilter filter,rpg::ClassId school,int level);
  int selectedSpell=0,lastSpell=0;
  // Manual drag still supports duplicates and replacing a chosen binding.
  bool IsBound(int spell,rpg::ClassId id) const {
    for(int i=0;i<hotbarSlots;++i)if(HotbarSpell(i,id)==spell)return true;
    return false;
  }
  int FreeBinding(int spell,rpg::ClassId id) const {
    if(!rpg::ValidSpell(spell) || !rpg::ValidClass(id) || (spell>7 && !rpg::AdvancedClass(id)))return -1;
    int first=-1;
    for(int i=0;i<hotbarSlots;++i) {
      const int bound=HotbarSpell(i,id);
      if(bound==spell)return -1;
      if(first<0 && bound<0)first=i;
    }
    return first;
  }
  bool confirmTalentReset=false;
  bool loadoutsPage=false;
  bool planningBuild=false;
  int previewBuild=-1,selectedLoadout=0;
  rpg::BuildCommand pendingBuild;
  int questPage=0;
  int journalSelection=-1; // -1 follows the current assignment; otherwise a zero-based chapter.
  bool trophiesOpen=false,trophyBuyback=false,forgeOpen=false;
  rpg::Temper forgeStyle=rpg::Temper::Edge;
  rpg::Quality forgeGrade=rpg::Quality::Count;
  int trophyIndex=-1;
  Item selected=Item::Starter;
  int selectedBag=-1;
  bool fullscreen=true,hasWaypoint=false;
  std::string menuNotice;
  std::string inventoryNotice;
  std::string merchantNotice;
  float noticeTime=0;
  float previewYaw=0;
  FittingRoom fitting;
  int musicVolume=35,effectsVolume=70;
  bool audioAvailable=false;
  rpg::Vec2 waypoint{},pendingWaypoint{};
private:
  int actionBarPercent_=100;
  HealthTrail playerHealth_,targetHealth_;
  DamageDirection damageDirection_;
  CastReceipt castReceipt_;
  ReleaseMeter releaseMeter_;
  PrayerReceipt prayer_;
  WorldInteractionReceipt worldInteraction_;
  NavigationRoute navigation_;
  QuestActivity questActivity_;
  TargetCastReceipt targetCastReceipt_;
  CounterReceipt counterReceipt_;
  AbilityFeedback abilityFeedback_;
  ComboPractice practice_;
  std::array<std::array<int,hotbarSlots>,int(rpg::ClassId::Count)> hotbars_=[] {
    std::array<std::array<int,hotbarSlots>,int(rpg::ClassId::Count)> bars{};
    for(auto& bar:bars) bar={0,1,2,3,4,5,6,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest}) {
      auto& bar=bars[int(id)];bar[8]=8;bar[9]=9;bar[10]=12;bar[11]=13;bar[12]=14;bar[15]=10;bar[16]=11;
    } return bars;
  }();
  rpg::ClassId renderedClass_=rpg::ClassId::Warrior;
  int renderedLevel_=1;
  int dragSpell_=-1,dragHotbar_=-1;
  bool pointerHeld_=false;
  float hoverTime_=0,lastRenderTime_=0;
  float hoverX_=-1,hoverY_=-1;
  std::vector<Region> regions_;
  std::uint64_t renderedState_=~std::uint64_t(0);
  int questTextKey_=-1;
  float renderedWidth_=0,renderedHeight_=0;
  float mouseX_=-100,mouseY_=-100;
  int dragBag_=-1,dragGear_=-1;
  Item dragItem_=Item::None;
  float pressX_=0,pressY_=0;
  bool dragging_=false;
  bool turningHero_=false;
  float pressYaw_=0;
};
}
