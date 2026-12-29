#include "suite.hpp"
namespace reviews {
namespace {
struct State {
    int latest=0,stamp=0,n=0,size=0;
    bool sent=false,bad=false;
    string visible;
    map<int,string> pieces;
    void reset(int id){
        latest=id;n=0;size=0;bad=false;sent=false;pieces.clear();
    }
    void publish(){
        if(bad||!sent||int(pieces.size())!=n||!n)return;
        string assembled;
        for(auto& [slot,data]:pieces)assembled+=data;
        if(int(assembled.size())!=size){bad=true;return;}
        visible=assembled;stamp=latest;reset(latest);
    }
    string summary()const{
        auto value=stamp?to_string(stamp)+"="+visible:"-";
        string pending=n?(bad?"bad":string(sent?"send":"open")+to_string(pieces.size())+"/"+to_string(n)):"-";
        return to_string(latest)+"|"+value+"|"+pending;
    }
};
Tape decode(const Tape& script){
    Tape answers;map<string,State> ledger;
    for(const auto& line:script){
        std::istringstream input(line);
        string op,key;
        input>>op;
        if(op=="LIST"){
            string all;
            for(auto& [track,value]:ledger)if(value.stamp){
                if(!all.empty())all+=",";
                all+=track+"="+value.visible;
            }
            answers.push_back(all.empty()?"-":all);continue;
        }
        input>>key;
        auto& current=ledger[key];
        if(op=="SHOW"){answers.push_back(current.summary());continue;}
        int version;input>>version;
        if(op=="DROP"){
            if(version>=current.latest)current.reset(version);
            continue;
        }
        if(op=="BEGIN"){
            int count,size;input>>count>>size;
            if(version>current.latest){current.reset(version);current.n=count;current.size=size;}
            else if(version==current.latest&&current.n&&(count!=current.n||size!=current.size))current.bad=true;
            continue;
        }
        if(version!=current.latest||!current.n||current.bad)continue;
        if(op=="SEND")current.sent=true;
        else{
            require(op=="PART","unknown-shuttle-command");
            string value;int slot;
            input>>slot>>value;
            if(slot<0||slot>=current.n)continue;
            auto [it,inserted]=current.pieces.emplace(slot,value);
            if(!inserted&&it->second!=value)current.bad=true;
        }
        current.publish();
    }
    return answers;
}
}
Case shuttle(unsigned seed){
    Case t;t.id="shuttle";t.code=true;t.language="kt";
    t.request="Complete a Kotlin caption assembler. It receives interleaved chunks from a recording session and serves the most recent published captions. Make duplicate deliveries, stale messages, gaps and interrupted revisions deterministic.";
    t.update="SEND may arrive before the first part. Remember it until all parts arrive. A DROP for a version not seen yet also advances the highest version. Never erase already published text when dropping a pending version.";
    t.contract=R"(Implement fun simulate(commands: List<String>): List<String>. Each call starts fresh. No I/O. Commands have one ASCII space between fields. Track keys and fragments are nonempty uppercase ASCII letters and digits. Numeric arguments are decimal integers. Versions are positive. Each track starts with highest version 0, no publication and no pending work.
BEGIN key version count length starts a new pending revision only when version exceeds the track's highest. Replace any previous pending work, update highest and preserve published text. Count is 1 through 8 and length is the expected total character count, 1 through 64. Repeating BEGIN on the same pending version keeps all state if metadata matches, otherwise permanently marks that pending revision bad. Lower versions and closed versions cannot reopen.
DROP key version does nothing below highest. Otherwise set highest to version and remove the pending revision, even if it is bad. PART and SEND act only on a matching pending version that is not bad. Ignore them otherwise, even for higher versions.
PART key version index data uses a zero-based index. Ignore indices outside [0,count). Store fragments in index order. Identical repeats have no effect. Conflicting repeats make the pending revision bad. SEND key version requests publication.
As soon as SEND and every part are present, concatenate fragments in index order. If length differs, mark the pending revision bad. Otherwise atomically publish this version and clear pending work without changing highest.
SHOW key emits highest|published|pending. Published is version=text or - if absent. Pending is - if absent, bad if bad, otherwise openK/N or sendK/N with K the number of distinct stored parts and N the declared count. Use send after SEND.
LIST emits all published pairs key=text sorted by ASCII key, comma-separated, no spaces, or - if none. No other command emits anything.)";
    const string types=R"kt(class Pending(val expected: Int, val parts: Array<String?>) {
    var sending = false
    var broken = false
    fun summary(): String {
        if (broken) return "bad"
        val stage = if (sending) "send" else "open"
        return stage + parts.count { it != null } + "/" + parts.size
    }
}
class Track {
    var high = 0
    var last = 0
    var text = ""
    var job: Pending? = null
    fun report(): String {
        val known = if (last == 0) "-" else last.toString() + "=" + text
        return high.toString() + "|" + known + "|" + (job?.summary() ?: "-")
    }
}
)kt";
    const string actions=R"kt(fun Track.applyMessage(p: List<String>) {
    val v = p[2].toInt()
    if (v < high) return
    when (p[0]) {
        "DROP" -> {
            high = v
            job = null
            return
        }
        "BEGIN" -> {
            val n = p[3].toInt()
            val length = p[4].toInt()
            if (v > high) {
                high = v
                job = Pending(length, arrayOfNulls(n))
            } else {
                val current = job ?: return
                if (current.parts.size != n || current.expected != length) current.broken = true
            }
            return
        }
    }
    if (v != high) return
    val current = job ?: return
    if (current.broken) return
    if (p[0] == "SEND") {
        current.sending = true
    } else {
        val i = p[3].toInt()
        if (i !in current.parts.indices) return
        val old = current.parts[i]
        if (old != null && old != p[4]) {
            current.broken = true
            return
        }
        current.parts[i] = p[4]
    }
    if (current.sending && current.parts.all { it != null }) {
        val proposed = current.parts.filterNotNull().joinToString("")
        if (proposed.length != current.expected) current.broken = true
        else {
            text = proposed
            last = high
            job = null
        }
    }
}
)kt";
    const string entry=R"kt(fun simulate(commands: List<String>): List<String> {
    val tracks = sortedMapOf<String,Track>()
    val answers = mutableListOf<String>()
    for (line in commands) {
        val p = line.split(' ')
        if (p[0] == "LIST") {
            val all = tracks.filterValues { it.last != 0 }
            answers.add(if (all.isEmpty()) "-" else all.entries.joinToString(",") { it.key + "=" + it.value.text })
        } else {
            val channel = tracks.getOrPut(p[1]) { Track() }
            if (p[0] == "SHOW") answers.add(channel.report()) else channel.applyMessage(p)
        }
    }
    return answers
}
)kt";
    t.outputs={{"src/State.kt","source"},{"src/Actions.kt","source"},{"src/Session.kt","source"}};
    t.initial={{"src/State.kt",R"kt(class Track {
    var last = 0
    var text = ""
    fun report() = "0|-|-"
}
)kt"},{"src/Actions.kt",R"kt(fun Track.applyMessage(p: List<String>) {
    if (p[0] == "PART") text += p[4]
    if (p[0] == "SEND") last = p[2].toInt()
}
)kt"},{"src/Session.kt",entry}};
    t.solutions={Json{{"src/State.kt",types},{"src/Actions.kt",actions},{"src/Session.kt",entry}}};
    auto session=[](const Tape& stream){return example(stream,decode(stream));};
    t.open=Json::array({group("basic-assembly",Json::array({
        session({"LIST","SHOW A","BEGIN A 1 2 4","PART A 1 1 CD","PART A 1 0 AB","SHOW A","SEND A 1","SHOW A","LIST"}),
        session({"BEGIN X 5 1 1","BEGIN Y 3 2 4","DROP X 5","SHOW X","PART Y 3 0 Q","SHOW Y","LIST"})}))});
    vector<Tape> scenarios={
        {"BEGIN B 4 2 2","SEND B 4","SHOW B","PART B 4 1 Z","PART B 4 0 A","SHOW B","DROP B 7","BEGIN B 6 1 1","SHOW B","LIST"},
        {"BEGIN C 1 2 3","PART C 1 1 AA","PART C 1 1 AA","BEGIN C 1 2 3","SHOW C","PART C 1 1 BB","SEND C 1","SHOW C","LIST"},
        {"BEGIN M 7 1 4","SEND M 7","PART M 7 0 NO","SHOW M","BEGIN M 8 2 3","BEGIN M 8 2 5","SHOW M"},
        {"BEGIN J 3 2 2","PART J 3 0 R","PART J 4 1 S","SEND J 4","SHOW J","PART J 3 1 T","SEND J 3","SHOW J","DROP J 3","LIST"}
    };
    Draw r(seed^0xbd35186du);
    for(int n=0;n<18;++n){
        Tape script{"LIST"};
        map<string,int> version;
        for(int i=0;i<42;++i){
            string key="K"+to_string(r.below(13));
            int v=version[key]+1+r.below(3);
            int parts=1+r.below(5);version[key]=v;
            auto current=key+" "+to_string(v),next=key+" "+to_string(v+1);
            auto count=to_string(parts);
            auto start="BEGIN "+current+" "+count+" "+to_string(2*parts+(r.below(8)==0));
            script.push_back(start);
            Tape loose={"SEND "+current,"SHOW "+key,"LIST","PART "+current+" "+count+" Z","SEND "+next};
            for(int j=0;j<parts;++j)loose.push_back("PART "+current+" "+to_string(j)+" X"+to_string(r.below(10)));
            loose.push_back(loose.back());
            if(i%4==0)loose.push_back("PART "+current+" 0 Y");
            if(i%5==1)loose.push_back("DROP "+next);
            if(i%6==0)loose.push_back(start);
            if(i%8==0)loose.push_back("BEGIN "+current+" 7 12");
            r.mix(loose);
            script.insert(script.end(),loose.begin(),loose.end());
            script.push_back("SHOW "+key);
        }
        script.push_back("LIST");scenarios.push_back(script);
    }
    Json checks=arr();
    int count=0,snapshots=0;
    for(const auto& test:scenarios){
        auto answers=decode(test);
        checks.push_back(example(test,answers));count+=int(test.size());snapshots+=int(answers.size());
    }
    t.audit=Json::array({group("reassembly",checks)});
    t.mutate("ignore-future-drop","src/Actions.kt","\"DROP\" -> {","\"DROP\" -> {\n            if (v > high) return");
    t.mutate("forget-early-send","src/Actions.kt","current.sending = true","current.sending = current.parts.all { it != null }");
    t.mutate("ignore-conflict","src/Actions.kt","old != null && old != p[4]","false");
    t.mutate("accept-wrong-length","src/Actions.kt","proposed.length != current.expected","false");
    t.mutate("drop-visible-caption","src/Actions.kt","\"DROP\" -> {","\"DROP\" -> {\n            last = 0");
    t.mutate("misroute-newer-parts","src/Actions.kt","if (v != high) return","if (v < high) return");
    t.scale={{"sessions",scenarios.size()},{"commands",count},{"observations",snapshots}};
    return t;
}
} // namespace reviews
