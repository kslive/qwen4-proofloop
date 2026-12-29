// Read-only synthetic frame checks. This library never contacts a device.
#include "geometry.hpp"
#include <cmath>
#include <sstream>
namespace proof {
namespace {
using Box=std::array<int,4>;
Box box(const Json& v){
    require(v.is_array()&&v.size()==4,"expected-rectangle");
    for(const auto& item:v)require(item.is_number_integer()&&item>=-100000&&item<=100000,"invalid-coordinate");
    return v.get<Box>();
}
bool equal(const Box& a,const Box& b){
    for(size_t i=0;i<4;i++)if(std::abs(a[i]-b[i])>=2)return false;
    return true;
}
bool inside(const Box& r,const Json& size){
    return r[0]>=0&&r[1]>=0&&r[2]<=num(size,"w")&&r[3]<=num(size,"h")&&r[2]>r[0]&&r[3]>r[1];
}
bool overlap(const Box& a,const Box& b){
    return std::min(a[2],b[2])-std::max(a[0],b[0])>1&&std::min(a[3],b[3])-std::max(a[1],b[1])>1;
}
bool control(const Json& v){return flag(v,"tap")||flag(v,"edit");}
string id(const Json& node){
    if(nonempty(field(node,"id")))return text(node,"id");
    return nonempty(field(node,"text"))?text(node,"text"):"?";
}
}
Json target_plan(const Json& frame,const Json& v){
    const auto& out=frame.at("out");
    const auto& op=text(v,"op");
    require(only(v,{"n","op","text"})&&out.is_array(),"unsupported-target");
    if(op=="closeKeyboard"){
        require(v.size()==1&&std::any_of(out.begin(),out.end(),[](auto& e){return flag(e,"focused");}),"no-focus");
        return Json::array({"keyevent","111"});
    }
    const auto n=num(v,"n");
    require(n>0&&n<=i64(out.size()),"missing-target");
    const auto& e=out.at(n-1);
    auto r=box(e.at("box"));
    require(inside(r,frame.at("shot")),"offscreen");
    auto x=std::to_string((r[0]+r[2])/2),y=std::to_string((r[1]+r[3])/2);
    if(op=="tap"){
        require(control(e)&&v.size()==2,"target-unavailable");
        return Json::array({"tap",x,y});
    }
    if(op=="type"){
        const auto& chars=text(v,"text");
        require(flag(e,"edit")&&flag(e,"focused")&&!chars.empty()&&chars.size()<=48&&
            chars.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==string::npos,"type-refused");
        return Json::array({"text",chars});
    }
    require(v.size()==2&&(op=="down"||op=="up")&&flag(e,"scroll"),"unsupported-action");
    int dy=int(std::round((r[3]-r[1])*0.2));
    int a=r[1]+dy,b=r[3]-dy;require(b>a,"invalid-swipe");
    if(op=="up")std::swap(a,b);
    return Json::array({"swipe",x,std::to_string(b),x,std::to_string(a),"420"});
}
Json inspect_frame(const Environment& env,const fs::path& stem){
    auto path=fs::path(stem.string()+".png");
    auto frame=read_json(stem.string()+".frame.json");
    auto bytes=read_file(path);
    auto u32=[&](size_t k){
        i64 n=0;
        for(size_t j=0;j<4;j++)n=256*n+static_cast<unsigned char>(bytes.at(k+j));
        return n;
    };
    const auto& shot=frame.at("shot");
    require(bytes.size()>=24&&sha(bytes)==text(shot,"sha")&&u32(16)==num(shot,"w")&&u32(20)==num(shot,"h"),"frame-witness-mismatch");
    const auto& metrics=frame.at("metrics");const auto& nodes=metrics.at("nodes");const auto& tree=frame.at("out");
    auto density=metrics.at("density").get<double>();
    require(nodes.is_array()&&tree.is_array()&&std::isfinite(density)&&density>0,"invalid-metrics");
    Json violations=arr(),taps=arr(),labels=arr(),all=arr();
    auto report=[&](string kind,const Json& node){violations.push_back(Json::array({kind,id(node)}));};
    for(const auto& node:nodes){
        auto r=box(node.at("rect")),v=box(node.at("shown"));
        if(equal(r,v)){all.push_back(node);continue;}
        if(!flag(node,"tap")&&!nonempty(field(node,"text")))continue;
        bool vertical=false;
        for(const auto& e:tree)if(flag(e,"scroll")){
            auto scroll=box(e.at("box"));
            if(v[0]>=scroll[0]&&v[1]>=scroll[1]&&v[2]<=scroll[2]&&v[3]<=scroll[3]&&
                (std::abs(v[1]-scroll[1])<2||std::abs(v[3]-scroll[3])<2)&&r[0]==v[0]&&r[2]==v[2])vertical=true;
        }
        if(!vertical)report("parent-clip",node);
    }
    for(const auto& e:tree)if(control(e)){
        auto matches=[&](auto& n){return flag(n,"tap")&&text(n,"id")==text(e,"id")&&equal(box(n.at("shown")),box(e.at("box")));};
        if(!std::any_of(nodes.begin(),nodes.end(),matches))report("coordinate-mismatch",e);
    }
    for(const auto& node:all){
        auto r=box(node.at("rect"));
        if(flag(node,"tap")){
            taps.push_back(node);
            if(flag(node,"brokenWord"))report("broken-word",node);
        }
        if(flag(node,"ellipsis"))report("truncated",node);
        if(flag(node,"cropped"))report("content-height",node);
        if(flag(node,"tap")&&(std::min(r[2]-r[0],r[3]-r[1])+0.5)/density<48)report("hitbox",node);
        if(!inside(r,shot))report("outside",node);
        else if(nonempty(field(node,"text"))&&has(node,"fg"))labels.push_back(node);
    }
    for(const auto* group:{&taps,&labels}){
        for(size_t i=0;i<group->size();i++)for(size_t j=i+1;j<group->size();j++){
            auto& a=group->at(i);auto& b=group->at(j);
            if(overlap(box(a.at("rect")),box(b.at("rect"))))violations.push_back(Json::array({"overlap",id(a),id(b)}));
        }
    }
    std::ostringstream input;
    for(const auto& label:labels){
        for(int coord:box(label.at("rect")))input<<coord<<" ";
        input<<label.at("fg")<<"\n";
    }
    auto r=execute(env.bin/"pixels",{path.string()},input.str(),10000);
    require(r.ok()&&sha(read_file(path))==text(shot,"sha"),"invalid-pixel-sample");
    std::istringstream samples(r.out);
    double lowest=22;
    Json details=arr();
    for(const auto& label:labels){
        i64 ink,fg,bg;double contrast;
        require(bool(samples>>ink>>fg>>bg>>contrast)&&std::isfinite(contrast),"missing-sample");
        if(ink<5)report("missing-glyphs",label);
        if(contrast<4.5)report("contrast",label);
        lowest=std::min(lowest,contrast);
        details.push_back({{"element",id(label)},{"ink",ink},{"fg",fg},{"bg",bg},{"ratio",contrast}});
    }
    string extra;require(!(samples>>extra),"extra-sample");
    if(taps.empty()||labels.empty())violations.push_back(Json::array({"empty"}));
    for(const auto& tap:taps){
        auto matches=[&](auto& e){return control(e)&&text(e,"id")==text(tap,"id");};
        if(!std::any_of(tree.begin(),tree.end(),matches))report("inaccessible",tap);
    }
    return {{"violations",violations},{"samples",details.size()},{"details",details},{"pass",violations.empty()},
        {"minContrast",labels.empty()?Json(nullptr):Json(lowest)},{"taps",taps.size()},{"partiallyScrolled",nodes.size()-all.size()}};
}
} // namespace proof
