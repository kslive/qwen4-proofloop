#include "report.hpp"
namespace report {
namespace {
string forecast_step(const Json& r){
    if(text(r,"arm")=="review")return "Off";
    if(!num(r,"forecastCalls"))return "No call";
    if(text(r,"outcome").empty())return num(r,"forecastInvalid")==num(r,"forecastCalls")?"Invalid":"Revised";
    return titlecase(text(r,"outcome"));
}
string review_step(const Json& r){
    if(!num(r,"reviewCalls"))return "No call";
    if(text(r,"review").empty())return "No verdict";
    return titlecase(text(r,"review"));
}
string graph(const Json& pairs){
    int h=294+int(pairs.size())*148;
    Plate p(h,"Open cases, forecast, review, withheld behavior and delivery for each paired attempt",paper,ink);
    p.box(0,0,1200,152,ink);
    p.box(730,0,470,152,"url(#dots)");
    p.cap(49,47,"04   /   INDEPENDENT PREDICTION",ice);
    p.label(47,113,57,"Where work stopped",paper,900);
    // Two offset optical paths meet at the same inspection point.
    for(int y:{53,99}){
        p.line(836,y,936,y,ice,5);
        p.line(936,y,980,76,ice,5);
    }
    p.line(980,76,1124,76,paper,5);
    for(int x:{839,882}){
        p.circle(x,53,10,ice);p.circle(x,99,10,ice);
    }
    p.circle(984,76,33,red);p.circle(984,76,17,paper);p.circle(984,76,7,ink);
    p.circle(1124,76,15,paper);
    p.cap(50,193,"TASK",ink);
    p.cap(270,193,"MODE",ink);
    for(auto [x,txt]:vector<std::pair<int,string>>{{493,"OPEN"},{649,"PREDICTION"},{807,"REVIEW"},{964,"HIDDEN"},{1103,"DELIVERED"}})p.cap(x,193,txt,ink,"middle",16);
    int top=210;
    for(const auto& row:pairs){
        p.line(45,top,1155,top,ink);
        p.label(50,top+67,31,titlecase(text(row,"task")),ink,900);
        p.cap(51,top+99,titlecase(text(row,"revision"))+"  /  "+(flag(row,"sameFiles")?"SAME FILES":"FILES DIFFER"),blue,"start",14);
        p.line(247,top+74,1153,top+74,"#bdc1c6",1);
        for(int i:{0,1}){
            const auto& r=one(row.at("attempts"),"arm",i?"forecast":"review");
            const int y=top+46+74*i;
            p.label(269,y,24,i?"Predict":"Review",i?blue:ink,800);
            p.label(493,y,25,ratio(num(r,"open"),num(r,"openTotal")),ink,800,"middle");
            const auto forecast=forecast_step(r);
            if(forecast=="Invalid")p.box(598,y-25,102,34,red);
            p.label(649,y,22,forecast,forecast=="Invalid"?ink:forecast=="Off"||forecast=="No call"?"#606173":blue,700,"middle");
            auto review=review_step(r);
            p.label(807,y,22,review,review=="No call"?"#606173":ink,700,"middle");
            p.label(964,y,25,ratio(num(r,"held"),num(r,"total")),ink,800,"middle");
            p.check(1103,y-9,flag(r,"accepted"));
        }
        top+=148;
    }
    p.line(45,top,1155,top,ink);
    p.label(50,top+47,21,"Hidden counts behavior only. Delivery also requires a submission and the full independent audit.",ink,600);
    return p.finish();
}
}
void Report::prediction(const Json& doc){
    require(num(doc,"format")==1&&text(doc,"model")==name&&text(doc,"effort")=="high","invalid-profile-study");
    const auto& pairs=doc.at("pairs");
    require(pairs.is_array()&&(pairs.size()==2||pairs.size()==4),"incomplete-profile-cohort");
    set<string> names;
    string page="# Predict before review\n\n[Home](../README.md) · [Data](prediction.json) · [External probes](../docs/projects.md#predict-an-answer-before-reading-the-work) · [Source](../src/native/forecast.cpp)\n\n"
        "The **review** arm checks the work directly. The **predict** arm first asks a new context of the same model for an expected result. The second context sees the instructions, the immutable files and a stimulus. The host withholds the author's work. A separate review handles disagreements.\n\n"
        "![Every task and arm, including unreached stages and unaccepted work](../art/prediction.svg)\n\n";
    string summaries,details;
    for(const string cohort:{"c2","c6"}){
        auto rows=select_rows(pairs,"revision",cohort);
        if(rows.empty())continue;
        require(rows.size()==2&&select_rows(rows,"first","review").size()==1&&select_rows(rows,"first","forecast").size()==1,"incorrect-pair-order");
        i64 accepted[2]{},passed[2]{},n[2]{},ran=0;
        for(const auto& row:rows){
            const auto& id=text(row,"task");
            require(word(id)&&names.insert(id).second&&row.at("attempts").size()==2,"duplicate-profile");
            auto task=titlecase(id);
            if(cohort=="c2")require(id=="atlas"||id=="lantern","incorrect-diagnostic");
            else require(id=="marquee"||id=="cairn","incorrect-external-case");
            for(int i:{0,1}){
                const auto& r=one(row.at("attempts"),"arm",i?"forecast":"review");
                for(auto key:{"open","openTotal","held","total","forecastCalls","forecastInvalid","reviewCalls","calls","tokens","invalid","framed","lost"})
                    integer(r,key);
                for(auto key:{"local","audit","submitted","accepted"})boolean(r,key);
                i64 calls=num(r,"calls"),fc=num(r,"forecastCalls"),inv=num(r,"forecastInvalid"),rc=num(r,"reviewCalls");
                auto outcome=text(r,"outcome"),review=text(r,"review"),stop=text(r,"stop");
                require(calls>0&&num(r,"tokens")>0&&num(r,"open")<=num(r,"openTotal")&&num(r,"held")<=num(r,"total")&&
                    num(r,"openTotal")&&num(r,"total")&&num(r,"invalid")<=calls&&num(r,"framed")<=calls&&
                    fc+rc<=calls&&inv<=fc&&inv<=num(r,"invalid")&&(stop=="stalled"||stop=="freeze")&&
                    (i||(!fc&&outcome.empty()))&&(outcome.empty()||(fc>inv&&(outcome=="agree"||outcome=="dispute"||outcome=="uncertain")))&&
                    (review.empty()||(rc&&(review=="pass"||review=="issue")))&&(!flag(r,"audit")||num(r,"held")==num(r,"total"))&&
                    (!flag(r,"local")||num(r,"open")==num(r,"openTotal")),"bad-profile-receipt");
                const bool pass=stop=="freeze"&&flag(r,"submitted")&&flag(r,"local")&&flag(r,"audit")&&review=="pass"&&(!i||!outcome.empty());
                require(pass==flag(r,"accepted"),"incorrect-profile-decision");
                accepted[i]+=pass;passed[i]+=num(r,"held");n[i]+=num(r,"total");ran+=fc>inv;
                details+=table({titlecase(cohort),task,i?"Predict":"Review",text(row,"first")==text(r,"arm")?"1":"2",
                    verdict(pass),ratio(num(r,"open"),num(r,"openTotal")),forecast_step(r),review_step(r),ratio(num(r,"held"),num(r,"total")),
                    verdict(flag(r,"audit")),flag(r,"submitted")?"Yes":"No",number(calls),number(num(r,"tokens")),number(num(r,"invalid")),number(num(r,"lost"))});
            }
            boolean(row,"sameFiles");
        }
        summaries+=table({cohort=="c2"?"C2 · Prior failures":"C6 · New projects",ratio(accepted[0],rows.size()),ratio(accepted[1],rows.size()),
            ratio(ran,rows.size()),ratio(passed[0],n[0]),ratio(passed[1],n[1])});
    }
    require(names.size()==pairs.size(),"unlisted-pair");
    page+="| Cohort | Review accepted | Predict accepted | Usable predictions | Review hidden | Predict hidden |\n"
        "|---|---:|---:|---:|---:|---:|\n"+summaries+
        "\nA usable prediction means the host parsed at least one valid reply to the forecast request. A revision can still change after that reply. The hidden column counts functional examples. An authored regression test or another independent check may also fail. The same files label means all final outputs matched byte for byte.\n\n"
        "## Attempt log\n\n| Build | Project | Mode | Order | Task | Open | Prediction | Review | Hidden | Audit | Submitted | Calls | Tokens | Invalid | Lost |\n"
        "|---|---|---|---:|---|---:|---|---|---:|---|---|---:|---:|---:|---:|\n"+details+
        "\nInvalid counts refused actions. Lost counts requests abandoned before a durable reply. The token total covers recorded responses. One endpoint served each attempt at high effort.\n\n";
    const auto& atlas=one(pairs,"task","atlas");
    const auto& lantern=one(pairs,"task","lantern");
    require(!flag(atlas,"sameFiles")&&flag(lantern,"sameFiles")&&
        sum(atlas.at("attempts"),"forecastCalls")==0&&sum(lantern.at("attempts"),"forecastInvalid")==3&&
        sum(lantern.at("attempts"),"reviewCalls")==1,"historical-profile-drift");
    page+=R"md(## Why the first two pairs matter

* **Atlas** stopped on visible integration and regression failures before either arm reached review. The hidden functional examples all passed. A comparison of the two review methods is impossible on this task.
* **Lantern** ended with identical files in both arms. Normal review accepted them. In the other arm all three prediction replies had an extra closing bracket and brace. That version of the parser rejected them. The work never reached review or submission.

A later [data parser](../src/native/framing.cpp) isolated exactly one complete prediction in each of the three Lantern replies. When replayed offline, one agreed with the proposed expectation and two disputed it. That is a diagnostic on existing data. The original failed attempt stays failed. Neither the agreement nor a majority of predictions can prove the answer correct.

## Repeat a comparison

Build with the [quickstart](../docs/quickstart.md). These development runs used earlier builds and the original task language. The public fixtures now use English. The commands exercise the current loop.

```sh
build/bin/proofloop profile lantern second-look forecast 8080 "$PIN"
build/bin/proofloop profile lantern second-look review 8080 "$PIN"
build/bin/proofloop compare lantern second-look
```

For new files, use [public inputs](../docs/projects.md#predict-an-answer-before-reading-the-work) and the `profile-work` and `compare-work` commands. The [calibration generator](questions/main.cpp) is compiled separately from the controller.
)md";
    if(pairs.size()==4){
        auto audit=read_json("bench/probe-audit.json");
        require(integer(audit,"format")==1&&text(audit,"cohort")=="c6"&&audit.at("cases").size()==2,"expected-blind-block");
        const auto& samples=audit.at("cases");
        const auto& editor=one(samples,"task","cairn");
        const auto& schedule=one(samples,"task","marquee");
        string report="## What the public questions caught\n\n"
            "The two new projects were generated before any agent saw them. Both attempts on both projects were frozen before scoring. "
            "One project reached the prediction stage. The other stopped earlier.\n\n"
            "| Project | Hidden cases | Faulty controls | Passed open checks | Different probe answers | Correct forecasts |\n"
            "|:--|--:|--:|--:|--:|--:|\n";
        for(const auto& item:samples){
            const auto& application=one(pairs,"task",text(item,"task"));
            const auto& attempt=one(application.at("attempts"),"arm","forecast");
            bool available=boolean(item,"available");
            require(text(attempt,"outcome")==text(item,"decision")&&integer(item,"valid")==1&&
                integer(item,"hidden")==integer(attempt,"total")&&integer(item,"prompts")>0&&
                integer(item,"defects")>=integer(item,"passedOpen")&&integer(item,"passedOpen")>=integer(item,"distinguished")&&
                available==(text(attempt,"outcome")=="agree"||text(attempt,"outcome")=="dispute"),"invalid-forecast-calibration");
            if(available)require(integer(item,"predictionCorrect")<=integer(item,"prompts")&&
                integer(item,"implementationCorrect")+integer(item,"missed")+integer(item,"caught")==integer(item,"prompts")&&
                integer(item,"falseAlarms")<=integer(item,"implementationCorrect"),"invalid-probe-count");
            report+=table({titlecase(text(item,"task")),number(num(item,"hidden")),number(num(item,"defects")),
                number(num(item,"passedOpen")),number(num(item,"distinguished")),
                available?ratio(num(item,"predictionCorrect"),num(item,"prompts")):"Not reached"});
        }
        require(!boolean(schedule,"available")&&num(editor,"predictionCorrect")==num(editor,"prompts")&&
            text(editor,"decision")=="agree"&&num(editor,"falseAlarms")==0&&num(editor,"implementationCorrect")==num(editor,"prompts")&&
            sum(one(pairs,"task","cairn").at("attempts"),"accepted")==2&&
            !sum(one(pairs,"task","marquee").at("attempts"),"accepted"),"unexpected-outcome");
        report+="\n**Cairn.** Both arms solved the editor task. The independent context predicted all "+
            number(num(editor,"prompts"))+" outputs correctly after a cycle and a malformed reply. The oracle agreed with the predictions and the edited program. "
            "The editor had "+number(num(editor.at("scale"),"commands"))+" operations in the separate audit.\n\n"
            "**Marquee.** Neither arm applied the schedule to the working files. Repeated scratch versions passed the visible checks. "
            "No forecast was made and both attempts failed. The workload contained "+number(num(schedule.at("scale"),"shows"))+
            " shows and "+number(num(schedule.at("scale"),"edits"))+" amendments.\n\n"
            "In calibration, public probes separated **"+fraction(sum(samples,"distinguished"),sum(samples,"passedOpen"))+
            "** of the faulty controls that passed open checks from the reference. These counts measure the sensitivity of the chosen inputs. The model forecasts are evaluated separately. "
            "There was no gain in tasks delivered in this block. [Audit counters](probe-audit.json)\n\n"
            "To regenerate the calibration with the optional toolchains, use `build/questions --write new-cases "+
            std::to_string(integer(audit,"seed"))+" --programs`. The command regenerates the tasks. Model replies can vary.\n\n";
        page.insert(page.find("## Repeat a comparison"),report);
    }
    save("bench/PREDICTION.md",page);
    save("art/prediction.svg",graph(pairs));
    front+="### Independent prediction\n\n[Stage diagram and attempt log](bench/PREDICTION.md) · [Raw counters](bench/prediction.json)\n\n"
        "| Cohort | Review accepted | Predict accepted | Usable predictions | Review hidden | Predict hidden |\n"
        "|---|---:|---:|---:|---:|---:|\n"+summaries+
        "\nThe predict arm derives an answer in a fresh context before review. Cases that never reached that stage remain in the denominator.\n\n";
}
} // namespace report
