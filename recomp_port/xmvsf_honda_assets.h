// Honda asset discovery: preserve supplied PNGs; explicit role manifest wins.
#pragma once
#include "xmvsf_home.h"
#include <filesystem>
#include <cctype>
#include <set>
#include <sstream>
#include <stdexcept>
namespace port::xmvsf_home {
namespace honda_assets {
namespace fs=std::filesystem;
struct Spec {std::string file,role;int x=0,y=0;};
inline std::string Norm(const std::string& s){
    std::string out;for(unsigned char c:s)if(std::isalnum(c))out+=char(std::tolower(c));return out;
}
inline fs::path Root(){
    const auto names=FindAsset("stagethumbs/levelnames.csv");
    return names.empty()?fs::path{}:fs::path(names).parent_path().parent_path();
}
inline std::string Thumbnail(){
    const auto root=Root();if(root.empty())return {};
    const auto dir=root/"stagethumbs"/"xmvsf2";
    std::error_code ec;std::vector<std::string> matches;
    for(fs::directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
        if(!it->is_regular_file(ec)||Norm(it->path().extension().string())!="png")continue;
        const auto n=Norm(it->path().stem().string());
        if(n.find("honda")!=std::string::npos||n.rfind("09",0)==0)
            matches.push_back("stagethumbs/xmvsf2/"+it->path().filename().string());
    }
    if(matches.size()==1)return matches.front();
    return {};
}
inline std::vector<Spec> Layers(){
    const auto root=Root();if(root.empty())return {};
    std::vector<fs::path> pngs,manifests;
    std::error_code ec;
    for(fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;!ec&&it!=end;it.increment(ec)){
        const auto rel=it->path().lexically_relative(root);
        const auto parent=Norm(rel.parent_path().generic_string());
        if(parent.find("honda")==std::string::npos||parent.find("stagethumbs")!=std::string::npos)continue;
        if(!it->is_regular_file(ec))continue;
        const auto name=Norm(it->path().filename().string());
        if(name=="layerstsv"||name=="hondalayerstsv"){manifests.push_back(it->path());continue;}
        if(Norm(it->path().extension().string())=="png")pngs.push_back(rel);
    }
    std::vector<Spec> out;
    if(manifests.size()>1)throw std::runtime_error("multiple Honda layer manifests");
    if(!manifests.empty()){
        std::ifstream in(manifests.front());std::string line;
        while(std::getline(in,line)){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(line.empty()||line[0]=='#')continue;
            std::istringstream row(line);std::string role,file,sx,sy;
            if(!std::getline(row,role,'\t')||!std::getline(row,file,'\t'))
                throw std::runtime_error("Honda layers.tsv expects role TAB file [TAB x TAB y]");
            Spec a{(manifests.front().parent_path()/fs::path(file)).lexically_relative(root).generic_string(),role};
            if(std::getline(row,sx,'\t'))a.x=std::stoi(sx);
            if(std::getline(row,sy,'\t'))a.y=std::stoi(sy);
            if(a.role!="background"&&a.role!="ground"&&a.role!="poolfront"&&a.role!="actor")
                throw std::runtime_error("unknown Honda layer role: "+a.role);
            if(a.file.empty()||a.file.rfind("..",0)==0||fs::path(a.file).is_absolute())
                throw std::runtime_error("invalid Honda layer path");
            out.push_back(std::move(a));
        }
    }else{
        std::sort(pngs.begin(),pngs.end());
        for(const auto& file:pngs){
            const auto n=Norm(file.stem().string());
            if(n.find("thumb")!=std::string::npos||n.find("preview")!=std::string::npos||
               n.find("reference")!=std::string::npos||n.find("composite")!=std::string::npos)continue;
            std::string role="actor";
            // Honda native composition is Scroll 3 -> Scroll 2 -> Scroll 1.
            // The water strip belongs to Scroll 2; the mural to Scroll 3.
            // Keep the original authored filenames (spaces/underscores normalize).
            if(n=="scroll1")role="poolfront";
            else if(n=="scroll2")role="ground";
            else if(n=="scroll3")role="background";
            else if(n.find("poolfront")!=std::string::npos||n.find("frontpool")!=std::string::npos||n=="pool")role="poolfront";
            else if(n.find("ground")!=std::string::npos||n.find("floor")!=std::string::npos)role="ground";
            else if(n.find("background")!=std::string::npos||n.find("bg")!=std::string::npos)role="background";
            out.push_back({file.generic_string(),role});
        }
        // Auto-discovery uses the conventional back-to-front order;
        // explicit manifest rows instead retain their authored Z order.
        const auto rank=[](const std::string& role){
            return role=="background"?0:role=="actor"?1:role=="ground"?2:3;
        };
        std::stable_sort(out.begin(),out.end(),[&](const Spec& l,const Spec& r){
            return rank(l.role)<rank(r.role);
        });
    }
    // The edited, tracked Honda scrolls live beside _art in the extractor
    // tree. FindAsset resolves these relative to the same asset root.
    // Only use the exact three authored files, not arbitrary raw exports.
    if(out.empty()){
        const std::string native="../cps1_extractor/exports/sf2hf/stages/01_E_Honda/";
        for(const auto& spec:std::array<Spec,3>{{
            {native+"scroll3.png","background"},
            {native+"scroll2.png","ground"},
            {native+"scroll1.png","poolfront"}}}){
            if(FindAsset(spec.file.c_str()).empty())
                throw std::runtime_error("missing Honda stage layer: "+spec.file);
            out.push_back(spec);
        }
        // scene.json: verified stationary OBJ 008 at atlas (438,423),
        // 32x32. Native world crop starts at X=256; bottom is atlas Y=512.
        // Register at 1:1 relative to the world center and bottom;
        // the edited 870-wide canvas may need user alignment.
        const Spec prop{native+"static_prop_008.png","actor",-186,-57};
        if(!FindAsset(prop.file.c_str()).empty())out.push_back(prop);
    }
    unsigned ground=0,pool=0,bg=0;std::set<std::string> seen;
    for(const auto& a:out){
        ground+=a.role=="ground";pool+=a.role=="poolfront";bg+=a.role=="background";
        if(!seen.insert(a.file).second)throw std::runtime_error("duplicate Honda layer");
    }
    if(ground!=1||pool!=1||bg!=1)
        throw std::runtime_error("Honda requires one background, ground and poolfront; supply layers.tsv for exact role mapping");
    return out;
}
}
}
