#include "engine/SurfaceStorage.h"
#include <array>
#include <cstdlib>
#include <iostream>

void Check(bool ok,const char* message){if(!ok){std::cerr<<message<<'\n';std::exit(1);}}
int main(){
  std::array<unsigned,10> occurrences{};
  for(unsigned group=0;group<2;++group)for(unsigned layer=0;layer<visual::SurfaceLayers(group);++layer){
    const auto source=visual::SurfaceSource(group,layer);
    Check(source<occurrences.size(),"Surface layer exceeds its manifest");++occurrences[source];
    Check(visual::SurfaceSize(group)==((source==3||source>=5)?1024u:2048u),"Wrong resolution for surface array");
    Check(visual::ScaleSurface(group,layer)==(source>=7),"Only the wildlife layers require scaling");
    if(source>=7)Check(group==1 && layer==source-4,"Wrong animal texture slot");
  }
  for(auto count:occurrences)Check(count==1,"Surface grouping lost or duplicated a material");
  Check(visual::SurfaceStorageBytes()==212511384+3*11184808,"Unexpected storage for existing surfaces and the 1K wildlife mip chains");
  std::cout<<"PASS: seven original materials, coats and head markings use unique slots and bounded mip storage\n";
}
