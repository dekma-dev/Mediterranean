#include "tools/ObjImport.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

int wmain(int argc,wchar_t** argv) {
  if(argc!=4) { std::cerr<<"Usage: MeshAssetCompiler <input.obj> <output.h> <symbol>\n"; return 2; }
  try {
    const std::filesystem::path source(argv[1]),destination(argv[2]);
    const auto temporary=std::filesystem::path(destination.wstring()+L".tmp");
    const auto sameFile=[](const std::filesystem::path& a,const std::filesystem::path& b) {
      const auto left=std::filesystem::absolute(a).lexically_normal().wstring();
      const auto right=std::filesystem::absolute(b).lexically_normal().wstring();
      std::error_code error;
      return CompareStringOrdinal(left.c_str(),-1,right.c_str(),-1,TRUE)==CSTR_EQUAL ||
        std::filesystem::equivalent(a,b,error);
    };
    if(sameFile(source,destination) || sameFile(source,temporary))
      throw std::runtime_error("Source must differ from destination and temporary output");
    const std::wstring name(argv[3]);
    const auto letter=[](wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');};
    if(name.empty() || name.size()>64 || !letter(name.front())) throw std::runtime_error("Invalid asset symbol");
    for(auto c:name) if(!letter(c) && !(c>=L'0' && c<=L'9') && c!=L'_') throw std::runtime_error("Invalid asset symbol");
    std::string symbol;
    for(auto c:name) symbol.push_back(static_cast<char>(c)); // Validated ASCII above.
    assets::ObjLimits limits;
    limits.coordinate=.5001f; // Current reusable equipment slots use a unit box.
    limits.triangles=4096; limits.vertices=8192;
    // The hand-fitted swords are authored in decimetres to keep the fine
    // edges of the fuller above the importer's triangle-area threshold.
    std::wstring_view part=name;
    if(part.size()>3 && part.substr(part.size()-3)==L"Low")part.remove_suffix(3);
    const bool swordBlade=part==L"ArmingBlade" || part==L"VigilBlade";
    if(name==L"WatchMantle" || name==L"TravellerMantle") {
      // Closed, two-sided panels in metres. Binding normals are split
      // independently of the outer wool and the lining.
      const bool watch=name==L"WatchMantle";
      limits.coordinate=watch?.881f:.821f;
      limits.triangles=watch?17024:12832;
      limits.vertices=watch?9035:6875;
      limits.records=watch?27000:20000;
      limits.bytes=1024*1024;
    }
    // The full knee guard has 4464 triangles. Keep the generic prop limit elsewhere.
    if(name==L"Poleyn")limits.triangles=4608;
    if(part==L"GothicTippet" || part==L"PorterGuard") {
      // Match the near and field budgets exercised by GeometryTests.
      const bool close=part.size()==name.size();
      limits.coordinate=part==L"GothicTippet"?.49f:.39f;
      limits.triangles=close?9300:1300;
      limits.vertices=close?4800:680;
      limits.bytes=close?800*1024:108*1024;
    }
    if(part==L"WingedCouter" || part==L"ElbowLame") {
      const bool close=part.size()==name.size();
      limits.coordinate=1.18f;
      limits.triangles=part==L"WingedCouter"?(close?12000:1250):(close?3000:250);
      limits.records=close?27000:3100;
      limits.bytes=close?1320*1024:144*1024;
    }
    if(part==L"HeelCounter" || part==L"AnkleCuff") {
      limits.coordinate=2.71f; // heel hardware is authored in decimetres
      limits.triangles=part.size()==name.size()?6600:1600;
    }
    if(part==L"GreaveBack") {
      limits.coordinate=1.41f;
      limits.triangles=part.size()==name.size()?7200:1200;
    }
    if(part==L"Gauntlet" || part==L"WristLame") {
      limits.coordinate=.92f;
      limits.triangles=part.size()==name.size()?6700:1100;
    }
    if(part==L"MantleClasp" || part==L"MantleClaspSlim") {
      const bool close=part.size()==name.size();
      limits.coordinate=2.3f;
      limits.triangles=close?10000:1250;
      limits.records=close?22500:3100;
    }
    // Chased metalwork shares the decimetre scale of the blade inlays.
    if(part==L"PauldronCrown" || part==L"PauldronSpaulder" ||
       part==L"PauldronLame" || part==L"PauldronSkirt")limits.coordinate=1.8f;
    if(part==L"PauldronCap") {
      const bool nearMesh=part.size()==name.size();
      limits.coordinate=1.15f;
      limits.vertices=nearMesh?14000:3200;
      limits.triangles=nearMesh?27000:6400;
      limits.records=nearMesh?56000:13200;
      limits.bytes=nearMesh?3*1024*1024:640*1024;
    }
    if(swordBlade || part==L"ArmingHilt" || part==L"ArmingInlay" ||
       part==L"VigilHilt" || part==L"VigilInlay" || part==L"SwordGrip") {
      limits.coordinate=swordBlade?9.61f:1.75f;
      if(part.size()==name.size())limits.triangles=8192;
    }
    // The anatomical near head has a separate budget from reusable props.
    if(name==L"PlayerHead" || name==L"FaceBroadHead" || name==L"FaceLeanHead" || name==L"FaceYoungHead" || name==L"FaceMatureHead" || name==L"FaceElderHead")limits.triangles=16000;
    if(name==L"PlayerBootMaleFitted" || name==L"PlayerBootFemaleFitted" ||
       name==L"PlayerBootMaleFittedRight" || name==L"PlayerBootFemaleFittedRight")limits.triangles=12000;
    // Player sculpt retains eyelid folds and facial planes in the near LOD.
    // Keep the larger import allowance specific to these two authored meshes.
    if(name==L"PlayerHead") {limits.triangles=100000;limits.vertices=55000;limits.bytes=13*1024*1024;}
    if(name==L"PlayerHeadMedium")limits.triangles=7000;
    if(name==L"PlayerHand") {limits.triangles=34000;limits.vertices=20000;limits.records=32768;limits.bytes=6*1024*1024;}
    if(name==L"PlayerHandMedium")limits.triangles=6500;
    if(name==L"PlayerHair" || name==L"FaceBroadHair" || name==L"FaceLeanHair" || name==L"FaceYoungHair" || name==L"FaceMatureHair" || name==L"FaceElderHair")limits.triangles=5000;
    if(name==L"FemaleHead") {limits.triangles=100000;limits.vertices=55000;limits.bytes=13*1024*1024;}
    if(name==L"FemaleHeadMedium")limits.triangles=7000;
    if(name==L"FemaleHair" || name==L"PlayerHair") {limits.triangles=80000;limits.vertices=64000;limits.bytes=12*1024*1024;}
    if(name==L"PlayerHead" || name==L"FemaleHead" || name==L"PlayerHair" || name==L"FemaleHair") {
      limits.records=100000;
    }
    if(name==L"PlayerEye") {limits.triangles=10000;limits.vertices=6000;limits.records=12000;limits.bytes=2*1024*1024;}
    if(name==L"PlayerBoot")limits.triangles=8000;
    if(name==L"PlayerFoot")limits.triangles=5000;
    const auto size=std::filesystem::file_size(source);
    if(size>limits.bytes) throw std::runtime_error("OBJ exceeds the source byte budget");
    std::ifstream file(source,std::ios::binary);
    std::string content(std::size_t(size),'\0');
    if(!file.read(content.data(),std::streamsize(size))) throw std::runtime_error("Cannot read OBJ source");
    if(file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("OBJ changed while being read; rebuild again");
    const auto mesh=assets::ImportObj(content,limits);
    std::ostringstream output; output.imbue(std::locale::classic());
    output<<std::scientific<<std::setprecision(std::numeric_limits<float>::max_digits10);
    // Large initializer-list temporaries can exhaust the caller's Windows
    // stack during renderer startup. Store immutable mesh data in static
    // storage and copy directly into the owning vectors.
    output<<"// Generated by MeshAssetCompiler. Edit the source OBJ instead.\n#pragma once\n#include \"engine/Geometry.h\"\nnamespace compiled_mesh {\ninline visual::Geometry "<<symbol<<"() {\nstatic const visual::Vertex vertices[]={\n";
    for(const auto& v:mesh.vertices) {
      output<<"{{"<<v.position.x<<"f,"<<v.position.y<<"f,"<<v.position.z<<"f},{"
        <<v.normal.x<<"f,"<<v.normal.y<<"f,"<<v.normal.z<<"f},{"
        <<v.color.x<<"f,"<<v.color.y<<"f,"<<v.color.z<<"f,"<<v.color.w<<"f}},\n";
    }
    output<<"};\nstatic const std::uint32_t indices[]={\n";
    for(std::size_t i=0;i<mesh.indices.size();++i) {output<<mesh.indices[i]<<',';if(i%24==23) output<<'\n';}
    output<<"\n};\nvisual::Geometry result;\nresult.vertices.assign(vertices,vertices+"<<mesh.vertices.size()
      <<");\nresult.indices.assign(indices,indices+"<<mesh.indices.size()<<");\nreturn result;\n}\n}\n";
    std::ofstream generated(temporary,std::ios::binary|std::ios::trunc);
    generated<<output.str(); generated.close();
    if(!generated) throw std::runtime_error("Cannot write generated mesh header");
    if(!MoveFileExW(temporary.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
      throw std::runtime_error("Cannot replace mesh header: "+std::to_string(GetLastError()));
    std::cout<<symbol<<": "<<mesh.vertices.size()<<" vertices, "<<mesh.indices.size()/3<<" triangles\n";
    return 0;
  } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
