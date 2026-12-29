#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto& e=s.env;
    auto opts=s.opts;auto p=test::example(e);
    const string broken=R"({"changes":[{"path":"one.txt","content":"Cedar"}},{"path":"two.txt","content":"Pine"}],"run":true})";
    auto draft=structural_draft(broken);
    s.check(draft&&draft->at("changes")==test::solve.at("changes")&&text(*draft,"operation")=="delete","repaired-only-structure");
    const auto nested=R"({"changes":[{"path":"a","content":{"input":"}]","expected":[{"k":"escaped \" ]"}]}}]})";
    s.check(!structural_draft(nested),"valid-json-ignored");
    const auto extra=R"({"changes":[{"path":"a","content":{"input":"}]","expected":[{"k":"escaped \" ]"}}]}}]})";
    auto parsed=structural_draft(extra);
    s.check(parsed&&parsed->at("changes")==parse(nested).at("changes"),"quoted-delimiters-unchanged");
    auto swapped=structural_draft(R"({"changes":[{"path":"data","content":{"records":[{"v":4}}]}]})");
    s.check(swapped&&text(*swapped,"operation")=="transpose"&&swapped->at("changes").at(0).at("content")==parse(R"({"records":[{"v":4}]})"),"adjacent-transposition");
    for(auto raw:{R"({"changes":[{"path":"one.txt","content":"x"}}})",
                  R"({"done":"finished"}})",R"({"delegate":[{"goal":"hello","write":[]}}]})",
                  R"({"changes":[{"path":"one.txt","content":"x"}}],"done":"finish"})",
                  R"({"changes":[{"path":"one.txt","content":"missing quote}}]})",
                  R"({"changes":[{"path":"one.txt","content":"x"}}],"run":true,"run":false})",
                  R"({"changes":[{"path":"one.txt","content":"x"}}}],"run":true})",
                  R"({"query":"SELECT 1","save":["one.txt"}]})",
                  R"({"changes":[{"path":"x","content":"x"}}],"run":"true"})",
                  R"({"changes":[{"path":"one.txt","content":"x"}}]})" R"({"done":"append"})"}){
        if(string_view(raw)==R"({"changes":[{"path":"one.txt","content":"x"}}})"){
            auto replaced=structural_draft(raw);
            s.check(replaced&&text(*replaced,"operation")=="replace","unique-replacement");
        }else s.check(!structural_draft(raw),"reject-unsafe-variant");
    }
    auto dir=s.dir/"scratch";
    test::Script a({test::plan,broken});
    s.rejects([&](){play(e,p,dir,opts,a.client());},"stop-after-suggestion");
    auto pending=Journal(e,dir).previous;
    s.check(pending.at("drafts").size()==1&&pending.at("files")==p.brief.files&&!flag(pending,"submitted")&&
        num(pending,"testRuns")==0&&num(pending,"edits")==0,"preview-only");
    auto id=pending.at("candidate").at("id");
    test::Script b({Json{{"inspect",id}},Json{{"adopt",id}},test::pass,test::done});
    auto complete=play(e,p,dir,opts,b.client());
    s.check(complete.at("adoptions").size()==1&&num(complete,"testRuns")==1&&num(complete,"edits")==1,"explicit-after-restart");
    s.check(text(grade(e,p,dir,opts).at("gate"),"action")=="accept","checked-after-adoption");
    auto illegal=broken;illegal.replace(illegal.find("one.txt"),7,"read-only");
    test::Script bad({test::plan,illegal,test::solve,test::pass});
    auto refused=play(e,p,s.dir/"foreign",opts,bad.client());
    s.check(refused.at("drafts").empty()&&refused.at("experiments").empty(),"validate-ownership-first");
    auto stale=s.dir/"stale";
    test::Script prev({test::plan,broken,Json{{"changes",Json::array({Json{{"path","one.txt"},{"content","New"}}})}},Json{{"adopt",id}},test::solve,test::pass});
    auto guarded=play(e,p,stale,opts,prev.client());
    s.check(num(guarded,"formatErrors")==2&&field(guarded,"adoptions").empty(),"no-stale-draft");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" draft assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
