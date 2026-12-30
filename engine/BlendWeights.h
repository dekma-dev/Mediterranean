#pragma once
#include <DirectXMath.h>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

namespace visual {
// Load-time only. A collision replaces the lookup hint, never an existing
// row. The vertex stream keeps stable indices even if the row vector grows.
class BlendWeights {
  using Weight=DirectX::XMFLOAT4;
  static_assert(sizeof(Weight)==16);
  static constexpr std::uint32_t empty=std::numeric_limits<std::uint32_t>::max();
  static constexpr unsigned bits=16;
  std::vector<std::uint32_t> recent_;
  std::uint32_t last_=empty;
  std::vector<Weight> rows_;
public:
  explicit BlendWeights(std::size_t expected=0):recent_(1u<<bits,empty) {rows_.reserve(expected);}
  const std::vector<Weight>& Rows() const {return rows_;}
  std::uint32_t Intern(const Weight& weights) {
    // All eight vertices of a coat fibre and many neighbouring fibres
    // share one root. A run only needs a single bitwise comparison.
    if(last_!=empty && !std::memcmp(&rows_[last_],&weights,sizeof weights))return last_;
    std::uint32_t word[4];
    std::memcpy(word,&weights,sizeof word);
    const auto key=word[0]*0x9e3779b1u ^ word[1]*0x85ebca77u ^
                   word[2]*0xc2b2ae3du ^ word[3]*0x27d4eb2fu;
    auto& slot=recent_[key>>(32-bits)];
    if(slot!=empty && !std::memcmp(&rows_[slot],&weights,sizeof weights))return last_=slot;
    if(rows_.size()>=empty)throw std::length_error("Blend weight table overflow");
    rows_.push_back(weights);
    slot=static_cast<std::uint32_t>(rows_.size()-1);
    return last_=slot;
  }
};
}
