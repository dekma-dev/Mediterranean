#include "game/SelectionFrame.h"
#include "engine/Renderer.h"
#include <atomic>
#include <cmath>

namespace ui {
std::uint64_t CharacterSelection::Identity::Next() {
  static std::atomic<std::uint64_t> next{0};return next.fetch_add(1,std::memory_order_relaxed)+1;
}
bool CharacterSelection::ApplyLayout(const SelectionLayout& layout) const {
  if(!layout.measured || page_!=Page::Customize || restyling_ || layout.source!=identity_.value || layout.revision!=revision_ ||
     layout.publication!=publication_ || layout.publication<=appliedPublication_ ||
     layout.width!=width_ || layout.height!=height_ || width_<=0 || height_<=0 || layout.name!=draftName_)return false;
  const auto length=rpg::NameLength(layout.name);
  if(length>=layout.advances.size() || layout.advances[0]!=0)return false;
  for(std::size_t i=0;i<=length;++i)
    if(!std::isfinite(layout.advances[i]) || layout.advances[i]<0 ||
       layout.advances[i]>Bounds(Control::Name).w-20+.01f || (i && layout.advances[i]<layout.advances[i-1]))return false;
  MeasureName(layout.advances);appliedPublication_=layout.publication;return true;
}
void SampleCombo(const StageMotion& motion,const CharacterOutfit& outfit,
                 DirectX::XMFLOAT3 origin,float yaw,CombatEffects& effects) {
  using Kind=rpg::CombatVisualKind;
  effects.Reset();
  const auto sample=motion.Snapshot();
  if(sample.mode!=StageMotion::Mode::Chain || !outfit.weapon)return;
  const auto& seq=sample.sequence;
  const float cs=std::cos(yaw),sn=std::sin(yaw),scale=visual::ModelScale(outfit.model);
  const auto point=[&](DirectX::XMFLOAT3 p) -> DirectX::XMFLOAT3 {
    return {origin.x+scale*(cs*p.x+sn*p.z),origin.y+scale*p.y,origin.z+scale*(cs*p.z-sn*p.x)};
  };
  // Replay only the short live tail, on the take's fixed clock. Pausing,
  // orbiting or seeking never replays audio or advances an emitter.
  int clock=-1;
  const auto advance=[&](int to) {
    if(clock>=0)while(clock<to) {
      const int n=std::min(to-clock,4);
      effects.Advance(float(n)/ComboTimeline::frequency);clock+=n;
    }
    clock=to;
  };
  for(unsigned i=0;i<seq.beats.size();++i) {
    const auto& beat=seq.beats[i];
    const int age=seq.tick-beat.release;
    if(age<0 || age>=ComboTimeline::frequency)continue;
    advance(beat.release);
    const auto& record=motion.Release(i);
    rpg::CombatVisualEvent e;
    e.school=outfit.classId;e.ability=beat.ability;e.heavy=beat.Heavy();
    e.kind=seq.ranged?Kind::SpellCast:e.heavy?Kind::HeavyStrike:Kind::Strike;
    e.position={origin.x,origin.z};e.height=origin.y;e.facing=yaw;
    e.destination={origin.x+sn*1.78f,origin.z+cs*1.78f};e.destinationHeight=1.18f;
    e.flight=float(beat.hit-beat.release)/ComboTimeline::frequency;
    const auto focus=point(record.focus);
    effects.Emit(e,seq.ranged?&focus:nullptr);
    if(!seq.ranged)for(int j=0;j<int(record.blade.size()) && 2*j<=age;++j) {
      advance(beat.release+2*j);
      effects.TrackWeapon(0,point(record.blade[j].root),point(record.blade[j].tip));
    }
  }
  if(clock>=0)advance(seq.tick);
}

void SelectionFrame::Capture(const CharacterSelection& s) {
  ready_=false;
  source_=s.identity_.value;revision_=s.revision_;
  language_=localization::Current();
  const auto& hero=s.Hero();hero_.school=hero.Class();hero_.appearance=hero.Look();hero_.level=hero.Level();
  hero_.health=hero.MaxHealth();hero_.armor=hero.DamageReduction();hero_.nickname=hero.Nickname();
  for(int i=0;i<int(rpg::spells.size());++i) {
    hero_.spells[i]=hero.Spell(i);hero_.cooldowns[i]=hero.AbilityCooldown(i);arts_[i]=s.InspectArt(i);
  }
  stage_=s.PreviewStage();body_=PrepareCharacter(0,0,stage_.outfit,stage_.body);
  // Keep grips, arm targets and the equipped animation. At portrait
  // distance a casting staff or shield can occupy the entire viewport.
  if(s.Screen()==CharacterSelection::Page::Customize && stage_.zoom>.82f &&
     stage_.motion.mode!=StageMotion::Mode::Rest)body_.showHeldItems=false;
  appearancePage_=s.AppearancePage();
  restyling_=s.Restyling();lightPreset_=s.LightPreset();comparing_=s.Comparing();
  status_=s.State();page_=s.Screen();calling_=s.CallingScreen();dress_=s.PreviewDress();school_=s.SelectedClass();
  branch_=s.CallingBranch();talent_=s.InspectedTalent();ability_=s.PreviewAbility();artCount_=s.PreviewArtCount();
  action_=s.PreviewAction();pageAge_=s.PageAge();time_=s.Time();timing_=s.PreviewTiming();
  closeup_=s.Closeup();showcasing_=s.Showcasing();changed_=s.Changed();
  profileOffset_=s.ProfileOffset();profile_=s.SelectedProfile();
  profiles_.resize(s.ProfileCount());
  for(int i=0;i<s.ProfileCount();++i) {
    const auto& from=s.SavedProfile(i);auto& to=profiles_[i];
    to.name=from.name;to.school=from.school;to.level=from.level;to.status=from.status;
  }
  focus_=s.Focus();hover_=s.Hover();hint_=s.Hint();
  for(int i=0;i<=int(Control::None);++i) {
    const auto c=Control(i);controls_[i]={s.Enabled(c),s.Pressed(c),s.Highlight(c)};
  }
  name_=s.DraftName();notice_=s.Notice();editor_=s.NameSelection();
  preparing_=action_>=0 && (hero.ClassInfo().range>3 || ability_==3) && ability_!=2;
  rate_=s.PreviewRate();recovery_=hero.RecoveryCastDuration();
  hasEffects_=bool(s.effects_.value);
  if(stage_.motion.mode==StageMotion::Mode::Chain) {
    // In face close-up, the prop is deliberately hidden. Suppress its
    // moving light and trail too so they cannot cross the portrait.
    stage_.effects=stage_.zoom<.42f;
    hasEffects_=stage_.effects;
    if(hasEffects_)SampleCombo(s.study_,stage_.outfit,{},stage_.yaw,effects_);
  } else if(hasEffects_)effects_=*s.effects_.value;
  // The outgoing dissolve can show a different outfit from the current art.
  // Preserve the current art's attachment pose independently of that stage.
  if(stage_.effects && (preparing_ || hasEffects_)) {
    const auto outfit=s.PreviewOutfit();const auto form=rpg::WeaponFor(school_).form;
    const auto pose=BuildCharacterPose(0,0,outfit.shield,s.PreviewBody(),form,outfit.model);
    sockets_=castfx::FromPose(pose,{0,0,0},s.Yaw(),form,outfit.shield,outfit.weapon,true,outfit.model);sockets_.terrain=false;
  }
  publication_=++s.publication_;ready_=true;
}
void SelectionFrame::RenderEffects(Renderer& renderer) const {
  if(!stage_.effects)return;
  if(stage_.motion.mode==StageMotion::Mode::Chain) {
    const auto& seq=stage_.motion.sequence;
    const auto& beat=seq.beats[seq.Index()];
    if(seq.ranged && seq.tick>=beat.begin && seq.tick<beat.release)
      castfx::PrepareAction(renderer,school_,beat.ability,beat.Heavy(),beat.Time(seq.tick),beat.rate,false,0,sockets_);
  } else if(preparing_)castfx::PrepareAction(renderer,school_,ability_,ability_!=0 && ability_!=7 && ability_!=12,
    action_,rate_,ability_==3,action_/std::max(.001f,recovery_),sockets_);
  if(hasEffects_)effects_.Render(renderer,&sockets_);
}
bool SelectionFrame::Draw(Renderer& renderer,SelectionLayout& result) const {
  result.measured=false;result.source=0;result.revision=0;result.publication=0;
  if(!ready_ || !renderer.FrameActive())return false;
  result.source=source_;result.revision=revision_;result.publication=publication_;
  result.width=renderer.Width();result.height=renderer.Height();result.name=name_;
  const localization::DisplayScope display(language_);
  RenderCharacterSelection(renderer,*this,result);return true;
}
}
