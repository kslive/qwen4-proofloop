#include "report.hpp"
namespace report {
namespace {
string attempts_plate(const Json& rows){
    const int n=int(rows.size()),h=282+126*n;
    Plate p(h,"Recovery diagnostics. Each row begins with a recorded sequence of actions.",ink,paper);
    p.box(0,0,1200,148,paper);
    p.cap(52,47,"06   /   RECOVERY     +     DIAGNOSTIC ONLY",blue);
    p.label(51,109,55,"From a saved state",ink,900);
    p.box(787,0,413,148,blue);
    p.box(1060,0,140,148,"url(#dots)");
    p.label(828,70,43,number(sum(rows,"fresh")),paper,900);
    p.cap(830,109,"NEW QWEN4 CALLS",paper);
    p.chevrons(1089,93,3,red);
    for(auto& [x,value]:vector<std::pair<int,string>>{{52,"REPLAY"},{280,"CALLS"},{494,"OPEN CHECKS"},
            {742,"HIDDEN"},{911,"SENT"},{1030,"RESULT"}})
        p.cap(x,190,value,ice);
    int y=244;
    for(const auto& r:rows){
        p.line(52,y-34,1148,y-34,"#41547a",1);
        p.box(52,y-12,54,30,red);
        p.cap(79,y+10,titlecase(text(r,"label")),ink,"middle",17);
        p.label(120,y+13,27,titlecase(text(r,"task")),paper,800);
        p.cap(52,y+58,titlecase(text(r,"revision"))+"   /   "+(text(r,"mechanism")=="search"?"SEARCH":text(r,"mechanism")=="isolation"?"ISOLATE":"DRAFT"),ice);
        p.label(280,y+11,26,number(num(r,"replayed")),ice);
        p.cap(331,y+11,"REPLAY",ice);
        p.label(280,y+58,26,number(num(r,"fresh")),paper);
        p.cap(331,y+57,"LIVE",paper);
        auto gauge=[&](int top,const string& key,const string& color){
            auto total=num(r,"open"),a=num(r,key);
            for(int i=0;i<total;++i)p.box(494+i*18,top-12,14,18,i<a?color:"#374466");
            p.label(700,top+6,23,ratio(a,total),color,700,"end");
        };
        gauge(y+6,"before",ice);
        gauge(y+52,"after",paper);
        p.label(741,y+24,29,ratio(num(r,"held"),num(r,"total")),paper);
        p.cap(741,y+55,"CASES",ice);
        p.label(910,y+34,25,flag(r,"submitted")?"Yes":"No",paper);
        p.check(1084,y+12,flag(r,"accepted"),blue);
        p.cap(1084,y+58,flag(r,"accepted")?"ACCEPT":flag(r,"submitted")?"REJECT":"STALLED",paper,"middle");
        y+=126;
    }
    p.box(0,h-67,1200,67,blue);
    p.label(52,h-25,23,"The first row of squares shows the starting checks. The second shows the final files.",paper,400);
    return p.finish();
}
void validate_diagnostic(const Json& r){
    const auto id=text(r,"label");
    bool source=id=="d4",branch=id=="d2"||source;
    require(id=="d1"||id=="d2"||id=="d3"||source,"diagnostic-id");
    require(text(r,"revision")==string(source?"c9":branch?"c5":id=="d1"?"c4":"c7")&&text(r,"task")==string(branch?"atlas":"lantern")
        &&text(r,"mechanism")==string(source?"isolation":branch?"search":"draft")&&boolean(r,"uncounted"),"diagnostic-protocol");
    for(auto key:{"replayed","replayTokens","fresh","tokens","invalid","inspections","forecasts","frames","open","before","after",
                  "held","total","lost","coverage","suggestions"})integer(r,key);
    for(auto key:{"submitted","accepted","audit","applied"})boolean(r,key);
    auto n=num(r,"fresh"),total=num(r,"open");
    require(n>0&&num(r,"tokens")>=n&&num(r,"replayed")==i64(source?13:branch?11:4)&&num(r,"replayTokens")>=num(r,"replayed")
        &&num(r,"invalid")<=n&&num(r,"inspections")<=n&&num(r,"forecasts")<=n&&num(r,"frames")<=n&&
        total>0&&total<=8&&num(r,"before")<total&&num(r,"after")<=total&&
        num(r,"total")>0&&num(r,"held")<=num(r,"total"),"diagnostic-counters");
    if(branch){
        require(integer(r,"improved")<=num(r,"suggestions")&&num(r,"suggestions")==i64(source?3:2)&&
                (!flag(r,"applied")||num(r,"improved")>0),"bad-search-count");
        if(source){
            require(integer(r,"planned")>=integer(r,"probes")&&num(r,"probes")>=integer(r,"at")&&
                num(r,"at")>0&&integer(r,"fixed")>0&&num(r,"improved")==1,"wrong-probe-count");
            boolean(r,"whole");
        }
    }else{
        require(num(r,"suggestions")==1&&integer(r,"preview")<=total,"bad-draft-count");
        boolean(r,"sameBytes");
    }
    const auto& stop=text(r,"stop");
    require(stop=="stalled"||stop=="freeze","diagnostic-stop");
    bool accepted=flag(r,"audit")&&flag(r,"submitted")&&stop=="freeze"&&text(r,"review")=="pass"&&
        num(r,"after")==total&&num(r,"coverage")>0;
    require((!flag(r,"audit")||(num(r,"held")==num(r,"total")&&text(r,"witness")=="verified"))&&
        accepted==flag(r,"accepted"),"diagnostic-verdict");
}
}
void Report::continuations(const Json& data){
    require(num(data,"format")==1&&text(data,"model")==name,"diagnostic-version");
    const auto& rows=data.at("rows");
    string log,outcomes,findings;
    require(rows.is_array()&&(rows.size()==3||rows.size()==4),"all-diagnostic-rows-required");
    vector<string> ids={"d1","d2","d3"};
    if(rows.size()==4)ids.push_back("d4");
    for(const auto& id:ids){
        auto& row=one(rows,"label",id);validate_diagnostic(row);
        bool branches=id=="d2"||id=="d4";
        const map<string,string> diagnoses={{"incorrect-expectation","Expected output disagreed with the reference"},
            {"verified","Valid regression"},{"candidate-does-not-fix-case","The edited program still failed the authored check"}};
        require(diagnoses.contains(text(row,"witness")),"missing-diagnostic-cause");
        findings+=table({titlecase(id),titlecase(text(row,"stop")),number(num(row,"coverage")),
            text(row,"forecast").empty()?"—":text(row,"forecast"),diagnoses.at(text(row,"witness"))});
        log+=table({titlecase(id),titlecase(text(row,"task")),titlecase(text(row,"revision")),number(num(row,"replayed")),
            number(num(row,"replayTokens")),number(num(row,"fresh")),number(num(row,"tokens")),number(num(row,"lost")),
            number(num(row,"invalid")),number(num(row,"frames"))});
        auto progress=ratio(num(row,"before"),num(row,"open"))+" → "+ratio(num(row,"after"),num(row,"open"));
        auto preview=branches?ratio(num(row,"improved"),num(row,"suggestions"))+" eligible":ratio(num(row,"preview"),num(row,"open"))+" open";
        outcomes+=table({titlecase(id),progress,preview,number(num(row,"inspections")),flag(row,"applied")?"Yes":"No",
            branches?"—":flag(row,"sameBytes")?"Yes":"No",ratio(num(row,"held"),num(row,"total")),
            flag(row,"submitted")?"Yes":"No",verdict(flag(row,"accepted"))});
    }
    const auto& a=one(rows,"label","d1");const auto& b=one(rows,"label","d3");
    require(num(a,"replayTokens")==num(b,"replayTokens")&&num(a,"before")==num(b,"before")&&num(a,"open")==num(b,"open")
        &&num(a,"preview")==num(b,"preview"),"different-draft-boundary");
    const auto title="Recovery from a recorded failure";
    auto diagram=attempts_plate(rows);
    save("art/continuations.svg",diagram);
    auto doc=string("# ")+title+"\n\n[Home](../README.md) · [Native runs](NATIVE.md) · [Raw counters](continuations.json)\n\n"
        "**Diagnostic only.** Each run starts with recorded actions from a known failure. The harness then calls local Qwen4 for the remaining decisions. "
        "These attempts contribute zero trials to the independent completion rate.\n\n"
        "![Recorded continuations with open and hidden checks, submission and acceptance](../art/continuations.svg)\n\n"
        "## Outcomes\n\n"
        "| Run | Open checks | Scratch result | Inspections | Applied | Same bytes | Hidden | Sent | Accepted |\n"
        "|---|---|---|---:|---|---|---:|---|---|\n"+outcomes+
        "\n**Applied** requires an explicit model action. **Same bytes** compares the complete final files with the initial scratch proposal. "
        "A model can independently write similar code. Inspections count successful reads of a proposed edit. "
        "Sent means the author claimed completion. An audit can reject a submission even if every hidden behavior passed.\n\n"
        "## Was the final proposal valid?\n\n"
        "| Run | Stop | Requirements cited | Prediction | Authored test on independent audit |\n"
        "|---|---|---:|---|---|\n"+findings+
        "\nA frozen submission can still fail the independent audit. A stalled run has no accepted delivery even if its files already behave correctly. The prediction is a second opinion from the same model. It has no access to the reference.\n\n"
        "## Call accounting\n\n"
        "| Run | Task | Build | Replay calls | Replay tokens | Live calls | Live tokens | Lost requests | Invalid live actions | Parsed frames |\n"
        "|---|---|---|---:|---:|---:|---:|---:|---:|---:|\n"+log+
        "\nReplay tokens count previously recorded outputs. They are separate from newly generated tokens. Lost requests have no durable output. "
        "Parsed frames count read-only replies with redundant closing delimiters that passed schema validation.\n\n";
    doc+=R"md(## How the runs differ

* **D1 and D3** replay four saved actions, including a malformed edit. A unique delimiter repair can be tested on a copy. The files are unchanged at the start of live inference. D3 retains the proposal and last inspected page across compaction. It also uses a translated brief and an updated read-only parser. This comparison cannot isolate the effect of any single change.
* **D2** replays eight saved actions and repeats the last failed action three more times to trigger recovery. Two contexts try a narrow patch and a reconstruction separately. The selector can apply a proposal only if it improves a named check without losing an earlier pass.

)md";
    if(rows.size()==4){
        const auto& d=one(rows,"label","d4");const auto& past=one(rows,"label","d2");
        require(num(d,"replayed")==num(past,"replayed")+num(past,"fresh")&&
            num(d,"replayTokens")==num(past,"replayTokens")+num(past,"tokens")&&
            num(d,"before")==num(past,"after")&&num(d,"open")==num(past,"open"),"different-search-prefix");
        doc+="* **D4** starts with all "+number(num(d,"replayed"))+" actions from D2, including both proposed rewrites. "
            "The host tested "+number(num(d,"probes"))+" of "+number(num(d,"planned"))+" possible restorations on isolated copies. "
            "Candidate "+number(num(d,"at"))+" restored "+string(flag(d,"whole")?"one original file":"a source fragment")+
            " and improved "+number(num(d,"fixed"))+" named outcomes, with no lost passes. "
            "The counter includes individual observations inside a test group. "
            "The model "+string(flag(d,"applied")?"chose":"declined")+" this third proposal. "
            "The [isolation controls](../tests/native/isolation.cpp) test this selection path. "
            "Replaying a known failure does not measure independent success on new tasks.\n\n";
    }
    doc+=R"md(The replay inputs are held separately from the benchmark. The raw counters permit checking the chart and totals. They do not reconstruct the model transcripts. The linked controls exercise the mechanisms with synthetic replies.

[Scratch edit](../tests/native/drafts.cpp) · [Page recovery](../tests/native/inspection.cpp) · [Branch selection](../tests/native/alternatives.cpp) · [Read-only framing](../tests/native/framing.cpp)
)md";
    doc+=traces(read_json("bench/traces.json"));
    save("bench/CONTINUATIONS.md",doc);
    front+="### Recovery diagnostics\n\n[Recovery diagram and attempt log](bench/CONTINUATIONS.md) · "
        "[Trace of four failures](bench/CONTINUATIONS.md#the-cost-of-stopping-early) · [Counters](bench/continuations.json)\n\nQwen4 made **"+number(sum(rows,"fresh"))+
        " fresh calls** after the saved actions. **"+fraction(sum(rows,"accepted"),rows.size())+
        "** continuations passed the full audit. These diagnostics are excluded from the autonomous results.\n\n";
}
} // namespace report
