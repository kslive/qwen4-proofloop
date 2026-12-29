#include "script.hpp"
using namespace proof;
namespace {
void shapes(test::Suite& s){
    Json input=Json::array({"put x","get x"});
    for(const string driver:{"cpp","kt","swift"}){
        for(const auto& ok:{arr(),Json::array({"x",""}),Json::array({"other"})}){
            check_prediction_shape(driver,input,ok);
            s.check(true,"strings-do-not-imply-correctness");
        }
        for(const auto& bad:{obj(),Json::array({4}),Json("x")})
            s.rejects([&](){check_prediction_shape(driver,input,bad);},"command-shape");
    }
    const auto request=parse(R"({"init":{},"ops":[["press","more"]]})");
    const auto frame=parse(R"({"text":{"count":"1"},"enabled":["more"],"events":[]})");
    const auto trace=Json::array({frame,frame});
    check_prediction_shape("rn",request,trace);
    for(const auto& bad:{Json{{"src/demo.tsx","source"}},arr(),Json::array({frame}),Json::array({frame,frame,frame})})
        s.rejects([&](){check_prediction_shape("rn",request,bad);},"snapshot-count");
    for(auto raw:{R"({"extra":"x"})",R"({"text":{"count":9}})",R"({"enabled":[1]})",R"({"events":{}})",R"({"text":true})"}){
        auto bad=trace;bad[1].update(parse(raw));
        s.rejects([&](){check_prediction_shape("rn",request,bad);},"snapshot-fields");
    }
    for(auto& flexible:{obj(),arr(),Json("answer"),Json(12),nil}){
        check_prediction_shape("js",request,flexible);
        check_prediction_shape("artifact",request,flexible);
        s.check(true,"unknown-structure-remains-open");
    }
}
void exercise(test::Suite& s){
    auto& e=s.env;
    auto opts=s.opts;auto p=test::example(e);
    p.predictions=[](const Json& files){
        return vector<Expectation>{{"first",parse(text(files,"claim.json")),"private-group-label"}};
    };
    p.brief.files["claim.json"]="null";
    p.brief.outputs["claim.json"]="json";
    p.hidden.push_back({{"id","independent-claim"},{"path","claim.json"},{"equals","Cedar"}});
    p.seal(e);
    auto solution=test::solve;
    solution["changes"].push_back({{"path","claim.json"},{"content",R"("Cedar")"}});
    auto mistake=solution;
    mistake["changes"][2]["content"]=R"("WrongAnswerMarker")";
    auto prediction=parse(R"({"predictions":[{"value":"Cedar"}],"evidence":"the first tree capitalized"})");
    auto issue=parse(R"({"verdict":"issue","evidence":"the claim did not identify the first tree"})");
    auto repair=parse(R"({"changes":[{"path":"claim.json","content":"\"Cedar\""}],"done":"corrected the claim"})");
    test::Script a({test::plan,mistake,prediction,issue,repair,prediction,test::pass});
    auto dir=s.dir/"correct";
    auto t=play(e,p,dir,opts,a.client());
    s.check(num(t,"calls")==7&&num(t,"testRuns")==2&&text(t.at("forecast"),"outcome")=="agree","new-forecast-after-change");
    const auto& q=a.requests[2];
    for(string word:{"WrongAnswerMarker","private-group-label","protected-first","correct output","verified","Open checks","Suggested plan"})
        s.check(q.dump().find(word)==string::npos,"blind-"+word);
    s.check(text(q,"user").find("cedar")!=string::npos&&text(q,"role")=="check","immutable-input");
    s.check(text(a.requests[3],"user").find("dispute")!=string::npos,"difference-forwarded");
    s.check(text(grade(e,p,dir,opts).at("gate"),"action")=="accept","repaired");
    auto audit=p.evaluate(e,t.at("files"),true);
    auto invalid=t;invalid["forecast"]["ticket"]=sha("changed");
    s.check(text(state_gate(e,invalid,{{"audit",audit},{"frozen",true}}),"action")=="reject","wrong-ticket");
    invalid=t;invalid["forecast"].erase("recorded");
    s.check(text(state_gate(e,invalid),"action")=="forecast","no-unrecorded-review");
    invalid=t;invalid["forecast"]["reply"]["predictions"][0]["value"]="Horse";
    s.rejects([&](){verify_forecast(p,invalid);},"answer-tamper");
    auto challenge=prediction;
    challenge["predictions"][0]["value"]="Oak";
    auto cited=test::pass;
    cited["citation"]={{"source","contract"},{"quote","Capitalize names."}};
    auto invented=cited;
    invented["citation"]["quote"]="An invented citation.";
    test::Script b({test::plan,solution,challenge,invented,cited});
    auto ok=play(e,p,s.dir/"false-alarm",opts,b.client());
    s.check(num(ok,"formatErrors")==1&&flag(ok.at("review"),"grounded")&&text(ok.at("forecast"),"outcome")=="dispute","refute-bad-prediction");
    s.check(text(grade(e,p,s.dir/"false-alarm",opts).at("gate"),"action")=="accept","no-false-rejection");
    s.check(text(b.requests.at(4),"user").find("citation-must-match-immutable-source")!=string::npos,"reviewer-has-retry-reason");
    auto wrongField=cited;
    wrongField["citation"]["source"]="request";
    test::Script misnamed({test::plan,solution,challenge,wrongField});
    auto complete=play(e,p,s.dir/"misnamed",opts,misnamed.client());
    s.check(text(complete.at("review"),"resolvedSource")=="contract"&&complete.at("review").at("citation")==wrongField.at("citation"),"unique-label-correction");
    s.check(text(grade(e,p,s.dir/"misnamed",opts).at("gate"),"action")=="accept","exact-witness");
    auto tamper=complete;
    tamper["review"]["resolvedSource"]="request";
    s.rejects([&](){verify_forecast(p,tamper);},"tampered-source");
    tamper=complete;tamper["review"]["citation"]["quote"]="An invented citation.";
    s.rejects([&](){verify_forecast(p,tamper);},"tampered-text");
    auto ambiguous=p;ambiguous.brief.update="Capitalize names.";
    s.rejects([&](){verify_forecast(ambiguous,complete);},"duplicate-origin");
    auto outside=wrongField;
    outside["citation"]["source"]="one.txt";
    auto shortQuote=wrongField;shortQuote["citation"]["quote"]="names.";
    test::Script noGuess({test::plan,solution,challenge,outside,shortQuote,cited});
    auto constrained=play(e,p,s.dir/"no-guess",opts,noGuess.client());
    s.check(num(constrained,"formatErrors")==2&&text(constrained.at("review"),"resolvedSource")=="contract","no-guess-on-short-or-output");
    auto uncertain=Json{{"uncertain","which tree?"}};
    test::Script c({test::plan,solution,uncertain,test::pass,cited});
    auto unsure=play(e,p,s.dir/"uncertain",opts,c.client());
    s.check(num(unsure,"formatErrors")==1&&text(unsure.at("forecast"),"outcome")=="uncertain","requires-grounding");
    auto both=prediction;both["predictions"][0]["value"]="WrongAnswerMarker";
    test::Script d({test::plan,mistake,both,test::pass});
    play(e,p,s.dir/"shared-error",opts,d.client());
    s.check(text(grade(e,p,s.dir/"shared-error",opts).at("gate"),"action")=="reject","fallible-model");
    auto reviewOnly=opts;reviewOnly.forecast=false;
    test::Script f({test::plan,mistake,test::pass});
    auto original=play(e,p,s.dir/"ordinary",reviewOnly,f.client());
    s.check(!has(original,"forecast")&&text(grade(e,p,s.dir/"ordinary",reviewOnly).at("gate"),"action")=="reject","control-review-only");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);shapes(s);
        std::cout<<s.passed<<" prediction assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
