#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace geometry {

// Each page addresses the existing immutable vertex and skin streams. A
// page boundary never cuts a triangle, duplicates a vertex or changes order.
struct IndexPage {
  std::uint32_t first,count,base;
};
struct IndexRange {
  std::uint32_t start=0,count=0,firstPage=0,pageCount=0;
  bool narrow=false;
};

class IndexUpload {
  // Limit submission overhead for meshes with poor spatial locality.
  static constexpr unsigned maxPages=20,minIndicesPerPage=24576;
  static constexpr auto limit=std::numeric_limits<std::uint16_t>::max();
  std::vector<IndexPage>& pages_;

  bool Partition(const std::vector<std::uint32_t>& src) {
    if(src.size()<minIndicesPerPage || src.size()%3)return false;
    const auto budget=std::min<unsigned>(maxPages,unsigned(src.size()/minIndicesPerPage));
    const auto end=pages_.size()+budget;
    unsigned start=0,lo=UINT32_MAX,hi=0;
    for(unsigned i=0;i<src.size();i+=3){
      const auto a=src[i],b=src[i+1],c=src[i+2];
      const auto low=std::min(a,std::min(b,c)),high=std::max(a,std::max(b,c));
      if(std::max(hi,high)-std::min(lo,low)>=limit){
        if(high-low>=limit || pages_.size()+1>=end)return false;
        pages_.push_back({start,i-start,lo});
        start=i;lo=low;hi=high;
      }else{
        lo=std::min(lo,low);hi=std::max(hi,high);
      }
    }
    pages_.push_back({start,unsigned(src.size())-start,lo});
    return true;
  }
public:
  std::vector<std::uint16_t> indices16;
  std::vector<std::uint32_t> wide;
  explicit IndexUpload(std::vector<IndexPage>& pages):pages_(pages){}

  bool Append(const std::vector<std::uint32_t>& src,std::size_t vertices,bool allowPages,IndexRange& output){
    if(src.size()>UINT32_MAX || vertices>INT32_MAX || src.size()%3 ||
       std::size_t(UINT32_MAX)-src.size()<std::max(indices16.size(),wide.size()))return false;
    IndexRange range{};
    range.count=unsigned(src.size());
    range.firstPage=unsigned(pages_.size());
    range.narrow=vertices<=limit;
    if(!range.narrow && allowPages){
      if(Partition(src)){
        range.narrow=true;
        range.pageCount=unsigned(pages_.size())-range.firstPage;
      }else pages_.resize(range.firstPage);
    }
    range.start=unsigned(range.narrow?indices16.size():wide.size());
    if(range.pageCount){
      for(unsigned p=0;p<range.pageCount;++p){
        const auto& page=pages_[range.firstPage+p];
        for(unsigned i=page.first;i<page.first+page.count;++i){
          if(src[i]>=vertices){indices16.resize(range.start);pages_.resize(range.firstPage);return false;}
          indices16.push_back(std::uint16_t(src[i]-page.base));
        }
      }
    }else if(range.narrow){
      for(auto i:src){
        if(i>=vertices){indices16.resize(range.start);return false;}
        indices16.push_back(std::uint16_t(i));
      }
    }else{
      for(auto i:src)if(i>=vertices)return false;
      wide.insert(wide.end(),src.begin(),src.end());
    }
    output=range;
    return true;
  }
};

// Expand the requested subrange only. The opaque coat and the transparent
// fibre tail can share a page. Preserve instance-major order at depth ties.
template<class Emit>
inline unsigned SubmitPages(const std::vector<IndexPage>& pages,const IndexRange& range,
  unsigned offset,unsigned count,unsigned instances,Emit&& emit){
  unsigned submitted=0;
  for(unsigned instance=0;instance<instances;++instance){
    for(unsigned p=0;p<range.pageCount;++p){
      const auto& page=pages[range.firstPage+p];
      const unsigned begin=std::max(offset,page.first);
      const unsigned end=std::min(offset+count,page.first+page.count);
      if(begin>=end)continue;
      emit(range.start+begin,end-begin,page.base,instance);
      ++submitted;
    }
  }
  return submitted;
}
}
