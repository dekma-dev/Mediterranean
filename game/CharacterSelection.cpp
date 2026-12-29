#include "game/CharacterSelection.h"
#include "game/Portraits.h"
#include "game/PreviewMotion.h"
#include "game/ProfileStorage.h"
#include "game/CastEffects.h"
#include "game/CharacterPose.h"
#include <algorithm>
#include <cmath>
#include <chrono>

namespace ui {
namespace {
CharacterSelection::Status ReadProfile(const std::filesystem::path& path,rpg::ClassId id,
    rpg::Simulation& hero,std::string& snapshot) {
  using S=CharacterSelection::Status;
  snapshot.clear();std::string content;const auto read=profile::Read(path,content);
  if(read==profile::ReadResult::Missing) return S::New;
  rpg::Simulation candidate;
  if(read!=profile::ReadResult::Ready || !candidate.Load(content) || (rpg::ValidClass(id) && candidate.Class()!=id)) return S::Unreadable;
  hero=std::move(candidate);snapshot=std::move(content);return S::Saved;
}
}
std::filesystem::path CharacterSelection::Path(rpg::ClassId id) const {
  return id==rpg::ClassId::Warrior?base_:base_.parent_path()/("hero-"+std::to_string(int(id))+".save");
}
std::filesystem::path CharacterSelection::AdditionalPath(int slot) const {
  return base_.parent_path()/(base_.stem().wstring()+L"-character-"+std::to_wstring(slot)+L".save");
}
std::filesystem::path CharacterSelection::AvailablePath() const {
  std::string ignored;
  auto path=Path(class_);
  if(profile::Read(path,ignored)==profile::ReadResult::Missing)return path;
  for(int slot=1;slot<=maxProfiles;++slot) {
    path=AdditionalPath(slot);
    if(profile::Read(path,ignored)==profile::ReadResult::Missing)return path;
  }
  return {};
}
int CharacterSelection::SelectedProfile() const {
  for(int i=0;i<ProfileCount();++i)if(profiles_[i].file==file_)return i;
  return -1;
}
void CharacterSelection::RevealProfile() {
  const int index=SelectedProfile();if(index>=0)profileOffset_=index/profilesPerPage*profilesPerPage;
}
void CharacterSelection::SelectProfile(int index) {
  if(index<0 || index>=ProfileCount())return;
  const auto outgoing=PreviewStage();const bool hadFigure=status_==Status::Saved;
  file_=profiles_[index].file;class_=rpg::ValidClass(profiles_[index].school)?profiles_[index].school:rpg::ClassId::Warrior;
  Refresh(false);RevealProfile();focus_=status_==Status::Saved?Control::Enter:Control::Refresh;
  if(hadFigure && status_==Status::Saved){previousStage_=outgoing;previousStage_.effects=false;stageAge_=0;}
}
void CharacterSelection::CancelGesture() {
  ++revision_;
  if(IsSlider(pressed_))hero_.SetAppearance(look_);
  comparing_=false;
  pressed_=Control::None;rotating_=nameDragging_=false;nameRepeatKey_=0;
  yawGoal_=yaw_;hintAge_=0;rotateHold_=0;rotateControl_=Control::None;rotateRepeated_=false;
}
void CharacterSelection::BeginAppearance(rpg::Appearance look,bool existing) {
  CancelGesture();
  original_=look_=lookHistory_[0]=look;
  lookCursor_=lookLast_=0;
  appearancePage_=0;restyling_=existing;showHeadgear_=false;
  lightPreset_=0;lighting_={};
  notice_.clear();
}
void CharacterSelection::RestoreLook(rpg::Appearance look) {
  if(look.sex!=look_.sex){ResetPreview();stageAge_=1;}
  look_=look;hero_.SetAppearance(look_);audition_.Add(sound::Cue::UiClick);
}
void CharacterSelection::ApplyLook(rpg::Appearance look) {
  if(!look.Valid() || look==look_)return;
  if(lookCursor_+1==lookHistory_.size()) {
    std::move(lookHistory_.begin()+1,lookHistory_.end(),lookHistory_.begin());--lookCursor_;
  }
  lookHistory_[++lookCursor_]=look;lookLast_=lookCursor_;RestoreLook(look);
}
void CharacterSelection::SelectAppearancePage(int page) {
  appearancePage_=page;
  if(page && !study_.Active()) {
    if(showcase_ || actionTime_>=0 || PreviewEffectCount())ResetPreview();
    closeup_=true;zoomGoal_=1;
  }
}
void CharacterSelection::PreviewSlider(float x) {
  const auto r=Bounds(pressed_);const int row=int(pressed_)-int(Control::Slider0);
  const float fraction=std::clamp((x-r.x-5)/(r.w-10),0.f,1.f);
  auto next=look_;
  auto field=rpg::portrait::Bind(next,appearancePage_,row);
  field.value=int(std::lround(field.low+fraction*(field.high-field.low)));
  hero_.SetAppearance(next);
}
void CharacterSelection::StepSlider(Control control,int direction) {
  auto next=look_;
  auto field=rpg::portrait::Bind(next,appearancePage_,int(control)-int(Control::Slider0));
  field.value=std::clamp(field.value+direction,field.low,field.high);
  ApplyLook(next);
}
void CharacterSelection::SaveAppearance() {
  // The preview is the loaded hero. Never create a level-one replacement.
  const auto edited=hero_.Save();
  rpg::Simulation verify;
  if(!verify.Load(edited) || verify.Look()!=look_ || verify.Class()!=class_ || verify.Nickname()!=draftName_) {
    notice_="Could not verify the character. Your original save is safe.";return;
  }
  const auto result=profile::Write(file_,edited,&snapshot_);
  if(result!=profile::WriteResult::Saved) {
    notice_=result==profile::WriteResult::Conflict?"This save has changed. Cancel to reload the latest character.":
      result==profile::WriteResult::Busy?"Another game is saving this character. Try again.":
      "Could not save appearance. Your draft is kept.";
    return;
  }
  SetPage(Page::Roster,Control::Enter);Refresh();
  notice_=snapshot_==edited?"Appearance saved.":"Save changed. Review the hero before entering.";
}
void CharacterSelection::SetPage(Page page,Control focus) {
  stageAge_=1;
  pinnedTalent_=-1;
  if(page==Page::Roster) {
    dress_=Dress::Equipped;restyling_=false;lightPreset_=0;
    closeup_=false;zoomGoal_=0;
  }
  page_=page;focus_=focus;hover_=Control::None;pageAge_=0;highlights_.fill(0);CancelGesture();ResetPreview();
  if(page==Page::Customize)nameEditor_.Place(draftName_,rpg::NameLength(draftName_));
}
void CharacterSelection::ReadSlots() {
  profiles_.clear();
  const auto inspect=[&](const std::filesystem::path& path,rpg::ClassId expected) {
    Profile entry;entry.file=path;entry.school=expected;std::string content;
    const auto read=profile::Read(path,content);
    if(read==profile::ReadResult::Missing){entry.status=Status::New;return entry;}
    if(read==profile::ReadResult::Ready) {
      rpg::Simulation hero;
      if(hero.Load(content) && (!rpg::ValidClass(expected) || hero.Class()==expected))
        {entry.status=Status::Saved;entry.name=hero.Nickname();entry.school=hero.Class();entry.level=hero.Level();}
    }
    return entry;
  };
  for(int i=0;i<int(slots_.size());++i) {
    auto entry=inspect(Path(rpg::ClassId(i)),rpg::ClassId(i));auto& slot=slots_[i];
    slot={entry.status,entry.name,entry.level};
    if(entry.status!=Status::New)profiles_.push_back(std::move(entry));
  }
  for(int slot=1;slot<=maxProfiles;++slot) {
    const auto path=AdditionalPath(slot);std::error_code error;
    if(!std::filesystem::exists(path,error))continue;
    auto entry=inspect(path,rpg::ClassId::Count);
    if(entry.status!=Status::New)profiles_.push_back(std::move(entry));
  }
  profileOffset_=std::min(profileOffset_,std::max(0,(ProfileCount()-1)/profilesPerPage)*profilesPerPage);
}
void CharacterSelection::Open(const std::filesystem::path& file,rpg::ClassId selected,const std::filesystem::path& preferred) {
  base_=file;file_=file;class_=int(selected)>=0 && selected<rpg::ClassId::Count?selected:rpg::ClassId::Warrior;
  draftName_.clear();BeginAppearance({},false);
  nameEditor_={};measuredName_.clear();nameAdvances_.fill(0);
  dress_=Dress::Equipped;
  draftFile_.clear();profileOffset_=0;
  appearanceSeed_=static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count());
  callingView_=CallingView::Overview;branch_=0;
  file_=preferred.empty()?Path(class_):preferred;
  time_=yaw_=width_=height_=zoom_=zoomGoal_=0;closeup_=false;ResetPreview();SetPage(Page::Roster,Control::Enter);Refresh();
  if(preferred.empty() && status_==Status::New && !profiles_.empty()) {
    const auto ready=std::find_if(profiles_.begin(),profiles_.end(),[](const Profile& entry){return entry.status==Status::Saved;});
    SelectProfile(ready==profiles_.end()?0:int(ready-profiles_.begin()));stageAge_=1;
  }
  focus_=status_==Status::Saved?Control::Enter:status_==Status::New?Control::Create:Control::Refresh;
}
void CharacterSelection::Refresh(bool rescan) {
  stageAge_=1;
  CancelGesture();ResetPreview();changed_=false;notice_.clear();if(rescan)ReadSlots();
  hero_=rpg::Simulation{};hero_.CreateCharacter(class_,rpg::DescribeClass(class_).title);
  auto expected=rpg::ClassId::Count;
  for(int id=0;id<int(rpg::ClassId::Count);++id)if(file_==Path(rpg::ClassId(id))){expected=rpg::ClassId(id);break;}
  status_=ReadProfile(file_,expected,hero_,snapshot_);
  if(status_==Status::Saved)class_=hero_.Class();
  if(!rescan) {
    // Selection validates the clicked file, not every other campaign again.
    // Opening, explicit Refresh, creation and entry still rescan the roster.
    if(status_==Status::New)status_=Status::Unreadable;
    const int index=SelectedProfile();
    if(index>=0){auto& entry=profiles_[index];entry.status=status_;entry.name=status_==Status::Saved?hero_.Nickname():"";
      if(status_==Status::Saved){entry.school=class_;entry.level=hero_.Level();}}
  }
  RevealProfile();
}
void CharacterSelection::PreviewDraft() {
  auto name=draftName_;while(!name.empty() && name.back()==' ') name.pop_back();
  hero_.CreateCharacter(class_,rpg::ValidCharacterName(name)?name:rpg::DescribeClass(class_).title,look_);
}
void CharacterSelection::PickName(float x,bool extend) {
  const auto length=rpg::NameLength(draftName_);std::size_t position=length;
  if(measuredName_==draftName_) {
    x-=Bounds(Control::Name).x+10;
    for(std::size_t i=0;i<length;++i)if(x<(nameAdvances_[i]+nameAdvances_[i+1])*.5f){position=i;break;}
  }
  nameEditor_.Place(draftName_,position,extend);
}
int CharacterSelection::InspectedTalent() const {
  if(page_!=Page::Class || callingView_!=CallingView::Talents)return -1;
  const auto hint=Hint();
  if(hint>=Control::Talent0 && hint<=Control::Talent5)return (int(hint)-int(Control::Talent0))*3+branch_;
  return pinnedTalent_;
}
Rect CharacterSelection::Bounds(Control control) {
  if(control>=Control::StudyQuick && control<=Control::StudyChain)
    return {441+102.f*(int(control)-int(Control::StudyQuick)),565,99,29};
  if(control>=Control::Beat0 && control<=Control::Beat2)
    return {340,209+79.f*(int(control)-int(Control::Beat0)),59,59};
  if(control>=Control::StudyRest && control<=Control::StudyHelm)
    return {336+70.f*(int(control)-int(Control::StudyRest)-(control>=Control::StudyHold?4:0)),81,68,30};
  if(control==Control::StudyMoment)return {336,565,100,29};
  if(control==Control::StudySlow)return {853,565,111,29};
  if(control==Control::StudySeek)return {336,112,630,16};
  if(IsSlider(control))return {1009,250+48.f*(int(control)-int(Control::Slider0)),132,24};
  if(control>=Control::LightHall && control<=Control::LightFire)return {34+94.f*(int(control)-int(Control::LightHall)),488,90,34};
  if(control==Control::IrisDetail || control==Control::Pigments)return {1009,537,238,36};
  if(control>=Control::Colors && control<=Control::Groom) {
    int i=int(control)-int(Control::Colors);
    return {1007+49.f*(i%5),151+35.f*(i/5),47,32};
  }
  if(control>=Control::Preset0 && control<=Control::Neutral) {
    int i=int(control)-int(Control::Preset0);
    return {34+94.f*(i%3),140+43.f*(i/3),90,38};
  }
  if(control>=Control::Detail0Minus && control<=Control::Detail6Plus) {
    const int n=int(control)-int(Control::Detail0Minus);return {n%2?1220.f:1144.f,238.f+(n/2)*48,30,30};
  }
  if(control==Control::AppearancePrevious)return {1008,588,32,32};
  if(control==Control::AppearanceNext)return {1218,588,32,32};
  if(control>=Control::Profile0 && control<=Control::Profile7)return {1004,112+56.f*(int(control)-int(Control::Profile0)),244,52};
  if(control>=Control::Talent0 && control<=Control::Talent5) {
    const int row=int(control)-int(Control::Talent0);
    return {row==1?57.f:row==2?239.f:148.f,326+64.f*(row<=2?std::min(row,1):row-1),52,42};
  }
  if(control>=Control::Dress0 && control<=Control::Dress2) return {472+42.f*(int(control)-int(Control::Dress0)),608,38,38};
  if(control>=Control::Overview && control<=Control::Talents) return {34+94.f*(int(control)-int(Control::Overview)),236,90,30};
  if(control>=Control::Art0 && control<=Control::Art13) {
    const int n=int(control)-int(Control::Art0);return {34+40.f*(n%7),280+44.f*(n/7),38,42};
  }
  if(control>=Control::Branch0 && control<=Control::Branch2) return {34+94.f*(int(control)-int(Control::Branch0)),280,90,30};
  if(control>=Control::Skin0 && control<=Control::Dye4) {
    const int n=int(control)-int(Control::Skin0);
    return {1047+33.f*(n%5),278+86.f*(n/5),30,22};
  }
  if(control>=Control::Class0 && control<=Control::Class10) return {1004,112+44.f*(int(control)-int(Control::Class0)),244,42};
  switch(control) {
  case Control::Restyle:return {34,468,280,42};
  case Control::Compare:return {34,534,278,35};
  case Control::RedoAppearance:return {436,650,44,44};
  case Control::Male:return {1008,108,116,38};case Control::Female:return {1132,108,116,38};
  case Control::PreviousProfiles:return {1004,578,38,32};case Control::NextProfiles:return {1210,578,38,32};
  case Control::RandomAppearance:return {332,650,44,44};case Control::UndoAppearance:return {384,650,44,44};
  case Control::Name:return {34,316,280,40};
  case Control::Hero:return {34,182,280,128};
  case Control::Create:return {34,526,280,44};
  case Control::Next:case Control::Confirm:case Control::Enter:return {1044,648,204,48};
  case Control::Back:case Control::Refresh:return {32,654,130,38};
  case Control::Cancel:case Control::Quit:return {174,654,130,38};
  case Control::Left:return {422,608,36,38};
  case Control::Right:return {812,608,36,38};
  case Control::Closeup:return {616,608,38,38};
  case Control::Pose:return {660,608,38,38};
  case Control::ResetView:return {748,608,38,38};
  case Control::Showcase:return {704,608,38,38};
  case Control::Replay:return {34,604,136,32};
  case Control::Stop:return {178,604,136,32};
  case Control::SkinLeft:return {1150,240,32,32};case Control::SkinRight:return {1220,240,32,32};
  case Control::HairLeft:return {1150,326,32,32};case Control::HairRight:return {1220,326,32,32};
  case Control::DyeLeft:return {1150,412,32,32};case Control::DyeRight:return {1220,412,32,32};
  default:return {};
  }
}
bool CharacterSelection::Enabled(Control control) const {
  if(control>=Control::StudyQuick && control<=Control::StudyChain)
    return page_==Page::Customize && PreviewOutfit().weapon && PreviewWeapon(class_).style>=0;
  if(control>=Control::Beat0 && control<=Control::Beat2)
    return page_==Page::Customize && study_.Snapshot().mode==StageMotion::Mode::Chain;
  if(control==Control::StudyMoment || control==Control::StudySlow)return page_==Page::Customize && study_.Active();
  if(control==Control::StudyAttack)return page_==Page::Customize && PreviewOutfit().weapon;
  if(control>=Control::StudyRest && control<=Control::StudySeek)
    return page_==Page::Customize && ((control!=Control::StudyHold && control!=Control::StudySeek) || study_.Active());
  if(control==Control::Restyle)return page_==Page::Roster && status_==Status::Saved && !snapshot_.empty();
  if(control==Control::Compare)return page_==Page::Customize && look_!=original_;
  if(control==Control::RedoAppearance)return page_==Page::Customize && lookCursor_<lookLast_;
  if(control==Control::Pigments)return page_==Page::Customize && (appearancePage_==0 || appearancePage_==11);
  if(control==Control::IrisDetail)return page_==Page::Customize && (appearancePage_==4 || appearancePage_==10);
  if(control>=Control::LightHall && control<=Control::Neutral)return page_==Page::Customize;
  if(IsSlider(control)) {
    const int row=int(control)-int(Control::Slider0);
    if(page_!=Page::Customize || row>=rpg::portrait::Rows(appearancePage_,look_.sex))return false;
    auto current=look_;
    return rpg::portrait::Bind(current,appearancePage_,row).Slider();
  }
  if(control==Control::AppearancePrevious || control==Control::AppearanceNext)return page_==Page::Customize;
  if(control>=Control::Detail0Minus && control<=Control::Detail6Plus)return page_==Page::Customize && appearancePage_>0 &&
    (int(control)-int(Control::Detail0Minus))/2<rpg::portrait::Rows(appearancePage_,look_.sex);
  if((control>=Control::Skin0 && control<=Control::Dye4) || (control>=Control::SkinLeft && control<=Control::DyeRight))
    return page_==Page::Customize && appearancePage_==0;
  if(control==Control::Male || control==Control::Female)return page_==Page::Customize;
  if(control==Control::None) return false;
  if(control>=Control::Profile0 && control<=Control::Profile7)return page_==Page::Roster && profileOffset_+int(control)-int(Control::Profile0)<ProfileCount();
  if(control==Control::PreviousProfiles || control==Control::NextProfiles)return page_==Page::Roster &&
    (control==Control::PreviousProfiles?profileOffset_>0:profileOffset_+profilesPerPage<ProfileCount());
  if(control==Control::RandomAppearance || control==Control::UndoAppearance)return page_==Page::Customize &&
    (control==Control::RandomAppearance || lookCursor_>0);
  if(control>=Control::Talent0 && control<=Control::Talent5)return page_==Page::Class && callingView_==CallingView::Talents;
  if(control==Control::Replay || control==Control::Stop)
    return page_==Page::Class && callingView_==CallingView::Arts &&
      (control==Control::Replay || actionTime_>=0 || showcase_ || PreviewEffectCount()>0);
  if((control>=Control::Dress0 && control<=Control::Dress2) || control==Control::Showcase)
    return page_!=Page::Roster || status_!=Status::Unreadable;
  if(control>=Control::Overview && control<=Control::Talents) return page_==Page::Class;
  if(control>=Control::Art0 && control<=Control::Art13) return page_==Page::Class && callingView_==CallingView::Arts && int(control)-int(Control::Art0)<PreviewArtCount();
  if(control>=Control::Branch0 && control<=Control::Branch2) return page_==Page::Class && callingView_==CallingView::Talents;
  if(control==Control::Closeup || control==Control::Pose || control==Control::ResetView)
    return page_!=Page::Roster || status_!=Status::Unreadable;
  if(control>=Control::Skin0 && control<=Control::Dye4) return page_==Page::Customize;
  if(control==Control::Left || control==Control::Right) return page_!=Page::Roster || status_!=Status::Unreadable;
  if(control>=Control::Class0 && control<=Control::Class10) return page_==Page::Class;
  if(page_==Page::Roster) {
    if(control==Control::Enter || control==Control::Hero) return status_==Status::Saved;
    if(control==Control::Refresh || control==Control::Quit) return true;
    if(control==Control::Create) return ProfileCount()<maxProfiles;
    return false;
  }
  if(control==Control::Back)return !restyling_;
  if(control==Control::Cancel)return true;
  if(page_==Page::Class) return control==Control::Next && ProfileCount()<maxProfiles;
  if(control==Control::Name)return !restyling_;
  if(restyling_)return control==Control::Confirm && look_!=original_;
  return control==Control::Confirm && rpg::ValidCharacterName(draftName_) && ProfileCount()<maxProfiles;
}
void CharacterSelection::CreateProfile() {
  PreviewDraft();notice_.clear();ReadSlots();
  if(ProfileCount()>=maxProfiles){notice_="The character roster is full. Your draft is kept.";return;}
  if(draftFile_.empty())draftFile_=AvailablePath();
  const auto result=draftFile_.empty()?profile::WriteResult::Error:profile::Write(draftFile_,hero_.Save());
  if(result!=profile::WriteResult::Saved) {
    if(result==profile::WriteResult::Conflict){ReadSlots();draftFile_.clear();}
    notice_=result==profile::WriteResult::Conflict?"Another character was created. Your draft is kept; press Create again.":
      result==profile::WriteResult::Busy?"Another game is saving this class. Your draft is kept; try again.":
      "Could not save this character. Your draft is kept; try again.";
    return;
  }
  file_=draftFile_;draftFile_.clear();
  SetPage(Page::Roster,Control::Enter);Refresh();
  notice_=status_==Status::Saved?"Character created. Select Enter World to begin.":"Character saved, but unreadable. Refresh to check it.";
}
CharacterSelection::Action CharacterSelection::Activate(Control control) {
  if(!Enabled(control)) return Action::None;
  if(control>=Control::StudyRest && control<=Control::StudySeek) {
    if(control<=Control::StudyChain) {
      ResetPreview();
      const auto outfit=PreviewOutfit();
      study_.Start(StageMotion::Mode(int(control)-int(Control::StudyRest)),class_,outfit.weapon,outfit.model,outfit.boots,outfit.shield);
      if(study_.Active()){closeup_=control==Control::StudyExpression;zoomGoal_=closeup_?1.f:0.f;}
    } else if(control==Control::StudyHold || control==Control::StudySeek)study_.Hold();
    else if(control==Control::StudyMoment || (control>=Control::Beat0 && control<=Control::Beat2)) {
      const auto v=study_.Snapshot();
      float target=v.moment;
      if(v.MarkerCount()>1) {
        int index=0;
        if(control!=Control::StudyMoment)index=int(control)-int(Control::Beat0);
        else while(index<v.MarkerCount() && v.Marker(index)<=v.phase+.0001f)++index;
        target=v.Marker(index%v.MarkerCount());
      }
      study_.Seek(target,class_,PreviewOutfit().weapon);
      focus_=Control::StudySeek;
    } else if(control==Control::StudySlow)study_.Slow();
    else if(control==Control::StudyHelm)showHeadgear_=!showHeadgear_;
    else {closeup_=false;zoomGoal_=zoomGoal_==.52f?0.f:.52f;}
    stageAge_=1;audition_.Add(sound::Cue::UiClick);return Action::None;
  }
  if(control>=Control::LightHall && control<=Control::LightFire) {
    lightPreset_=int(control)-int(Control::LightHall);audition_.Add(sound::Cue::UiClick);return Action::None;
  }
  if(control>=Control::Preset0 && control<=Control::Neutral) {
    auto next=rpg::Appearance{};
    next.sex=look_.sex;next.dye=look_.dye;next.hideHelm=look_.hideHelm;next.hideCloak=look_.hideCloak;
    if(control!=Control::Neutral)next=rpg::portrait::Preset(next.sex,int(control)-int(Control::Preset0)).Apply(next);
    ApplyLook(next);SelectAppearancePage(7);return Action::None;
  }
  if(control>=Control::Colors && control<=Control::Groom) {
    SelectAppearancePage(int(control)-int(Control::Colors));return Action::None;
  }
  if(control==Control::Pigments) {
    SelectAppearancePage(appearancePage_==11?0:11);return Action::None;
  }
  if(control==Control::IrisDetail) {
    SelectAppearancePage(appearancePage_==4?10:4);return Action::None;
  }
  if(control>=Control::Profile0 && control<=Control::Profile7){SelectProfile(profileOffset_+int(control)-int(Control::Profile0));return Action::None;}
  if(control==Control::PreviousProfiles || control==Control::NextProfiles) {
    profileOffset_+=control==Control::PreviousProfiles?-profilesPerPage:profilesPerPage;CancelGesture();return Action::None;
  }
  if(control==Control::Left || control==Control::Right || control==Control::Closeup || control==Control::ResetView ||
     (control>=Control::Dress0 && control<=Control::Dress2))stageAge_=1;
  if(control>=Control::Dress0 && control<=Control::Dress2) {
    const bool armed=PreviewOutfit().weapon;
    dress_=Dress(int(control)-int(Control::Dress0));
    const auto fitted=PreviewOutfit();
    if(!study_.Active() || armed!=fitted.weapon)ResetPreview();
    else study_.Refit(class_,armed,fitted.boots,fitted.shield);
    audition_.Add(sound::Cue::UiClick);return Action::None;
  }
  if(control>=Control::Overview && control<=Control::Talents) {
    callingView_=CallingView(int(control)-int(Control::Overview));pinnedTalent_=-1;CancelGesture();return Action::None;
  }
  if(control>=Control::Branch0 && control<=Control::Branch2) {branch_=int(control)-int(Control::Branch0);pinnedTalent_=-1;CancelGesture();return Action::None;}
  if(control>=Control::Talent0 && control<=Control::Talent5) {
    const int talent=(int(control)-int(Control::Talent0))*3+branch_;
    pinnedTalent_=pinnedTalent_==talent?-1:talent;audition_.Add(sound::Cue::UiClick);return Action::None;
  }
  if(control>=Control::Art0 && control<=Control::Art13) {
    showcase_=false;
    StartPreview(previewArts[int(control)-int(Control::Art0)]);return Action::None;
  }
  if(control>=Control::Class0 && control<=Control::Class10) {
    pinnedTalent_=-1;
    const bool changed=class_!=rpg::ClassId(int(control)-int(Control::Class0));
    const auto outgoing=PreviewStage();const bool hadFigure=status_!=Status::Unreadable;
    ResetPreview();
    class_=rpg::ClassId(int(control)-int(Control::Class0));draftFile_.clear();
    PreviewDraft();status_=Status::New;focus_=Enabled(Control::Next)?Control::Next:control;if(changed)QueueIntroduction();
    if(changed && hadFigure && status_!=Status::Unreadable) {
      previousStage_=outgoing;previousStage_.effects=false;stageAge_=0;
    }
    return Action::None;
  }
  switch(control) {
  case Control::RandomAppearance: {
    appearanceSeed_=appearanceSeed_*1664525u+1013904223u;
    constexpr int n=rpg::Appearance::count,combinations=n*n*n;
    const int current=look_.skin*n*n+look_.hair*n+look_.dye;
    const int next=(current+1+int(appearanceSeed_%(combinations-1)))%combinations;
    auto look=look_;look.pigments.fill(0);look.skin=next/(n*n);look.hair=(next/n)%n;look.dye=next%n;
    const auto random=[&](unsigned n){appearanceSeed_=appearanceSeed_*1664525u+1013904223u;return int((appearanceSeed_>>8)%n);};
    look.hairstyle=random(7);look.iris=random(3);look.eyeColor=random(5);look.age=20+random(61);
    for(int& v:look.face)v=(random(13)-6)*10;
    for(int& v:look.sculpt)v=(random(11)-5)*9;
    look.portrait=1+random(5);look.secondPortrait=1+(look.portrait+random(4))%5;
    look.mix=random(51);look.planes=65+random(36);look.brows=1+random(3);
    look.beard=look.sex==rpg::Sex::Male?random(4):0;
    look.moustache=look.sex==rpg::Sex::Male?random(3):0;
    look.freckles=random(71);look.weathering=random(66);look.rouge=random(51);look.lipTint=random(60);
    ApplyLook(look);break;
  }
  case Control::Male:case Control::Female: {
    auto next=look_;next.sex=control==Control::Female?rpg::Sex::Female:rpg::Sex::Male;
    // Keep a named portrait paired across both models. Once any manual edit
    // changes its likeness, carry the actual edits through the switch.
    if(next.sex!=look_.sex)for(int i=0;i<5;++i)
      if(rpg::portrait::Preset(look_.sex,i).Apply(look_)==look_){
        next=rpg::portrait::Preset(next.sex,i).Apply(next);break;
      }
    ApplyLook(next);break;
  }
  case Control::AppearancePrevious:case Control::AppearanceNext:
    SelectAppearancePage((appearancePage_+(control==Control::AppearanceNext?1:rpg::portrait::pages-1))%rpg::portrait::pages);
    break;
  case Control::UndoAppearance:
    RestoreLook(lookHistory_[--lookCursor_]);break;
  case Control::RedoAppearance:
    RestoreLook(lookHistory_[++lookCursor_]);break;
  case Control::Replay:showcase_=false;StartPreview(rpg::ValidSpell(previewAbility_)?previewAbility_:0);break;
  case Control::Stop:
    // Cancel sound/effects immediately, but let both body controllers settle
    // through their normal interrupted-action blend on subsequent updates.
    introduction_=-1;automaticPreview_=showcase_=false;previewFinished_=false;
    actionTime_=-1;released_=false;showcaseRest_=0;audition_.Reset();
    contactRemaining_=-1;
    if(effects_.value)effects_->Reset();
    break;
  case Control::Closeup:closeup_=!closeup_;zoomGoal_=closeup_?1.f:0.f;break;
  case Control::Pose:showcase_=false;StartPreview(automaticPreview_?0:previewAbility_==0?1:previewAbility_==1?5:previewAbility_==5?6:previewAbility_==6?7:0);break;
  case Control::Showcase:
    if(showcase_)ResetPreview();
    else {showcase_=true;showcaseStep_=0;showcaseRest_=0;StartPreview(0);}
    break;
  case Control::ResetView:showHeadgear_=false;closeup_=false;zoomGoal_=0;yaw_=yawGoal_=0;dress_=Dress::Equipped;ResetPreview();break;
  case Control::Name:break;
  case Control::Hero:focus_=Control::Enter;break;
  case Control::Enter: {
    const auto previous=snapshot_;Refresh();
    if(status_!=Status::Saved || snapshot_!=previous) {changed_=true;break;}
    return Action::Enter;
  }
  case Control::Create:
    ReadSlots();
    if(ProfileCount()>=maxProfiles){notice_="The character roster is full. Your draft is kept.";break;}
    rosterClass_=class_;draftFile_.clear();callingView_=CallingView::Overview;
    BeginAppearance(rpg::portrait::all[0].Apply({}),false);draftName_.clear();PreviewDraft();status_=Status::New;SetPage(Page::Class,Control::Next);QueueIntroduction();break;
  case Control::Restyle:
    rosterClass_=class_;draftFile_.clear();draftName_=hero_.Nickname();
    BeginAppearance(hero_.Look(),true);SetPage(Page::Customize,Control::Features);
    SelectAppearancePage(1);break;
  case Control::Next:
    ReadSlots();
    if(ProfileCount()>=maxProfiles){notice_="The character roster is full. Your draft is kept.";break;}
    draftFile_=AvailablePath();
    notice_.clear();PreviewDraft();SetPage(Page::Customize,Control::Name);break;
  case Control::Confirm:if(restyling_)SaveAppearance();else CreateProfile();break;
  case Control::Cancel:class_=rosterClass_;draftFile_.clear();SetPage(Page::Roster,restyling_?Control::Enter:Control::Create);Refresh();break;
  case Control::Back:
    if(page_==Page::Customize) {draftFile_.clear();ReadSlots();SetPage(Page::Class,Control::Next);notice_.clear();}
    else {class_=rosterClass_;draftFile_.clear();SetPage(Page::Roster,Control::Create);Refresh();}
    break;
  case Control::Refresh:Refresh();break;
  case Control::Quit:return Action::Quit;
  case Control::Left:yawGoal_=std::remainder(yawGoal_-.4f,6.2831853f);break;
  case Control::Right:yawGoal_=std::remainder(yawGoal_+.4f,6.2831853f);break;
  default:
    if(control>=Control::Skin0 && control<=Control::Dye4) {
      const int n=int(control)-int(Control::Skin0);
      auto next=look_;(n<5?next.skin:n<10?next.hair:next.dye)=n%5;
      if(n<10)next.pigments[n/5]=0;
      ApplyLook(next);
    }
    if(control>=Control::Detail0Minus && control<=Control::Detail6Plus) {
      const int n=int(control)-int(Control::Detail0Minus),row=n/2,dir=n%2?1:-1;
      auto next=look_;
      auto field=rpg::portrait::Bind(next,appearancePage_,row);
      const int step=field.low<0?10:field.Slider()?5:1;
      field.value=std::clamp(field.value+dir*step,field.low,field.high);
      if(&field.value==&next.eyeColor)next.pigments[rpg::Appearance::Iris]=0;
      if(&field.value==&next.otherEye)next.pigments[rpg::Appearance::SecondIris]=0;
      ApplyLook(next);
    }
    if(control>=Control::SkinLeft && control<=Control::DyeRight) {
      const int offset=int(control)-int(Control::SkinLeft);
      auto next=look_;int& choice=offset<2?next.skin:offset<4?next.hair:next.dye;
      if(offset<4)next.pigments[offset/2]=0;
      choice=(choice+(offset%2?1:-1)+rpg::Appearance::count)%rpg::Appearance::count;ApplyLook(next);
    }
    break;
  }
  return Action::None;
}
void CharacterSelection::ResetPreview() {
  study_.Reset();
  hairMotion_.Reset();
  contactRemaining_=-1;previewContacts_=0;previewContact_={};
  previewFinished_=false;
  introduction_=-1;automaticPreview_=false;
  showcase_=false;showcaseRest_=0;audition_.Reset();
  actionTime_=-1;previewAbility_=-1;released_=false;previewController_.Reset();previewWeapon_={};if(effects_.value)effects_->Reset();
}
void CharacterSelection::QueueIntroduction() {
  // A single entrance, not an unattended loop. Only the four current focus
  // classes have a reviewed introduction; ordinary roster entry stays quiet.
  if(class_==rpg::ClassId::Warrior || class_==rpg::ClassId::Scout ||
     class_==rpg::ClassId::Mage || class_==rpg::ClassId::Priest) introduction_=.55f;
}
void CharacterSelection::StartPreview(int ability) {
  study_.Reset();
  contactRemaining_=-1;previewContacts_=0;previewContact_={};
  previewFinished_=false;
  stageAge_=1;
  introduction_=-1;automaticPreview_=false;
  closeup_=false;zoomGoal_=0;previewAbility_=ability;actionTime_=0;released_=false;
  effects_->Reset();previewWeapon_.last=-1;
  audition_.Reset();
  audition_.preparing=ability==3?hero_.RecoveryCastDuration()>0:ability!=2 && hero_.ClassInfo().range>3;
  if(audition_.preparing)audition_.Add(sound::PreparationCue(class_,ability));
  if(ability==2)audition_.Add(sound::Cue::Dash);
}
float CharacterSelection::PreviewRate() const {
  return ArtRate(previewAbility_);
}
float CharacterSelection::ArtRate(int ability) const {
  return ability==2 || ability==3?1.f:ability>=8?rpg::AdvancedRate(class_,ability):
    rpg::ClassAttackRate(class_,ability!=0 && ability!=7 && ability!=12)*
      (ability==7?.85f:ability==6?.7f:ability==5?.8f:1.f);
}
CharacterSelection::ArtDetails CharacterSelection::InspectArt(int ability) const {
  if(!rpg::ValidSpell(ability))return {};
  const auto spell=hero_.Spell(ability);
  if(ability==2 || ability==3)return {spell.contact,std::max(0.f,spell.recovery-spell.contact),false};
  const bool heavy=ability!=0 && ability!=7 && ability!=12,ranged=hero_.ClassInfo().range>3;
  const float rate=ArtRate(ability),windup=(ranged?combat::StrokeStart(heavy):combat::Contact(heavy))/rate;
  return {windup,std::max(0.f,combat::Duration(heavy)/rate-windup),ranged,
    ranged?(combat::Contact(heavy)-combat::StrokeStart(heavy))/rate:0.f};
}
float CharacterSelection::PreviewDuration() const {
  return previewAbility_==2?.50f:previewAbility_==3?hero_.RecoveryCastDuration()+.42f:
    animation::ActionDuration(PreviewHeavy()?animation::ActionClip::Heavy:animation::ActionClip::Basic);
}
float CharacterSelection::PreviewRelease() const {
  return previewAbility_==2?.12f:previewAbility_==3?hero_.RecoveryCastDuration():
    hero_.ClassInfo().range>3?combat::StrokeStart(PreviewHeavy()):combat::Contact(PreviewHeavy());
}
CharacterSelection::ArtTiming CharacterSelection::PreviewTiming() const {
  const float duration=PreviewDuration(),release=PreviewRelease();
  const float follow=std::min(duration,release+(previewAbility_==2?.22f:.09f));
  ArtTiming view;view.release=release/duration;view.follow=follow/duration;
  view.progress=previewFinished_?1.f:actionTime_<0?0.f:std::clamp(actionTime_/duration,0.f,1.f);
  view.phase=previewFinished_?"Demonstration complete":actionTime_<0?"Ready to demonstrate":
    actionTime_<release?"Preparation":actionTime_<follow?"Release":"Recovery";
  return view;
}
CharacterOutfit CharacterSelection::PreviewOutfit() const {
  auto outfit=CharacterOutfit::From(hero_.Items(),class_,comparing_?original_:hero_.Look());
  if(page_==Page::Customize)outfit.helm=showHeadgear_;
  if(dress_==Dress::Equipped)return outfit;
  // Reuse real interchangeable pieces without granting items or modifying a save.
  outfit.pieces={};
  const bool veteran=dress_==Dress::Veteran;
  outfit.weapon=outfit.tunic=outfit.trousers=outfit.boots=outfit.belt=true;
  outfit.armor=outfit.rewardWeapon=outfit.shoulders=outfit.gloves=outfit.cloak=veteran;
  outfit.helm=page_==Page::Customize && showHeadgear_;
  outfit.shield=veteran && (class_==rpg::ClassId::Warrior || class_==rpg::ClassId::Paladin);
  return outfit;
}
CharacterSelection::StageView CharacterSelection::PreviewStage() const {
  // Hold only presentation data for the brief outgoing dissolve. Profiles,
  // inventory and live simulation are never copied into a second hero.
  if(stageAge_<.10f) {
    auto view=previousStage_;view.opacity*=1-combat::Smooth(stageAge_/.10f);return view;
  }
  return {class_,PreviewOutfit(),PreviewBody(),yaw_,zoom_,combat::Smooth((stageAge_-.10f)/.22f),(!study_.Active() || study_.Snapshot().mode==StageMotion::Mode::Chain),lighting_,study_.Snapshot()};
}
animation::Sample CharacterSelection::PreviewBody() const {
  if(study_.Active())return study_.Pose();
  auto pose=animation::Idle(time_);pose.action=previewController_.pose;
  pose.hair=hairMotion_.Pose();
  PreviewWeapon(class_).Apply(pose,previewWeapon_,time_,PreviewOutfit().weapon);
  if(actionTime_>=0 && previewAbility_!=2 && previewAbility_!=3 && !animation::RangedClass(class_)) {
    pose.attackSeconds=actionTime_;pose.heavyAttack=PreviewHeavy();
  }
  if(actionTime_>=0 && previewAbility_==2) {
    pose.dashPhase=std::clamp(actionTime_/.34f,0.f,1.f);pose.dash=motion::DashSpeed(pose.dashPhase);
    pose.dashBrake=animation::DashBrake(pose.dashPhase)*(1-animation::SmoothStep((actionTime_-.34f)/.16f));
    pose.retreat=hero_.RetreatMobility();
  }
  if(actionTime_>=0 && previewAbility_==3 && class_==rpg::ClassId::Warrior) {
    pose.cast=animation::Gesture(actionTime_,.18f,.72f);
    pose.clash.guard=animation::SmoothStep(actionTime_/.18f)*(1-animation::SmoothStep((actionTime_-.42f)/.26f));
  }
  return pose;
}
CharacterSelection::Action CharacterSelection::Update(float seconds,const Input& input,float wheel) {
  ++revision_;
  audition_.ClearFrame();
  if(!input.Focused()) {CancelGesture();ResetPreview();stageAge_=1;hover_=Control::None;return Action::None;}
  if(!std::isfinite(seconds))seconds=0;
  time_=std::fmod(time_+std::clamp(seconds,0.f,.05f),600.f);
  const float uiSeconds=std::clamp(seconds,0.f,.05f);
  stageAge_=std::min(1.f,stageAge_+uiSeconds);
  pageAge_=std::min(1.f,pageAge_+uiSeconds);
  for(int i=0;i<int(Control::None);++i) {
    const auto control=Control(i);const float goal=Enabled(control) && (hover_==control || focus_==control)?1.f:0.f;
    highlights_[i]+=(goal-highlights_[i])*(1-std::exp(-14.f*uiSeconds));
  }
  const float dt=std::clamp(seconds,0.f,.05f);
  yaw_=std::remainder(yaw_+std::remainder(yawGoal_-yaw_,6.2831853f)*-std::expm1(-12.f*dt),6.2831853f);
  if(study_.Active()) {
    const auto previous=study_.Snapshot();
    study_.Update(dt,class_,PreviewOutfit().weapon);
    if(previous.reply>0 && !previous.held) {
      const float phase=study_.Snapshot().phase;
      if(previous.phase<previous.moment && phase>=previous.moment)audition_.Add(sound::Cue::ShieldBlock);
      if(previous.phase<previous.reply && phase>=previous.reply)audition_.Add(sound::Cue::Strike);
    }
    if(previous.mode==StageMotion::Mode::Chain && !previous.held) {
      const auto sequence=study_.Snapshot().sequence;
      for(const auto& beat:sequence.beats) {
        if(sequence.Crossed(previous.sequence.tick,beat.begin)) {
          if(sequence.ranged)audition_.Add(sound::PreparationCue(class_,beat.ability));
          else if(beat.Heavy())audition_.Add(sound::Cue::WarriorEffort);
        }
        if(sequence.Crossed(previous.sequence.tick,beat.release))
          audition_.Add(sequence.ranged?sound::ReleaseCue(class_,beat.ability,beat.Heavy()):
            beat.Heavy()?sound::Cue::Heavy:sound::Cue::Strike);
      }
    }
  }
  else hairMotion_.Update(dt,yaw_+previewController_.pose.yaw*.6f+previewWeapon_.StrikeYaw()*.45f);
  zoom_+=(zoomGoal_-zoom_)*-std::expm1(-12.f*dt);
  const float blend=-std::expm1(-10.f*dt);
  lighting_.sky+=((lightPreset_==1?1.f:0.f)-lighting_.sky)*blend;
  lighting_.fire+=((lightPreset_==2?1.f:0.f)-lighting_.fire)*blend;
  if(effects_.value)effects_->Advance(dt);bool emitRelease=false,emitSwing=false;float releaseElapsed=0,swingElapsed=0;
  const auto contact=[&](float elapsed) {
    previewContact_.elapsed=std::clamp(elapsed,0.f,dt);
    effects_->Emit(previewContact_);++previewContacts_;contactRemaining_=-1;
    audition_.Add(sound::ContactCue(previewContact_.school,previewContact_.ability,previewContact_.heavy));
  };
  // A released stage projectile owns its destination and contact clock. Turning
  // the figure afterward cannot redirect it; cancellation clears the pending hit.
  if(contactRemaining_>=0) {
    contactRemaining_-=dt;
    if(contactRemaining_<=0)contact(-contactRemaining_);
  }
  if(actionTime_>=0) {
    const float previousTime=actionTime_;
    actionTime_+=dt*PreviewRate();
    const bool heavy=PreviewHeavy();
    const float audibleRelease=previewAbility_==3?hero_.RecoveryCastDuration():combat::StrokeStart(heavy);
    if(previewAbility_!=2 && (previousTime<audibleRelease || (!released_ && audibleRelease==0)) && actionTime_>=audibleRelease) {
      audition_.preparing=false;
      audition_.Add(previewAbility_==3?sound::ClassRecoveryCue(class_):hero_.ClassInfo().range>3?
        sound::ReleaseCue(class_,previewAbility_,heavy):heavy?sound::Cue::Heavy:sound::Cue::Strike);
      if(class_==rpg::ClassId::Warrior && heavy)audition_.Add(sound::Cue::WarriorEffort);
      if(previewAbility_!=3 && hero_.ClassInfo().range<=3){emitSwing=true;swingElapsed=std::max(0.f,(actionTime_-audibleRelease)/PreviewRate());}
    }
    const float release=PreviewRelease();
    if(!released_ && previewAbility_!=2 && actionTime_>=release) {released_=true;emitRelease=true;releaseElapsed=std::max(0.f,(actionTime_-release)/PreviewRate());}
    if(actionTime_>=PreviewDuration()) {actionTime_=-1;previewFinished_=true;}
  }
  const float recovery=hero_.RecoveryCastDuration();
  const float recoveryPose=previewAbility_!=3 || actionTime_<0?-1:actionTime_<recovery?
    std::min(.30f,actionTime_/std::max(.001f,recovery)*1.5f):.30f+actionTime_-recovery;
  previewController_.Update(dt,class_,previewAbility_==2 || previewAbility_==3?-1:actionTime_,PreviewHeavy(),
    recoveryPose,true,previewAbility_==5,previewAbility_==6,previewAbility_==7,-1,previewAbility_);
  const PreviewWeapon rig(class_);
  const auto form=rig.form;
  rig.Advance(previewWeapon_,dt,previewAbility_==2 || previewAbility_==3?-1:actionTime_,
              PreviewHeavy(),PreviewOutfit().weapon,PreviewRate(),previewAbility_);
  if(emitRelease || emitSwing) {
      const auto outfit=PreviewOutfit();
      const auto pose=BuildCharacterPose(0,0,outfit.shield,PreviewBody(),form,outfit.model);
      const auto sockets=castfx::FromPose(pose,{0,0,0},yaw_,form,outfit.shield,outfit.weapon,true,outfit.model);
      rpg::CombatVisualEvent e;e.school=class_;e.ability=previewAbility_;e.facing=yaw_;e.heavy=PreviewHeavy();
      e.technique=previewAbility_==5;e.signature=previewAbility_==6;e.opening=previewAbility_==7;
      e.kind=previewAbility_==3?rpg::CombatVisualKind::Mend:hero_.ClassInfo().range>3?rpg::CombatVisualKind::SpellCast:
        PreviewHeavy()?rpg::CombatVisualKind::HeavyStrike:rpg::CombatVisualKind::Strike;
      e.destination={std::sin(yaw_)*1.7f,std::cos(yaw_)*1.7f};e.destinationHeight=1.2f;e.flight=InspectArt(previewAbility_).flight;
      e.elapsed=emitSwing?swingElapsed:releaseElapsed;
      if(emitSwing || hero_.ClassInfo().range>3 || previewAbility_==3)effects_->Emit(e,&sockets.focus);
      if(emitRelease && previewAbility_!=3) {
        previewContact_=e;previewContact_.kind=PreviewHeavy()?rpg::CombatVisualKind::HeavyHit:rpg::CombatVisualKind::Hit;
        previewContact_.position=e.destination;
        previewContact_.height=rpg::WorldMap::Height(e.destination)+e.destinationHeight;
        // No ground damage area is invented on the character stage.
        previewContact_.primary=false;
        contactRemaining_=e.kind==rpg::CombatVisualKind::SpellCast?e.flight-releaseElapsed:0;
        if(contactRemaining_<=0)contact(e.kind==rpg::CombatVisualKind::SpellCast?-contactRemaining_:releaseElapsed);
      }
    }
  if(effects_.value && effects_->Tracking(0)) {
    const auto outfit=PreviewOutfit();
    const auto pose=BuildCharacterPose(0,0,outfit.shield,PreviewBody(),form,outfit.model);
    const auto world=[&](DirectX::XMFLOAT3 p) {const float scale=visual::ModelScale(outfit.model);p={p.x*scale,p.y*scale,p.z*scale};return DirectX::XMFLOAT3{std::cos(yaw_)*p.x+std::sin(yaw_)*p.z,p.y,-std::sin(yaw_)*p.x+std::cos(yaw_)*p.z};};
    effects_->TrackWeapon(0,world(pose.WeaponPoint(rpg::weaponTraceRoot)),world(pose.WeaponPoint(rpg::WeaponTraceTip(form))));
  }
  const bool resized=width_!=input.Width() || height_!=input.Height();width_=input.Width();height_=input.Height();
  if(resized || input.Pressed(VK_F11)) {
    measuredName_.clear();nameAdvances_.fill(0);
    stageAge_=1;
    if(automaticPreview_)ResetPreview();else introduction_=-1;
    CancelGesture();hover_=Control::None;return Action::None;
  }
  const Layout layout(width_,height_);hover_=Control::None;
  const float localX=layout.LocalX(input.ClientX()),localY=layout.LocalY(input.ClientY());
  if(page_==Page::Roster && std::isfinite(wheel) && wheel!=0 && Rect{996,106,262,510}.Contains(localX,localY)) {
    CancelGesture();return Activate(wheel>0?Control::PreviousProfiles:Control::NextProfiles);
  }
  if(std::abs(localX-hintPointerX_)>.5f || std::abs(localY-hintPointerY_)>.5f)keyboardHints_=false;
  hintPointerX_=localX;hintPointerY_=localY;
  const bool overTalentCard=InspectedTalent()>=0 && TalentCardBounds().Contains(localX,localY);
  const bool stage=StageBounds().Contains(localX,localY) && !overTalentCard && Enabled(Control::Left);
  // A deliberate input wins over a pending entrance in the very same frame.
  // Do not zoom out or emit a late charge after the player begins inspection.
  bool deliberate=std::isfinite(wheel) && wheel!=0;
  for(int key=1;key<256 && !deliberate;++key)deliberate=input.Pressed(key);
  if(deliberate) {
    if(stage && (input.Pressed(VK_LBUTTON) || wheel!=0))stageAge_=1;
    introduction_=-1;
    if(automaticPreview_ && (input.Pressed(VK_LBUTTON) || wheel!=0 || input.Pressed(VK_LEFT) || input.Pressed(VK_RIGHT)))ResetPreview();
  } else if(introduction_>=0 && page_==Page::Class) {
    introduction_-=dt;
    if(introduction_<=0) {
      StartPreview(class_==rpg::ClassId::Warrior || class_==rpg::ClassId::Scout?1:6);
      automaticPreview_=true;
    }
  }
  for(int i=0;i<int(Control::None);++i) {
    const auto control=Control(i);
    if(Enabled(control) && Bounds(control).Contains(layout.LocalX(input.ClientX()),layout.LocalY(input.ClientY()))) hover_=control;
  }
  const auto nextHint=keyboardHints_?focus_:hover_;
  if(nextHint!=hint_) {hint_=nextHint;hintAge_=0;}
  else hintAge_=std::min(1.f,hintAge_+dt);
  if(pressed_==Control::StudySeek || (pressed_==Control::None && hover_==Control::StudySeek && input.Pressed(VK_LBUTTON))) {
    const auto track=Bounds(Control::StudySeek);
    focus_=pressed_=Control::StudySeek;keyboardHints_=false;
    if(input.Pressed(VK_ESCAPE) || input.Pressed(VK_RBUTTON))CancelGesture();
    else {
      study_.Seek((localX-track.x)/track.w,class_,PreviewOutfit().weapon);
      if(!input.Held(VK_LBUTTON))CancelGesture();
    }
    return Action::None;
  }
  if(focus_==Control::StudySeek && Enabled(focus_) && (input.Pressed(VK_LEFT) || input.Pressed(VK_RIGHT))) {
    study_.Step(input.Pressed(VK_LEFT)?-1:1,class_,PreviewOutfit().weapon);
    return Action::None;
  }
  // A captured drag is a single reversible edit. Ignore competing keyboard
  // commands and wheel input until release, even outside the panel bounds.
  if(IsSlider(pressed_)) {
    if(input.Pressed(VK_ESCAPE) || input.Pressed(VK_RBUTTON))CancelGesture();
    else if(input.Released(VK_LBUTTON)) {
      PreviewSlider(localX);const auto edited=hero_.Look();CancelGesture();ApplyLook(edited);
    } else if(input.Held(VK_LBUTTON))PreviewSlider(localX);
    else CancelGesture();
    return Action::None;
  }
  if(comparing_) {
    if(input.Pressed(VK_ESCAPE) || !(pressed_==Control::Compare?input.Held(VK_LBUTTON):input.Held(VK_SPACE)))CancelGesture();
    return Action::None;
  }
  if(page_==Page::Customize && pressed_==Control::None) {
    if(input.Pressed(VK_LBUTTON) && (IsSlider(hover_) || hover_==Control::Compare)) {
      focus_=pressed_=hover_;keyboardHints_=false;hintAge_=0;
      if(IsSlider(pressed_))PreviewSlider(localX);else comparing_=true;
      return Action::None;
    }
    if(focus_!=Control::Name && !input.Pressed(VK_LBUTTON)) {
      if(input.Pressed(VK_SPACE) && Enabled(Control::Compare)) {comparing_=true;return Action::None;}
      for(int key:{'Z','Y'})if(input.Pressed(key) && (input.Modifiers(key)&KeyTransitions::Control))
        return Activate(key=='Y' || (input.Modifiers(key)&KeyTransitions::Shift)?Control::RedoAppearance:Control::UndoAppearance);
      if(IsSlider(focus_) && Enabled(focus_) && (input.Pressed(VK_LEFT) || input.Pressed(VK_RIGHT))) {
        StepSlider(focus_,input.Pressed(VK_LEFT)?-1:1);return Action::None;
      }
    }
    if(IsSlider(hover_) && std::isfinite(wheel) && wheel!=0) {
      StepSlider(hover_,wheel>0?1:-1);return Action::None;
    }
  }
  if(showcase_ && actionTime_<0 && !rotating_ && !input.Held(VK_LBUTTON) && !(page_==Page::Customize && focus_==Control::Name)) {
    showcaseRest_+=dt;
    if(showcaseRest_>=1.4f) {
      constexpr int sequence[]={0,1,5,6};showcaseStep_=(showcaseStep_+1)%4;showcaseRest_=0;
      StartPreview(sequence[showcaseStep_]);
    }
  }
  if(std::isfinite(wheel) && wheel!=0 && stage && hover_==Control::None) {
    zoomGoal_=std::clamp(zoomGoal_+wheel*.18f,0.f,1.f);closeup_=zoomGoal_>.5f;
  }
  if(input.Pressed(VK_TAB)) {
    nameRepeatKey_=0;
    keyboardHints_=true;hintAge_=0;
    const int direction=(input.Modifiers(VK_TAB)&KeyTransitions::Shift)?-1:1;
    do {focus_=Control((int(focus_)+direction+int(Control::None))%int(Control::None));} while(!Enabled(focus_));
  }
  if(page_==Page::Roster && (input.Pressed(VK_DOWN) || input.Pressed(VK_UP)) && ProfileCount()>0) {
    const int index=SelectedProfile();SelectProfile(std::clamp(index+(input.Pressed(VK_DOWN)?1:-1),0,ProfileCount()-1));return Action::None;
  }
  if(input.Pressed(VK_ESCAPE)) {
    if(pinnedTalent_>=0){pinnedTalent_=-1;CancelGesture();focus_=Control(int(Control::Branch0)+branch_);return Action::None;}
    CancelGesture();if(page_!=Page::Roster) return Activate(restyling_?Control::Cancel:Control::Back);
    focus_=Control::Quit;return Action::None;
  }
  if(input.Pressed(VK_LBUTTON)) {
    keyboardHints_=false;hintAge_=0;
    pressed_=hover_;if(hover_!=Control::None) focus_=hover_;
    rotating_=stage && hover_==Control::None;dragX_=localX;
    nameDragging_=page_==Page::Customize && hover_==Control::Name;
    if(nameDragging_)PickName(localX,input.Held(VK_SHIFT));
  }
  if(nameDragging_ && input.Held(VK_LBUTTON))PickName(localX,true);
  if(rotating_ && input.Held(VK_LBUTTON)) {
    yaw_=std::remainder(yaw_+std::clamp(localX-dragX_,-150.f,150.f)*.012f,6.2831853f);dragX_=localX;
    yawGoal_=yaw_;
  }
  const bool nameEditing=focus_==Control::Name && page_==Page::Customize;
  const auto heldRotation=IsSlider(focus_)?Control::None:input.Held(VK_LBUTTON) && (pressed_==Control::Left || pressed_==Control::Right)?pressed_:
    !nameEditing && input.Held(VK_LEFT) && !input.Held(VK_RIGHT)?Control::Left:
    !nameEditing && input.Held(VK_RIGHT) && !input.Held(VK_LEFT)?Control::Right:Control::None;
  if(heldRotation!=Control::None && Enabled(heldRotation)) {
    if(rotateControl_!=heldRotation){rotateControl_=heldRotation;rotateHold_=0;rotateRepeated_=false;}
    const float before=rotateHold_;rotateHold_+=dt;
    const float travel=std::max(0.f,rotateHold_-.28f)-std::max(0.f,before-.28f);
    if(travel>0){rotateRepeated_=true;yawGoal_=std::remainder(yawGoal_+(heldRotation==Control::Left?-1:1)*travel*1.6f,6.2831853f);}
  }
  if(input.Released(VK_LBUTTON)) {
    const auto clicked=pressed_;const bool heldTurn=rotateRepeated_ && rotateControl_==clicked;
    const bool dragged=rotating_ || nameDragging_;const float heldGoal=yawGoal_;CancelGesture();
    if(heldTurn || clicked==Control::Right || clicked==Control::Left)yawGoal_=heldGoal;
    if(!dragged && !heldTurn && clicked==hover_) return Activate(clicked);
  }
  if(heldRotation==Control::None){rotateControl_=Control::None;rotateHold_=0;rotateRepeated_=false;}
  if(focus_==Control::Name && page_==Page::Customize) {
    const auto previousName=draftName_;
    const bool control=input.Held(VK_CONTROL),alt=input.Held(VK_MENU);
    const auto shortcut=[&](int key){return input.Pressed(key) && (input.Modifiers(key)&(KeyTransitions::Control|KeyTransitions::Alt))==KeyTransitions::Control;};
    if(shortcut('A'))nameEditor_.All(draftName_);
    if(shortcut('V'))nameEditor_.Insert(draftName_,input.PasteText());
    if(!control && !alt) {
      const auto editKey=[&](int key){
        if(key==VK_LEFT || key==VK_RIGHT)nameEditor_.Move(draftName_,key==VK_LEFT?-1:1,(input.Modifiers(key)&KeyTransitions::Shift)!=0);
        else nameEditor_.Erase(draftName_,key==VK_BACK);
      };
      bool began=false;
      for(int key:{VK_LEFT,VK_RIGHT,VK_BACK,VK_DELETE})if(input.Pressed(key) && !(input.Modifiers(key)&(KeyTransitions::Control|KeyTransitions::Alt))) {
        editKey(key);nameRepeatKey_=key;nameRepeatDelay_=.40f;began=true;
      }
      if(nameRepeatKey_ && !input.Held(nameRepeatKey_))nameRepeatKey_=0;
      if(nameRepeatKey_ && !began) {
        nameRepeatDelay_-=dt;
        while(nameRepeatDelay_<=0){editKey(nameRepeatKey_);nameRepeatDelay_+=.05f;}
      }
      if(input.Pressed(VK_HOME))nameEditor_.Place(draftName_,0,(input.Modifiers(VK_HOME)&KeyTransitions::Shift)!=0);
      if(input.Pressed(VK_END))nameEditor_.Place(draftName_,rpg::NameLength(draftName_),(input.Modifiers(VK_END)&KeyTransitions::Shift)!=0);
      if(input.NativeText()) {
        nameEditor_.Insert(draftName_,input.Characters());
      } else {
        // Deterministic synthetic input used by tools/tests without a message loop.
        for(int key='A';key<='Z';++key)if(input.Pressed(key) && !(input.Modifiers(key)&(KeyTransitions::Control|KeyTransitions::Alt)))nameEditor_.Insert(draftName_,std::string(1,char((((input.Modifiers(key)&KeyTransitions::Shift)!=0)!=input.CapsLock())?key:key+32)));
        if(input.Pressed(VK_SPACE))nameEditor_.Insert(draftName_," ");
        for(auto key:{VK_OEM_MINUS,VK_OEM_7})if(input.Pressed(key))nameEditor_.Insert(draftName_,key==VK_OEM_MINUS?"-":"'");
      }
    } else nameRepeatKey_=0;
    if(previousName!=draftName_) PreviewDraft();
    if(input.Pressed(VK_RETURN)) {
      while(!draftName_.empty() && draftName_.back()==' ') draftName_.pop_back();
      nameEditor_.Place(draftName_,rpg::NameLength(draftName_));
      if(Enabled(Control::Confirm)) {PreviewDraft();focus_=Control::Confirm;}
    }
    return Action::None;
  }
  if(input.Pressed(VK_RETURN) || input.Pressed(VK_SPACE)) return Activate(focus_);
  if(input.Pressed('R')) return Activate(Control::Refresh);
  if(input.Pressed(VK_LEFT)) return Activate(Control::Left);
  if(input.Pressed(VK_RIGHT)) return Activate(Control::Right);
  return Action::None;
}
}
