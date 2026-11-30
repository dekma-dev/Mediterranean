#pragma once
#include <string>

// Downgraded v12-v24 fixtures predate the persisted sex field.
inline void LegacyAppearance(std::string& save) {
  const auto start=save.find("APPEARANCE ");if(start==std::string::npos)return;
  const auto end=save.find('\n',start),last=save.rfind(' ',end);
  if(last!=std::string::npos && last>start)save.erase(last,end-last);
}
