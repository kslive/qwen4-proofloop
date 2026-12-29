#include "script.hpp"
using namespace proof;
namespace {
void hints(test::Suite& s){
    auto p=test::example(s.env);
    const string literal="Plain café\n     with white\tspace";
    const string approx="Plain café with white space";
    p.visible[0]["equals"]=literal;p.hidden[0]["equals"]=literal;p.seal(s.env);
    auto opts=s.opts;opts.assure=true;
    auto ready=parse(R"({"decision":"ready","items":[
        {"ids":["R1","C1","F1"],"path":"one.txt","quote":"","why":"private reviewer reason"},
        {"ids":["F2"],"path":"two.txt","quote":"Pine","why":"Correct second name"}
    ]})");
    ready["items"][0]["quote"]=literal;
    auto wrong=ready;wrong["items"][0]["quote"]=approx;
    auto fill=test::solve;fill["changes"][0]["content"]=literal;
    Json files={{"one.txt",literal},{"two.txt","Pine"}};
    auto tips=citation_hints(p.brief,files,wrong);
    s.check(tips.size()==1&&text(tips[0],"literal")==literal&&num(tips[0],"offset")==0&&text(tips[0],"file")=="F1","literal-only");
    s.check(citation_hints(p.brief,files,ready).empty(),"already-exact");
    for(string modified:{literal+" "+literal,string("unknown"),string("Plain cafe with white space"),string("Plain caféwith white space")}){
        files["one.txt"]=modified;
        s.check(citation_hints(p.brief,files,wrong).empty(),"no-ambiguous-normalization");
    }
    auto forged=wrong;forged["items"][0]["path"]="other.txt";
    files["other.txt"]=literal;
    s.check(citation_hints(p.brief,files,forged).empty(),"only-declared-output");
    test::Script tape({test::plan,fill,test::pass,wrong,ready});
    auto dir=s.dir/"quotes";
    auto t=play(s.env,p,dir,opts,tape.client());
    s.check(flag(t,"submitted")&&num(t,"formatErrors")==1&&num(t,"edits")==1&&num(t,"calls")==5,"strict-refusal-then-retry");
    auto prompt=text(tape.requests.at(4),"user");
    s.check(prompt.find("copy-exact-bytes-from-F1-for-item-1")!=string::npos&&prompt.find("Possible near matches")!=string::npos&&
        prompt.find("private reviewer reason")==string::npos&&prompt.find("tool-failed")==string::npos,"feedback-no-inherited-opinion");
    s.check(same(t.at("coverage").at("response"),ready)&&text(grade(s.env,p,dir,opts).at("gate"),"action")=="accept","exact-replacement");
    auto bad=t;bad["coverage"]["response"]=wrong;
    s.rejects([&](){verify_coverage(p,bad);},"near-match-not-proof");
    auto missing=ready;missing["items"].erase(missing["items"].begin());
    auto wrong_path=ready;wrong_path["items"][0]["path"]="untrusted/../name";
    auto unknown=ready;unknown["items"][0]["ids"][0]="untrusted/id";
    test::Script retry({test::plan,fill,test::pass,missing,wrong_path,unknown,ready});
    auto q=play(s.env,p,s.dir/"mistakes",opts,retry.client());
    s.check(num(q,"formatErrors")==3&&flag(q,"frozen"),"all-errors-visible");
    for(size_t i=4;i<7;++i){
        auto request=text(retry.requests.at(i),"user");
        s.check(request.find("untrusted/")==string::npos&&request.find("tool-failed")==string::npos,"no-injected-diagnostic");
    }
}
void exercise(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.assure=true;
    p.brief.update="The first name goes in the first file.\nLeave the second title intact.";
    p.seal(s.env);
    auto map=obligations(p.brief);
    s.check(map.size()==6&&text(map.at("F1"),"path")=="one.txt"&&has(map,"U2"),"obligations");
    auto ready=parse(R"({"decision":"ready","items":[
        {"ids":["R1","C1","F1","U1"],"path":"one.txt","quote":"Cedar","why":"First name is capitalized."},
        {"ids":["F2","U2"],"path":"two.txt","quote":"Pine","why":"The second file contains the other title."}
    ]})");
    auto secret=test::solve;secret["done"]="private-author-summary";
    auto pass=test::pass;pass["evidence"]="private-review-note";
    auto plan=test::plan;plan["proposal"]="private-suggestion";
    auto wrong=ready;wrong["items"][0]["quote"]="Olive";
    test::Script tape({test::read,plan,secret,pass,wrong,ready});
    auto dir=s.dir/"closure";
    auto t=play(s.env,p,dir,opts,tape.client());
    s.check(num(t,"calls")==6&&num(t,"formatErrors")==1&&flag(t,"submitted")&&
            num(t.at("coverage"),"covered")==6&&num(t,"edits")==1,"no-edit-on-evidence");
    for(size_t n:{4,5}){
        const auto& q=tape.requests[n];
        auto text_body=q.dump();
        s.check(text(q,"role")=="check"&&text_body.find("U2")!=string::npos,"separate-review");
        for(string bad:{"private-author-summary","private-review-note","private-suggestion","protected-first"})
            s.check(text_body.find(bad)==string::npos,"no-inherited-conclusions");
    }
    auto v=grade(s.env,p,dir,opts);
    s.check(text(v.at("gate"),"action")=="accept"&&num(v["evidence"],"required")==6,"accepted");
    auto audit=v.at("hidden");
    for(auto raw:{R"({"covered":2})",R"({"claim":"bogus"})",R"({"recorded":false})",R"({"evidence":"different"})",
                  R"({"spec":"different"})",R"({"hash":"other"})",R"({"required":null})",R"({"receipt":""})"}){
        auto bad=t;bad["coverage"].update(parse(raw));
        s.check(text(state_gate(s.env,bad,{{"audit",audit},{"frozen",true}}),"action")!="accept","deny-forged-coverage");
        s.rejects([&](){verify_coverage(p,bad);},"corrupt-coverage");
    }
    auto bad=t;bad.erase("coverage");
    s.rejects([&](){verify_coverage(p,bad);},"missing-record");
    s.check(text(state_gate(s.env,bad),"action")=="coverage","explicit-step");
    auto no_proof=opts;no_proof.assure=false;
    s.rejects([&](){play(s.env,p,dir,no_proof,tape.client());},"cannot-downgrade");

    auto preview=t;preview.erase("coverage");preview["frozen"]=false;preview.erase("stop");
    Journal log(s.env,dir);Inference offline;
    Turn turn{s.env,p,dir,opts,offline,log,preview};
    auto swapped=ready;swapped["items"][0]["ids"]=Json::array({"R1","U1","C1","F2"});
    auto missing=ready;missing["items"][1]["ids"]=Json::array({"F2"});
    auto fake=ready;fake["items"][0]["ids"].push_back("R99");
    auto input=ready;input["items"][1]["path"]="trees";
    auto action=ready;action["done"]="approval";
    auto empty=ready;empty["items"][0]["quote"]="";
    for(auto& response:vector<Json>{swapped,missing,fake,input,action,empty}){
        s.rejects([&](){turn.assess_coverage(response);},"refuse-implausible-evidence");
        s.check(!has(preview,"coverage")&&preview.at("files")==t.at("files"),"no-partial-evidence");
    }
    auto challenge=parse(R"({"decision":"issue","id":"C1","why":"The second name should be lowercase."})");
    auto rebut=parse(R"({"rebuttal":"The contract requires capitalization."})");
    test::Script contested({test::read,test::plan,test::solve,test::pass,challenge,test::done,rebut,test::pass,test::done,ready});
    auto disputed=s.dir/"dispute";
    auto recovered=play(s.env,p,disputed,opts,contested.client());
    s.check(num(recovered,"formatErrors")==1&&num(recovered,"calls")==10&&num(recovered,"edits")==1,"resolve-disagreement");
    s.check(text(grade(s.env,p,disputed,opts)["gate"],"action")=="accept","rechecked");
    auto mismatch=p;mismatch.hidden[1]["equals"]="Oak";mismatch.seal(s.env);
    test::Script consensus({test::read,test::plan,test::solve,test::pass,ready});
    auto wrongdir=s.dir/"consensus";
    play(s.env,mismatch,wrongdir,opts,consensus.client());
    s.check(text(delivery(s.env,mismatch,wrongdir,opts)["gate"],"action")=="reject"&&!present(wrongdir/"delivery"),"consensus-is-not-authority");
    auto old=read_json(dir/"turn-6.json");
    old["result"]["text"]=wrong.dump();write_json(dir/"turn-6.json",old);
    s.rejects([&](){grade(s.env,p,dir,opts);},"tampered-evaluation");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);hints(s);
        std::cout<<s.passed<<" coverage checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
