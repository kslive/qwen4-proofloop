#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto f=compare_case("🚅é","🚅e\u0301");
    s.check(num(f,"byte")==4&&num(f,"utf16")==2&&num(f,"scalar")==1&&flag(f,"sameNFC"),"unicode-coordinates");
    s.check(text(compare_case("日🚅","日🚂"),"expectedCode")=="U+1F685","common-utf8-prefix");
    s.check(text(compare_case("a","ab"),"expectedCode")=="END"&&!flag(compare_case("a","A"),"sameNFC"),"strict-byte-match");
    s.check(compare_case(1,1).is_null()&&text(compare_case(obj(),Json{{"unexpected",1}}),"reason")=="extra","structural");
    auto diff=compare_case(parse(R"({"v":[1,"hello"]})"),parse(R"({"v":[1,"hallo"]})"));
    s.check(text(diff,"path")==R"($["v"][1])"&&num(diff,"byte")==1,"nested");

    auto p=test::example(s.env);auto opts=s.opts;auto dir=s.dir/"snapshots";
    auto first=test::solve;first.erase("done");
    first["changes"][1]["content"]="Elm";
    auto second=test::solve;second.erase("done");
    second["changes"][0]["content"]="Fir";
    test::Script start({test::plan,first,second});
    opts.can_start=[&](){return start.requests.size()<3;};
    auto t=play(s.env,p,dir,opts,start.client());
    s.check(t["revisions"].size()==2&&num(t["tests"],"passed")==1,"opposite-results");
    Journal log(s.env,dir);
    auto before=t.at("files");
    auto frame=log.frame(num(t["revisions"][0],"frame"));
    s.check(frame["files"]["one.txt"]=="Cedar"&&log.previous["files"]["one.txt"]=="Fir","history");
    for(i64 idx:{-1,0,10000000})s.rejects([&](){log.frame(idx);},"invalid-frame");
    Inference offline;
    Turn turn{s.env,p,dir,opts,offline,log,t};
    auto notice=turn.revisions();
    s.check(notice.find("formerlyPassing")!=string::npos&&notice.find("newlyPassing")!=string::npos,"regression-despite-same-total");
    auto found=turn.restore(Json{{"compare","R1"}});
    s.check(found.find("Cedar")!=string::npos&&t["files"]==before,"read-only-diff");
    for(const auto raw:{R"({"restore":{"from":"R1","paths":["one.txt","one.txt"]}})",
                         R"({"restore":{"from":"R1","paths":["trees"]}})",
                         R"({"restore":{"from":"R2","paths":["two.txt"]}})",
                         R"({"compare":"R0"})",R"({"compare":"R1","done":"done"})",
                         R"({"restore":{"from":"R1","paths":[]}})"})
        s.rejects([&](){turn.restore(parse(raw));},"invalid-restore");
    s.check(t["files"]==before,"no-partial-write");
    auto restored=parse(R"({"restore":{"from":"R1","paths":["one.txt"]}})");
    auto check=[&](Json scratch,string name){
        Turn copy{s.env,p,dir,opts,offline,log,scratch};
        s.rejects([&](){copy.restore(restored);},name);
        s.check(scratch["files"]==before,"untouched-on-refusal");
    };
    auto forged=t;forged["revisions"][0]["evidence"]["group first"]=false;
    check(forged,"forged");
    forged=t;forged["tests"]["hash"]=sha("stale");
    check(forged,"stale-checks");
    forged=t;forged["revisions"][0]["frame"]=1;
    check(forged,"wrong-frame");
    opts.can_start=[](){return true;};
    test::Script finish({Json{{"compare","R1"}},restored,test::pass,test::done});
    auto end=play(s.env,p,dir,opts,finish.client());
    s.check(end["files"]["one.txt"]=="Cedar"&&end["files"]["two.txt"]=="Pine"&&num(end,"edits")==3&&
        num(end,"testRuns")==3&&end["restores"].size()==1,"selective-recovery");
    auto v=grade(s.env,p,dir,opts);
    s.check(text(v["gate"],"action")=="accept"&&num(v["hidden"],"passed")==2,"fresh-audit");
    s.rejects([&](){log.frame(1);},"stale-journal");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" revision checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
