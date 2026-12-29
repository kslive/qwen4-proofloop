#include "script.hpp"
#include "geometry.hpp"
using namespace proof;
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        for(string name:{"before","after"}){
            auto path=s.env.root/"art"/name;
            auto frame=read_json(path.string()+".frame.json");
            auto report=inspect_frame(s.env,path);
            bool fixed=name=="after";
            s.check(flag(report,"pass")==fixed&&num(report,"samples")==i64(fixed?14:15),"frame-geometry");
            set<string> errors;
            for(const auto& item:report.at("violations"))errors.insert(str(item.at(0)));
            s.check(fixed?errors.empty():errors==set<string>{"content-height","hitbox","truncated"},"known-defects");
            i64 i=0;
            for(const auto& item:frame.at("out")){
                ++i;
                if(flag(item,"tap")&&item.at("box")[3]<frame.at("shot")["h"])break;
            }
            Json tap={{"op","tap"},{"n",i}};
            s.check(target_plan(frame,tap).at(0)=="tap","tap");
            s.rejects([&](){target_plan(frame,{{"op","type"},{"n",i},{"text","test"}});},"unfocused");
            s.rejects([&](){target_plan(frame,{{"op","unsupported"},{"n",i}});},"invalid-operation");
            auto stale=frame;stale.at("out").at(i-1)["box"][3]=num(frame.at("shot"),"h")+1;
            s.rejects([&](){target_plan(stale,tap);},"stale");
            auto prefix=s.dir/name;
            durable(prefix.string()+".png",read_file(path.string()+".png"));
            frame.at("shot")["sha"]=sha(name);
            write_json(prefix.string()+".frame.json",frame);
            s.rejects([&](){inspect_frame(s.env,prefix);},"wrong-pixels");
        }
        std::cout<<s.passed<<" geometry checks passed\n";
    }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
