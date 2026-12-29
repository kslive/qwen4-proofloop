#include "script.hpp"
using namespace proof;
namespace {
Json one(const Json& value){return {{"ok",true},{"outputs",Json::array({value})}};}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        for(auto& row:Json::array({Json{1,1,1,"both-match"},Json{1,2,1,"only-original-matches"},
              Json{1,2,2,"only-candidate-matches"},Json{1,1,2,"same-output-neither-matches"},
              Json{1,2,3,"distinct-outputs-neither-matches"}})){
            auto kind=witness_kind(row[0],row[1],row[2]);
            s.check(row[3]==kind&&!witness_hint(kind).empty(),"witness-class");
        }
        auto bad=[](){return Json{{"ok",false},{"stage","compiler"},{"error","not built"}};};
        auto subject=Json::array({"a","b"}),other=Json::array({"a","c"});
        auto expect=one(subject),old=one(other);
        s.check(audit_witness(true,subject,expect,old,expect)=="verified","reference");
        s.check(audit_witness(false,subject,expect,old,expect)=="outside-input-contract","domain");
        s.check(audit_witness(true,subject,expect,old,old)=="candidate-does-not-fix-case","no-fix");
        s.check(audit_witness(true,subject,old,old,expect)=="incorrect-expectation","model-agrees-with-itself");
        s.check(audit_witness(true,subject,expect,expect,expect)=="does-not-expose-original-defect","weak-check");
        s.check(audit_witness(true,subject,bad(),old,expect)=="reference-run-unavailable","failed-reference");
        s.check(audit_witness(true,subject,expect,bad(),expect)=="original-run-unavailable","failed-original");
        s.check(audit_witness(true,subject,expect,old,bad())=="candidate-run-unavailable","failed-candidate");
        const auto inputs=Json::array({"test"});
        auto diff=contrast_runs(inputs,old,expect);
        s.check(num(diff,"different")==1&&text(diff["changes"][0]["firstDifference"],"path")=="$[1]","first-difference");
        s.check(diff.dump().find("expected")==string::npos,"no-oracle-label");
        s.check(num(contrast_runs(inputs,expect,expect),"different")==0,"no-differences");
        s.check(text(contrast_runs(inputs,bad(),expect),"status")=="unavailable","not-observed");
        s.rejects([&](){contrast_runs(Json::array({1,2}),expect,old);},"wrong-shapes");
        auto p=test::example(s.env);
        auto opts=s.opts;auto t=initial(p,opts);Inference c;
        Journal j(s.env,s.dir/"workspace");
        Turn turn{s.env,p,s.dir,opts,c,j,t};
        auto op=Json{{"trial",{{"inputs",inputs},{"contrast",true}}}};
        s.rejects([&](){turn.experiment(op);},"no-source-program");
        p.brief.stack="cpp";p.brief.outputs={{"src/run.cpp","source"}};
        p.brief.files={{"src/run.cpp",R"cpp(#include <vector>
#include <string>
using Lines=std::vector<std::string>;
Lines simulate(const Lines& input){return input;}
)cpp"}};
        t=initial(p,opts);
        s.rejects([&](){turn.experiment({{"trial",{{"contrast",true}}}});},"no-inputs");
        auto invalid=op;invalid["trial"]["contrast"]=1;
        s.rejects([&](){turn.experiment(invalid);},"wrong-flag");
        opts.worker=true;
        s.rejects([&](){turn.experiment(op);},"worker");
        opts.worker=false;
#ifdef __APPLE__
        op["trial"]["inputs"]=Json::array({Json::array({"a","b"}),Json::array({"a"})});
        t["files"]["src/run.cpp"]=R"cpp(#include <vector>
#include <string>
using Lines=std::vector<std::string>;
Lines simulate(const Lines& input){return Lines{input.front()};}
)cpp";
        t["hash"]=fingerprint(t.at("files"));
        auto before=t.at("files");
        auto log=turn.experiment(op);
        s.check(log.find("\"different\":1")!=string::npos&&log.find("originalLength")!=string::npos,"real-source-difference");
        s.check(same(before,t.at("files"))&&!has(t,"candidate")&&!flag(t,"submitted")&&!has(t,"tests"),"no-edit-no-approval");
#endif
        std::cout<<s.passed<<" regression diagnostics passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
