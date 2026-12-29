#include "script.hpp"
using namespace proof;
namespace {
const auto trial=Json{{"trial",{{"changes",test::solve.at("changes")}}}};
const auto use=Json{{"scratch","apply"},{"reason","Matches the specified order and case."}};
const auto drop=Json{{"scratch","discard"},{"reason","I want to change the ordering."}};
const auto keep=Json{{"scratch","defer"},{"reason","Need another observation."}};
void exercise(test::Suite& s){
    auto p=test::example(s.env);auto options=s.opts;
    auto d=s.dir/"with-choice";
    test::Script a({test::plan,trial,trial});
    options.can_start=[&](){return a.requests.size()<3;};
    auto t=play(s.env,p,d,options,a.client());
    s.check(num(t,"calls")==3&&num(t,"edits")==0&&same(t.at("files"),p.brief.files)&&
        !flag(t,"submitted")&&!flag(t,"frozen")&&!flag(t,"waiting"),"no-implicit-adoption");
    s.check(t.at("experiments").size()==2&&flag(t.at("candidate").at("open"),"pass"),"passes-on-copy");
    s.rejects([&](){grade(s.env,p,d,s.opts);},"no-early-grade");
    test::Script b({use,test::pass,test::done});
    auto end=play(s.env,p,d,s.opts,b.client());
    s.check(b.requests.size()==3&&text(b.requests.front(),"role")=="author"&&
        text(b.requests.front(),"system").find("scratch patch")!=string::npos,"focused-author");
    const auto& prompt=text(b.requests.front(),"user");
    s.check(prompt.find("Cedar")!=string::npos&&prompt.find("Pine")!=string::npos&&
        prompt.find("protected-first")==string::npos,"only-open-observations");
    s.check(end.at("adoptions").size()==1&&num(end,"edits")==1&&num(end,"testRuns")==1&&
        num(end,"formatErrors")==0&&flag(end,"submitted"),"explicit-adoption-tested");
    s.check(text(grade(s.env,p,d,s.opts).at("gate"),"action")=="accept","checked-to-completion");
    const auto& receipt=end.at("meter")[3];const auto& context=end.at("context")[3];
    auto raw=read_json(d/"turn-4.json").at("result");
    verify_scratch_call(end,receipt,context,raw);
    for(const string key:{"base","id","after","evidence","key"}){
        auto bad=receipt;bad["scratchChoice"][key]=sha("wrong");
        s.rejects([&](){verify_scratch_call(end,bad,context,raw);},"drift-"+key);
    }
    auto denied=raw;denied["text"]=drop.dump();
    s.rejects([&](){verify_scratch_call(end,receipt,context,denied);},"substitute-decision");
    auto bad=end;bad["adoptions"]=arr();
    s.rejects([&](){verify_scratch_call(bad,receipt,context,raw);},"missing-adoption");
    bad=end;bad["experiments"][0]["id"]=sha("different");
    s.rejects([&](){verify_scratch_call(bad,receipt,context,raw);},"changed-observation");
    bad=end;bad["meter"][4]["revision"]=sha("other");
    s.rejects([&](){verify_scratch_call(bad,receipt,context,raw);},"revision-changed");
    // All negative cases stop before returning to normal author actions.
    vector<Json> negative={drop,keep,test::done,test::solve,Json{{"delegate",arr()}},
        Json{{"scratch","apply"}},Json{{"scratch","apply"},{"reason"," "}},
        Json{{"scratch","yes"},{"reason","looks good"}},
        Json{{"scratch","apply"},{"reason","ok"},{"done","done"}},"not an object"};
    for(size_t i=0;i<negative.size();++i){
        auto dir=s.dir/("no-apply-"+std::to_string(i));
        auto o=s.opts;o.team=true;o.force_compact=true;
        test::Script script({test::plan,trial,trial,negative[i]});
        o.can_start=[&](){return script.requests.size()<4;};
        auto work=play(s.env,p,dir,o,script.client());
        s.check(script.requests.size()==4&&num(work,"edits")==0&&same(work.at("files"),p.brief.files)&&
            !flag(work,"submitted")&&field(work,"adoptions").empty(),"negative-did-not-apply");
        s.check(has(work,"candidate")==(i!=0)&&num(work,"formatErrors")==i64(i>=2),"only-explicit-discard");
        s.check(text(work.at("meter").back(),"action")=="decide"&&work.at("batches").empty(),"no-delegation-in-choice");
    }
    auto control=[&](string name,const Json& x,const Json& y){
        test::Script script({test::plan,x,y,test::solve,test::pass});
        auto w=play(s.env,p,s.dir/name,s.opts,script.client());
        s.check(num(w,"calls")==5&&num(w,"edits")==1&&num(w,"formatErrors")==0,"ordinary-"+name);
        for(auto& step:w.at("meter"))s.check(!has(step,"scratchChoice"),"no-unwanted-choice-"+name);
    };
    auto partial=trial;partial["trial"]["changes"][1]["content"]="Elm";
    control("failed",partial,partial);
    control("mismatch",partial,trial);
    for(bool durable:{true,false}){
        auto dir=s.dir/(durable?"saved-decision":"lost-decision");
        test::Script start({test::plan,trial,trial});
        s.rejects([&](){play(s.env,p,dir,s.opts,start.client());},"interrupted-choice");
        auto progress=read_json(dir/"state.json");
        auto pending=progress.at("context").back();
        s.check(flag(progress,"waiting")&&text(pending,"action")=="decide"&&has(pending,"scratchChoice")&&
            num(progress,"calls")==3&&same(progress.at("files"),p.brief.files),"bound-decision-not-executed");
        test::Script rest({test::pass,test::done});
        if(durable){
            auto reply=test::make_reply(Json{{"role","author"},{"effort","high"}},use);
            bind_file(dir/"turn-4.json",Json{{"request",pending.at("request")},{"result",reply}});
        }else rest.replies.insert(rest.replies.begin(),use);
        auto resumed=play(s.env,p,dir,s.opts,rest.client());
        s.check(resumed.at("adoptions").size()==1&&num(resumed,"abandoned")==i64(!durable)&&
                rest.requests.size()==size_t(durable?2:3)&&num(resumed,"edits")==1,"resume-once");
        s.check(text(grade(s.env,p,dir,s.opts).at("gate"),"action")=="accept","checked-after-replay");
    }
    // A passing copy can be wrong under the sealed evaluator.
    auto weak=test::example(s.env);
    weak.visible.erase(weak.visible.begin()+1);weak.seal(s.env);
    auto weakPath=s.dir/"coincidence";
    test::Script mistaken({test::plan,partial,partial,use,test::pass,test::done});
    auto proposed=play(s.env,weak,weakPath,s.opts,mistaken.client());
    s.check(num(proposed,"edits")==1&&flag(proposed,"submitted"),"explicit-mistake");
    auto deniedResult=grade(s.env,weak,weakPath,s.opts);
    s.check(!flag(deniedResult.at("hidden"),"pass")&&text(deniedResult.at("gate"),"action")!="accept","no-shortcut-to-acceptance");
    test::Script bypass({test::plan,trial,trial,keep,trial,trial,test::solve,test::pass});
    auto z=play(s.env,p,s.dir/"no-repeated-choice",s.opts,bypass.client());
    size_t choices=0;for(auto& tick:z.at("meter"))choices+=has(tick,"scratchChoice");
    s.check(choices==1&&field(z,"adoptions").empty(),"no-repeated-decision");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" scratch decision assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
