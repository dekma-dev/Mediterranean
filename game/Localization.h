#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <array>
#include <iterator>

namespace localization {
enum class Language { Russian, English };
inline Language language=Language::Russian;
// A retained render frame resolves text in its captured language without
// changing the player's current preference or writing language.ini.
inline thread_local const Language* displayLanguage=nullptr;
inline Language Current() {return displayLanguage?*displayLanguage:language;}
class DisplayScope {
public:
  explicit DisplayScope(Language value):value_(value),previous_(displayLanguage){displayLanguage=&value_;}
  ~DisplayScope(){displayLanguage=previous_;}
  DisplayScope(const DisplayScope&)=delete;
  DisplayScope& operator=(const DisplayScope&)=delete;
private:
  Language value_;const Language* previous_;
};
inline std::filesystem::path settings;
inline void Initialize(const std::filesystem::path& directory) {
  settings=directory/"language.ini";language=Language::Russian;
  std::ifstream file(settings);std::string value;std::getline(file,value);
  if(value=="en") language=Language::English;
}
inline bool Select(Language next) {
  language=next;
  if(settings.empty()) return true;
  std::ofstream file(settings,std::ios::trunc);file<<(next==Language::Russian?"ru":"en")<<'\n';
  file.flush();return bool(file);
}
struct Entry {std::string_view english,russian;};
inline const std::vector<Entry>& Dictionary() {
  static const auto entries=[] {
    // The expanding catalog must not become a large temporary initializer-list
    // on an already busy Debug render stack. Keep source entries read-only and
    // copy directly into the heap-backed sortable lookup once.
    static constexpr Entry source[]{
#include "game/Russian.inc"
    };
    std::vector<Entry> values(std::begin(source),std::end(source));
    std::stable_sort(values.begin(),values.end(),[](const Entry& a,const Entry& b){return a.english.size()>b.english.size();});
    return values;
  }();return entries;
}
inline std::string Translate(std::string_view input) {
  if(Current()==Language::English) return std::string(input);
  // Bound dynamic HUD text cache.
  static std::unordered_map<std::string,std::string> cache;
  if(auto entry=cache.find(std::string(input));entry!=cache.end()) return entry->second;
  // Most descriptions are complete messages. Avoid scanning the whole catalog
  // for each byte; composed HUD strings use first-byte candidate buckets.
  static const auto exact=[] {
    std::unordered_map<std::string_view,std::string_view> values;
    for(const auto& entry:Dictionary()) values.emplace(entry.english,entry.russian);
    return values;
  }();
  if(auto entry=exact.find(input);entry!=exact.end()) return std::string(entry->second);
  static const auto buckets=[] {
    std::array<std::vector<const Entry*>,256> values;
    for(const auto& entry:Dictionary()) if(!entry.english.empty()) values[static_cast<unsigned char>(entry.english.front())].push_back(&entry);
    return values;
  }();
  const auto letter=[](char c){return (c>='A' && c<='Z') || (c>='a' && c<='z');};
  std::string result;result.reserve(input.size()*2);
  for(std::size_t i=0;i<input.size();) {
    bool found=false;
    for(const auto* candidate:buckets[static_cast<unsigned char>(input[i])]) {
      const auto& entry=*candidate;
      const auto size=entry.english.size();
      if(i+size>input.size() || input.substr(i,size)!=entry.english) continue;
      if((i && letter(input[i-1]) && letter(entry.english.front())) ||
         (i+size<input.size() && letter(input[i+size]) && letter(entry.english.back()))) continue;
      result+=entry.russian;i+=size;found=true;break;
    }
    if(!found) result+=input[i++];
  }
  if(cache.size()>=512) cache.clear();
  cache.emplace(std::string(input),result);
  return result;
}
}
