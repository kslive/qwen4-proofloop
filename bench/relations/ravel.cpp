#include "cases.hpp"
namespace relationships {
namespace {
// Oracle rebuilds the ordered stream at the time of each question and
// repeatedly extracts a single rider's earliest unpriced transfer group.
struct Ride {int id,person,at,fare;bool active=true;};
Tape trips(const Tape& script){
    std::map<int,Ride> history;
    Tape result;
    for(auto line:script){
        std::istringstream read(line);
        string op;int n;read>>op>>n;
        if(op=="TAP"){
            int p,a,u;read>>p>>a>>u;
            history.try_emplace(n,Ride{n,p,a,u});
        }else if(op=="VOID"){
            if(history.count(n))history[n].active=false;
        }else if(op=="FIX"){
            int a,u;read>>a>>u;
            if(history.count(n)&&history.at(n).active){history[n].at=a;history[n].fare=u;}
        }else{
            int now;read>>now;
            std::map<std::pair<int,int>,Ride> live;
            for(auto& [id,r]:history)if(r.person==n&&r.active&&r.at<=now)live.emplace(std::pair(r.at,id),r);
            std::map<int,int> daily,weekly;
            string output;int total=0;
            while(!live.empty()){
                Ride head=live.begin()->second;
                int day=head.at/1440,week=day/7;
                int charge=std::min({head.fare,500-daily[day],1300-weekly[week]});
                daily[day]+=charge;weekly[week]+=charge;total+=charge;
                while(!live.empty()){
                    Ride current=live.begin()->second;
                    if(current.at/1440!=day||current.at>head.at+45)break;
                    output+=" "+to_string(current.id)+"="+to_string(current.id==head.id?charge:0);
                    live.erase(live.begin());
                }
            }
            result.push_back(to_string(total)+output);
        }
    }
    return result;
}
}
Case ravel(unsigned seed){
    Case t;t.id="ravel";t.code=true;t.language="kt";
    t.request="Complete a deterministic Kotlin fare ledger for offline travel cards. Account for replayed taps, cancellations, corrections, transfer windows and overlapping fare caps. All cards share a single sequence of commands.";
    t.update="The transfer window includes the minute exactly 45 minutes after the first tap of a group. Free transfers never extend that window. A cancelled ID remains used permanently. Every report is a fresh calculation incorporating all corrections received before that report.";
    t.contract=R"(Implement fun simulate(commands: List<String>): List<String>. Start with an empty ledger on every call. No I/O. Every input line has one of the following forms with single ASCII spaces between tokens. All arguments are decimal integers. IDs and rider numbers are positive. Absolute minutes are between 0 and 99999. Each fare is between 1 and 490 units.
TAP id rider minute fare records a tap unless the ID has ever been recorded for any rider. VOID id cancels a currently active tap if present. FIX id minute fare replaces the minute and fare of an active tap in place without changing its ID or rider. FIX and VOID do nothing for missing or cancelled IDs. A command referencing an unknown ID does not reserve it.
SHOW rider cutoff emits one string. Include every currently active tap of this rider at or before cutoff, sorted by minute then increasing numeric ID. Corrections can change this order. A day is the absolute minute divided by 1440, rounded down. Week zero covers days 0 through 6, week one covers days 7 through 13 and so on. The first tap on each day starts a group. A tap within 45 minutes of that group's first tap on the same day costs zero. Otherwise it starts the next group. A group never crosses a day boundary. A group's first tap costs its stated fare limited by both the remaining daily and weekly budgets for that rider, even when the remaining budget is zero. Daily spending cannot exceed 500 and weekly spending cannot exceed 1300. Calculate across all eligible days through the requested cutoff.
Emit the total charged in decimal, then for every included tap append one space and id=charge, including zero charges. No padding or trailing whitespace. An empty result is 0. Only SHOW emits output.)";
    t.inputs={{"format.txt","TAP 9 2 814 200\nSHOW 2 814\nExpected output for SHOW is 200 9=200\n"}};
    t.outputs={{"src/Card.kt","source"},{"src/Pricing.kt","source"},{"src/Session.kt","source"}};
    const string card=R"kt(data class Tap(val id:Int, val owner:Int, var minute:Int, var fare:Int, var valid:Boolean=true)
class Card {
    val items = mutableMapOf<Int,Tap>()
    fun record(f:List<Int>) {
        val key = f[0]
        if (key !in items) items[key] = Tap(key,f[1],f[2],f[3])
    }
    fun cancel(id:Int) {
        items[id]?.valid = false
    }
    fun revise(f:List<Int>) {
        val t = items[f[0]] ?: return
        if (!t.valid) return
        t.minute=f[1]
        t.fare=f[2]
    }
}
)kt";
    const string pricing=R"kt(fun Card.statement(owner:Int, cutoff:Int):String {
    val ordered = items.values.filter { it.valid && it.owner == owner && it.minute <= cutoff }
        .sortedWith(compareBy<Tap> { it.minute }.thenBy { it.id })
    var day = -1
    var week = -1
    var anchor = -100
    var daily = 0
    var weekly = 0
    var total = 0
    val details = StringBuilder()
    for (tap in ordered) {
        val d = tap.minute / 1440
        if (d != day) {
            day=d
            daily=0
            anchor = -100
        }
        if (week != d/7) {
            week=d/7
            weekly=0
        }
        var cost = 0
        if (tap.minute-anchor > 45) {
            anchor=tap.minute
            cost = minOf(tap.fare,500-daily,1300-weekly)
            daily+=cost
            weekly+=cost
            total+=cost
        }
        details.append(" ").append(tap.id).append("=").append(cost)
    }
    return total.toString()+details.toString()
}
)kt";
    const string entry=R"kt(fun simulate(commands: List<String>): List<String> {
    val card = Card()
    val result = mutableListOf<String>()
    for (command in commands) {
        val fields=command.split(" ")
        val f=fields.drop(1).map { it.toInt() }
        when(fields[0]){
            "TAP" -> card.record(f)
            "VOID" -> card.cancel(f[0])
            "FIX" -> card.revise(f)
            "SHOW" -> result.add(card.statement(f[0],f[1]))
        }
    }
    return result
}
)kt";
    t.initial={{"src/Card.kt",R"kt(class Card {
    fun record(f:List<Int>){}
    fun cancel(id:Int){}
    fun revise(f:List<Int>){}
}
)kt"},{"src/Pricing.kt","fun Card.statement(owner:Int,cutoff:Int):String = \"0\"\n"},{"src/Session.kt",entry}};
    t.solutions={Json{{"src/Card.kt",card},{"src/Pricing.kt",pricing},{"src/Session.kt",entry}}};
    auto play=[](const Tape& seq){return example(seq,trips(seq));};
    t.open=Json::array({group("basic-journeys",Json::array({
        play({"SHOW 1 0","TAP 7 1 0 310","TAP 3 1 15 50","SHOW 1 20","TAP 8 1 200 240","SHOW 1 300"}),
        play({"TAP 4 2 10 50","TAP 9 2 130 40","FIX 4 8 100","SHOW 2 170","VOID 4","SHOW 2 800"})
    }))});
    vector<Tape> scripts={
        {"TAP 7 1 1 100","TAP 8 1 46 220","TAP 3 1 52 230","SHOW 1 52","FIX 3 1 220","SHOW 1 60"},
        {"TAP 3 1 1435 200","TAP 4 1 1440 300","SHOW 1 1500","VOID 3","TAP 3 2 1450 40","SHOW 2 2000"},
        {"TAP 2 1 12 490","TAP 3 1 1456 490","TAP 4 1 3000 480","TAP 5 1 10080 360","SHOW 1 11000"},
        {"TAP 1 1 60 40","TAP 1 2 70 200","TAP 3 1 30 180","FIX 3 200 280","SHOW 1 220","SHOW 2 220"}
    };
    Draw r(seed^0x15c10734u);
    for(int k=0;k<19;++k){
        Tape v;
        for(int i=0;i<380;++i){
            auto chance=r.below(20);
            string id=to_string(r.below(137)+1),who=to_string(r.below(4)+1);
            auto minute=r.below(17)*1440+(r.below(3)==0?45*r.below(32):r.below(1440));
            string fare=to_string(minute)+" "+to_string(20+r.below(471));
            if(chance<10)v.push_back("TAP "+id+" "+who+" "+fare);
            else if(chance<12)v.push_back("VOID "+id);
            else if(chance<16)v.push_back("FIX "+id+" "+fare);
            else v.push_back("SHOW "+who+" "+to_string(r.below(27000)));
        }
        for(int c=1;c<=4;++c)v.push_back("SHOW "+to_string(c)+" 99999");
        scripts.push_back(v);
    }
    Json checks=arr();size_t count=0,n=0;
    for(auto& v:scripts){auto answer=trips(v);count+=v.size();n+=answer.size();checks.push_back(example(v,answer));}
    t.audit=Json::array({group("price-history",checks)});
    string p="src/Pricing.kt";
    t.mutate("strict-boundary",p,"anchor > 45","anchor >= 45");
    t.mutate("slide-window",p,"details.append(\" \")","anchor=tap.minute\n        details.append(\" \")");
    t.mutate("cross-midnight",p,"daily=0\n            anchor = -100","daily=0");
    t.mutate("no-week-cap",p,"1300-weekly","999999");
    t.mutate("tie-by-arrival",p,".thenBy { it.id }","");
    t.mutate("cutoff-exclusive",p,"it.minute <= cutoff","it.minute < cutoff");
    t.mutate("recycle-id","src/Card.kt","items[id]?.valid = false","items.remove(id)");
    t.mutate("overwrite-taps","src/Card.kt","if (key !in items) items[key]","items[key]");
    t.scale={{"sessions",scripts.size()},{"commands",count},{"statements",n}};
    return t;
}
}
