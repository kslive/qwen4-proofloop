#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto forecast=parse(R"({"predictions":[{"value":{"rows":["Cedar","\\\"}] [}"," \u0000 "]}}],"evidence":"independent"})");
    auto raw=forecast.dump();
    auto input="  "+raw+"  ]}\r\n";
    auto frame=data_frame("forecast",input);
    s.check(frame&&same(frame->value,forecast)&&text(frame->receipt,"source")==sha(input)&&
        text(frame->receipt,"object")==sha(raw)&&num(frame->receipt,"byte")==2&&
        num(frame->receipt,"length")==i64(raw.size())&&text(frame->receipt,"suffix")=="]}","unmodified-object");
    s.rejects([&](){action(input);},"strict-action");
    for(const string mode:{"work","recover","patch","design","explore","review","coverage","choose","rebuild","alternate",""}){
        s.check(!data_frame(mode,input),"wrong-role");
    }
    for(const string suffix:{""," \n","\n{}","} {","}}done","} []","}\n}","/* ok */","}}}}}}}}}}}}}}}}","]","],}","}```"}){
        s.check(!data_frame("forecast",raw+suffix),"trailing-token");
    }
    for(const string prefix:{"ok","[","```json\n","}","{}\n","\\","\""}){
        s.check(!data_frame("forecast",prefix+input),"leading-token");
    }
    auto nul=raw+string(1,'\0')+raw;
    s.rejects([&](){action(nul);},"nul-is-not-a-frame-boundary");
    s.check(!data_frame("forecast",nul+"}"),"embedded-nul");
    s.check(!data_frame("forecast",R"({"predictions":[],"evidence":"a","evid\u0065nce":"b"}})"),"duplicate-key");
    s.check(!data_frame("forecast",R"({"predictions":[],"evidence":"a","done":"yes"}})"),"extra-key");
    s.check(!data_frame("forecast",R"({"predictions":[{],"evidence":"a"}})"),"crossed");
    s.check(!data_frame("forecast",R"({"predictions":[],"evidence":"a\q"}})"),"invalid-escape");
    s.check(!data_frame("forecast",R"({"uncertain":"maybe"}})"),"no-implicit-waiver");
    string too_deep=string(190,'[')+string(190,']');
    s.check(!data_frame("forecast","{\"predictions\":"+too_deep+",\"evidence\":\"a\"}}"),"too-deep");
    for(const string key:{"done","changes","run","delegate","query","restore","trial","adopt","verdict","compute","approve","change","decision","skip","choose","citation","hypothesis"}){
        auto op=Json{{key,arr()}}.dump()+"}";
        for(const string mode:{"work","review","coverage","forecast","choose","patch","recover","design"})
            s.check(!data_frame(mode,op),"authority-"+key);
    }
    for(const string key:{"read","find","inspect","compare","history","page","recall"}){
        auto op=Json{{key,"test"}};
        s.check(bool(data_frame("work",op.dump()+"}")),"read-only-"+key);
        op["done"]="finished";
        s.check(!data_frame("work",op.dump()+"}"),"compound-"+key);
    }
    const auto& env=s.env;
    auto p=test::example(env);
    p.predictions=[](const Json&){
        return vector<Expectation>{{"input","Cedar","private"}};
    };
    p.seal(env);
    const auto claim=parse(R"({"predictions":[{"value":"Cedar"}],"evidence":"tree"})");
    const auto full=claim.dump()+"]}";
    test::Script a({test::plan,test::solve,full,test::pass});
    auto dir=s.dir/"ok";auto t=play(env,p,dir,s.opts,a.client());
    s.check(flag(t,"submitted")&&text(t.at("forecast"),"outcome")=="agree"&&a.requests.size()==4,"continued");
    s.check(frame_count(t)==1&&num(t,"formatErrors")==0&&same(t.at("forecast").at("reply"),claim),"receipt");
    s.check(text(read_json(dir/"turn-3.json").at("result"),"text")==full,"raw-preserved");
    s.check(text(grade(env,p,dir,s.opts).at("gate"),"action")=="accept"&&num(stats(t),"dataFrames")==1,"accepted");
    auto r=play(env,p,dir,s.opts,Inference{});
    s.check(same(r,t),"replay-no-transport");
    auto different=claim;different["predictions"][0]["value"]="Birch";
    test::Script b({test::plan,test::solve,different.dump()+"}",test::pass,test::pass,test::pass,test::pass});
    auto d=play(env,p,s.dir/"dispute",s.opts,b.client());
    s.check(text(d.at("forecast"),"outcome")=="dispute"&&text(d,"stop")=="stalled","mismatch-survives");
    s.check(text(grade(env,p,s.dir/"dispute",s.opts).at("gate"),"action")=="reject","disagreement-not-accepted");
    auto malformed=claim;malformed["predictions"].push_back(Json{{"value","extra"}});
    test::Script c({test::plan,test::solve,malformed.dump()+"}",claim,test::pass});
    auto u=play(env,p,s.dir/"semantic",s.opts,c.client());
    s.check(frame_count(u)==1&&num(u,"formatErrors")==1&&flag(u.at("meter")[2],"invalid")&&
        text(u.at("forecast"),"outcome")=="agree","size-must-match");
    test::Script strict({test::plan,test::solve,claim,test::pass.dump()+"}",test::pass});
    auto v=play(env,p,s.dir/"strict",s.opts,strict.client());
    s.check(num(v,"formatErrors")==1&&frame_count(v)==0&&strict.requests.size()==5,"no-implicit-approval");
    auto only=Json{{"read",Json::array({"trees"})}}.dump()+"}";
    test::Script minimal({only,test::solve});
    auto off=s.opts;off.guided=false;off.arm="control";
    auto m=play(env,test::example(env),s.dir/"control",off,minimal.client());
    s.check(!frame_count(m)&&num(m,"formatErrors")==1,"frozen-comparator");
    auto altered=t;
    altered["meter"][2]["dataFrame"]["suffix"]="}";
    Journal(env,dir).save(altered);
    s.rejects([&](){play(env,p,dir,s.opts,Inference{});},"receipt-altered");
    altered=t;altered["meter"][2].erase("dataFrame");Journal(env,dir).save(altered);
    s.rejects([&](){grade(env,p,dir,s.opts);},"receipt-removed");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" data framing assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
