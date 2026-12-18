#pragma once
#include "game/CharacterSelection.h"
#include "game/CastEffects.h"
#include "game/Localization.h"

namespace ui {
// Reconstruct the current visual sample without emitting simulation events.
// Used by both the retained editor frame and the outdoor motion camera.
void SampleCombo(const StageMotion& motion,const CharacterOutfit& outfit,
                 DirectX::XMFLOAT3 origin,float yaw,CombatEffects& effects);
// Render-consumer output, never a pointer back into the selection session.
struct SelectionLayout {
  std::uint64_t source=0,revision=0,publication=0;
  float width=0,height=0;
  bool measured=false;
  std::string name;
  std::array<float,21> advances{};
};

// Retained display data for roster, calling and identity pages. The publisher
// owns files, simulation, input, animation clocks and audio; none are retained.
// Catalog text pointers refer only to immutable process-lifetime definitions.
class SelectionFrame {
public:
  using Control=CharacterSelection::Control;
  struct HeroView {
    rpg::ClassId school=rpg::ClassId::Warrior;
    rpg::Appearance appearance;
    int level=1;
    float health=0,armor=0;
    std::string nickname;
    std::array<rpg::SpellInfo,rpg::spells.size()> spells{};
    std::array<float,rpg::spells.size()> cooldowns{};
    rpg::ClassId Class() const {return school;}
    const rpg::ClassInfo& ClassInfo() const {return rpg::DescribeClass(school);}
    const rpg::CombatStyle& CombatStyleInfo() const {return rpg::ClassCombat(school);}
    rpg::TalentInfo TalentDefinition(int index) const {return rpg::ClassTalent(school,index);}
    rpg::SpellInfo Spell(int index) const {return spells.at(index);}
    float AbilityCooldown(int index) const {return cooldowns.at(index);}
    int Level() const {return level;}
    float MaxHealth() const {return health;}
    float DamageReduction() const {return armor;}
    float RecoveryCastDuration() const {return spells[3].contact;}
    const rpg::Appearance& Look() const {return appearance;}
    const std::string& Nickname() const {return nickname;}
  };
  struct ProfileView {
    std::string name;
    rpg::ClassId school=rpg::ClassId::Count;
    int level=1;
    CharacterSelection::Status status=CharacterSelection::Status::Unreadable;
  };
  void Capture(const CharacterSelection&);
  bool Ready() const {return ready_;}
  std::uint64_t Publication() const {return publication_;}
  bool Draw(Renderer&,SelectionLayout&) const;
  const HeroView& Hero() const {return hero_;}
  const PreparedCharacter& Body() const {return body_;}
  const CharacterSelection::StageView& PreviewStage() const {return stage_;}
  void RenderEffects(Renderer&) const;
  CharacterSelection::Status State() const {return status_;}
  CharacterSelection::Page Screen() const {return page_;}
  int AppearancePage()const{return appearancePage_;}
  bool Restyling()const{return restyling_;}
  int LightPreset()const{return lightPreset_;}
  bool Comparing()const{return comparing_;}
  CharacterSelection::CallingView CallingScreen() const {return calling_;}
  CharacterSelection::Dress PreviewDress() const {return dress_;}
  rpg::ClassId SelectedClass() const {return school_;}
  int CallingBranch() const {return branch_;}
  int InspectedTalent() const {return talent_;}
  int PreviewAbility() const {return ability_;}
  int PreviewArtCount() const {return artCount_;}
  float PreviewAction() const {return action_;}
  CharacterSelection::ArtTiming PreviewTiming() const {return timing_;}
  CharacterSelection::ArtDetails InspectArt(int ability) const {return arts_.at(ability);}
  int ProfileCount() const {return int(profiles_.size());}
  int ProfileOffset() const {return profileOffset_;}
  int SelectedProfile() const {return profile_;}
  const ProfileView& SavedProfile(int index) const {return profiles_.at(index);}
  Control Focus() const {return focus_;}
  Control Hover() const {return hover_;}
  Control Hint() const {return hint_;}
  bool Enabled(Control c) const {return controls_.at(int(c)).enabled;}
  bool Pressed(Control c) const {return controls_.at(int(c)).pressed;}
  float Highlight(Control c) const {return controls_.at(int(c)).highlight;}
  float PageAge() const {return pageAge_;}
  float Time() const {return time_;}
  bool Closeup() const {return closeup_;}
  bool Showcasing() const {return showcasing_;}
  bool Changed() const {return changed_;}
  const std::string& DraftName() const {return name_;}
  const std::string& Notice() const {return notice_;}
  const NameEditor& NameSelection() const {return editor_;}
private:
  struct ControlView {bool enabled=false,pressed=false;float highlight=0;};
  bool ready_=false,closeup_=false,showcasing_=false,changed_=false,preparing_=false,hasEffects_=false;
  bool restyling_=false,comparing_=false;
  int lightPreset_=0;
  std::uint64_t source_=0,revision_=0,publication_=0;
  localization::Language language_=localization::Language::Russian;
  HeroView hero_;
  CharacterSelection::StageView stage_;
  PreparedCharacter body_;
  CharacterSelection::Status status_=CharacterSelection::Status::New;
  CharacterSelection::Page page_=CharacterSelection::Page::Roster;
  CharacterSelection::CallingView calling_=CharacterSelection::CallingView::Overview;
  CharacterSelection::Dress dress_=CharacterSelection::Dress::Equipped;
  rpg::ClassId school_=rpg::ClassId::Warrior;
  int branch_=0,talent_=-1,ability_=-1,artCount_=0,profileOffset_=0,profile_=-1,appearancePage_=0;
  float action_=-1,pageAge_=0,time_=0,rate_=1,recovery_=1;
  CharacterSelection::ArtTiming timing_;
  Control focus_=Control::None,hover_=Control::None,hint_=Control::None;
  std::array<CharacterSelection::ArtDetails,rpg::spells.size()> arts_{};
  std::array<ControlView,int(Control::None)+1> controls_{};
  std::vector<ProfileView> profiles_;
  std::string name_,notice_;
  NameEditor editor_;
  CombatEffects effects_;
  castfx::Attachments sockets_;
};
// Only the owned read model is accepted by the actual painter.
void RenderCharacterSelection(Renderer&,const SelectionFrame&,SelectionLayout&);
}
