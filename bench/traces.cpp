#include "report.hpp"
namespace report {
// The independent reference was available only in the offline replay.
// Each row has a single continuous changed span and a continuous error
// suffix. Do not silently extend that assumption to another dataset.
string Report::traces(const Json& data){
    require(text(data,"protocol")=="prefix-inspection-v1"&&boolean(data,"diagnostic"),"unknown-trace-series");
    const auto& rows=data.at("rows");
    require(rows.is_array()&&rows.size()==4,"incomplete-traces");
    const vector<string> names={"lantern","lantern","harbor","atlas"};
    const vector<string> samples={"d3","main-02","main-03","main-01"};
    const vector<string> arms={"replay","full","full","control"};
    i64 total=0,matches=0,errors=0;
    for(size_t i=0;i<rows.size();++i){
        const auto& r=rows[i];
        auto steps=integer(r,"steps"),change=integer(r,"firstChange"),error=integer(r,"firstError");
        require(text(r,"task")==names[i]&&text(r,"sample")==samples[i]&&text(r,"arm")==arms[i]&&
            boolean(r,"repeated")&&boolean(r,"unchanged")&&boolean(r,"submittedMatchesEdit"),"unverified-trace");
        require(change>=1&&error>change&&steps>=error&&steps<=33&&
            integer(r,"matchingChanges")==error-change&&integer(r,"wrongChanges")==steps-error+1,"trace-counts");
        total+=steps;
        matches+=error-change;
        errors+=steps-error+1;
    }
    Plate p(630,"On four selected regression cases, the first visible change came before the first error.",paper,blue);
    p.box(0,0,1200,154,ink);
    p.cap(52,48,"07   /   INSIDE A FAILURE     +     OFFLINE REPLAY",ice);
    p.label(51,112,54,"The first change can be right",paper,900);
    p.box(977,0,223,154,red);
    p.label(1088,82,57,number(total),ink,900,"middle");
    p.cap(1088,119,"PREFIXES",ink,"middle");
    const string quiet="#d3c8b7";
    p.cap(52,207,"SAVED CASE",ink);
    for(auto& [x,c,label]:vector<std::tuple<int,string,string>>{
        {313,quiet,"SAME OUTPUT"},{490,blue,"CHANGED, CORRECT"},{741,red,"WRONG"}}){
        p.box(x,191,16,16,c);
        p.cap(x+26,206,label,ink);
    }
    p.cap(1148,207,"FIRST ERROR",ink,"end");
    int y=262;
    string tableText="| Saved example | Steps | First change | First error | Correct changes | Wrong changes |\n"
        "|:--|--:|--:|--:|--:|--:|\n";
    for(auto& r:rows){
        auto steps=num(r,"steps"),change=num(r,"firstChange"),error=num(r,"firstError");
        p.line(52,y-32,1148,y-32,quiet,1);
        p.label(52,y+4,26,titlecase(text(r,"task")),ink,800);
        p.cap(52,y+29,titlecase(text(r,"sample"))+"   /   "+titlecase(text(r,"arm")),blue,"start",15);
        for(int i=1;i<=steps;++i){
            auto x=313+(i-1)*21;
            p.box(x,y-10,17,29,i<change?quiet:i<error?blue:red);
            if(i==error)p.box(x,y-20,17,5,ink);
            if(i%5==0)p.line(x+8,y+24,x+8,y+29,ink,2);
        }
        p.label(1148,y+15,29,ratio(error,steps),ink,900,"end");
        tableText+=table({titlecase(text(r,"task"))+" · "+text(r,"sample")+" · "+text(r,"arm"),
            number(steps),number(change),number(error),number(error-change),number(steps-error+1)});
        y+=77;
    }
    p.box(0,549,1200,81,blue);
    p.label(52,600,26,"All four final answers were wrong. Each square adds one operation to the input.",paper,700);
    save("art/traces.svg",p.finish());
    return "\n## The cost of stopping early\n\n"
        "The model wrote a regression test that agreed with its own program on four selected failures. "
        "In each case an early prefix would have shown a genuine improvement while hiding a later error. "
        "The [review tool](../src/native/trace.cpp) always retains the entire input.\n\n"
        "![Where each sequence started failing against an independent reference](../art/traces.svg)\n\n"+
        tableText+"\nAcross **"+number(total)+"** prefixes, **"+number(matches)+
        "** changed the original output and agreed with the reference, **"+number(errors)+
        "** changed the output and disagreed, and **"+number(total-errors-matches)+
        "** left the original output unchanged. A change means any difference in the observed result. "
        "The first error is the first prefix where the edited program disagreed with the reference. "
        "None of these four cases had a later return to agreement.\n\n"
        "The live tool compares the starting and edited programs in both execution orders. "
        "Only this offline audit adds reference outputs. The examples were selected after failure and include one continuation. "
        "They provide no estimate of how often the tool helps on new tasks.\n\n"
        "[Trace counters](traces.json) · [Reviewer protocol](../docs/design.md#tracing-a-stateful-example) · [Controls](../tests/native/trace.cpp)\n";
}
} // namespace report
