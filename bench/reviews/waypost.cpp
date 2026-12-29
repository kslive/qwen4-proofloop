#include "suite.hpp"
namespace reviews {
namespace {
struct Item {
    string group;
    int position=0;
    bool pinned=false;
    bool operator==(const Item&)const=default;
};
using Board=map<string,Item>;
// The reference uses an append-only line of versions plus a cursor.
// The independently compiled client uses two stacks and the current snapshot.
Tape show(const Tape& script){
    vector<Board> versions(1);
    size_t cursor=0;
    string filter="*",focus="-";
    Tape output;
    for(const auto& step:script){
        std::istringstream input(step);
        string op,id,section;int rank;
        input>>op>>id;
        auto& current=versions[cursor];
        if(op=="UNDO"){if(cursor)--cursor;continue;}
        if(op=="REDO"){if(cursor+1<versions.size())++cursor;continue;}
        if(op=="FILTER"){filter=id;continue;}
        if(op=="SET"||op=="PIN"||op=="DROP"){
            auto next=current;
            if(op=="SET"){
                input>>section>>rank;
                next[id].group=section;next[id].position=rank;
            }else if(op=="DROP")next.erase(id);
            else if(next.contains(id))next[id].pinned=!next[id].pinned;
            if(next!=current){versions.resize(++cursor);versions.push_back(std::move(next));}
            continue;
        }
        Tape visible;
        for(auto& [key,v]:current)if(filter=="*"||v.group==filter)visible.push_back(key);
        auto key=[&](const string& code){
            auto& row=current.at(code);
            return std::tuple(!row.pinned,row.position,code);
        };
        std::sort(visible.begin(),visible.end(),[&](auto& a,auto& b){return key(a)<key(b);});
        auto where=std::find(visible.begin(),visible.end(),focus);
        if(op=="PICK"){
            if(std::find(visible.begin(),visible.end(),id)!=visible.end())focus=id;
        }else if(op=="NEXT"||op=="PREV"){
            if(visible.empty())continue;
            int n=int(visible.size()),offset=op=="NEXT"?1:-1;
            if(where==visible.end())focus=op=="NEXT"?visible.front():visible.back();
            else focus=visible[(int(where-visible.begin())+offset+n)%n];
        }else{
            require(op=="VIEW","bad-waypost-step");
            string listing;
            for(auto& code:visible){if(!listing.empty())listing+=",";listing+=code;}
            output.push_back(filter+"|"+focus+"|"+(where==visible.end()?"-":focus)+"|"+
                (cursor?"1":"0")+(cursor+1<versions.size()?"1":"0")+"|"+(listing.empty()?"-":listing));
        }
    }
    return output;
}
}
Case waypost(unsigned seed){
    Case t;t.id="waypost";t.code=true;t.language="swift";
    t.request="Finish the interaction model for a Swift reading board. Make the visible rows, selection, keyboard movement, edits and undo history agree across filter changes. Keep the simulate entry point usable by an existing frontend.";
    t.update="A focus is an identity, not a row number. Remember it even if a filter or removal hides it. Undo and redo only affect the collection. A no-op edit must also preserve the redo branch.";
    t.contract=R"(Implement func simulate(_ commands: [String]) -> [String] in Swift 6. Start fresh for each call. There is no I/O. Commands use single spaces. Keys are uppercase ASCII letters and digits. Sections are A, B and C. Initially the collection is empty, the filter is *, there is no focus and both history stacks are empty.
SET key section rank inserts an unpinned item or changes an existing item's section and numeric rank, preserving its pin. Ranks are integers from 0 to 99. PIN key toggles its pin. DROP key deletes it. A missing key makes PIN and DROP no-ops. Only a change to the collection records one undo step and discards all redo steps. UNDO and REDO move one step if possible.
FILTER section or FILTER * changes visibility only. Sort visible keys by pinned first, numeric rank ascending, then key ascending. PICK key focuses it only if visible. NEXT or PREV moves by one in this order with wrapping. With no visible focus NEXT picks the first, PREV the last. With no visible rows neither changes the remembered focus.
VIEW alone emits one string filter|remembered|highlighted|flags|rows. Use - for absent focus or no highlighted key. Highlight the remembered key if visible. The two flag characters are 1 for available or 0 for unavailable, first undo then redo. Rows are comma-separated visible keys or - if empty. No other command emits anything.)";
    const string state=R"swift(struct Entry: Equatable {
    var section: String
    var rank: Int
    var pinned: Bool
}
typealias Rows = [String: Entry]
struct Board {
    var rows: Rows = [:]
    var back: [Rows] = []
    var future: [Rows] = []
    var scope = "*"
    var focused = "-"
    var visible: [String] {
        let keys = rows.keys.filter { scope == "*" || rows[$0]!.section == scope }
        return keys.sorted { a,b in
            let x = rows[a]!, y = rows[b]!
            if x.pinned != y.pinned { return x.pinned }
            if x.rank != y.rank { return x.rank < y.rank }
            return a < b
        }
    }
}
)swift";
    const string commands=R"swift(extension Board {
    mutating func process(_ args: [String]) -> String? {
        let action = args[0]
        switch action {
        case "UNDO":
            if let value = back.popLast() { future.append(rows); rows = value }
        case "REDO":
            if let value = future.popLast() { back.append(rows); rows = value }
        case "FILTER":
            scope = args[1]
        case "PICK":
            if visible.contains(args[1]) { focused = args[1] }
        case "NEXT", "PREV":
            let list = visible
            if list.isEmpty { return nil }
            let forward = action == "NEXT"
            if let i = list.firstIndex(of: focused) {
                let j = forward ? i + 1 : i + list.count - 1
                focused = list[j % list.count]
            } else { focused = forward ? list.first! : list.last! }
        case "VIEW":
            let list = visible
            let selected = list.contains(focused) ? focused : "-"
            let flags = (back.isEmpty ? "0" : "1") + (future.isEmpty ? "0" : "1")
            let items = list.isEmpty ? "-" : list.joined(separator: ",")
            return [scope, focused, selected, flags, items].joined(separator: "|")
        default:
            let old = rows
            let key = args[1]
            if action == "SET" {
                rows[key] = Entry(section: args[2],rank: Int(args[3])!,pinned: rows[key]?.pinned ?? false)
            } else if action == "PIN" {
                rows[key]?.pinned.toggle()
            } else {
                rows.removeValue(forKey: key)
            }
            if rows != old { back.append(old); future.removeAll() }
        }
        return nil
    }
}
)swift";
    const string entry=R"swift(func simulate(_ commands: [String]) -> [String] {
    var board = Board()
    var result: [String] = []
    for line in commands {
        let parts = line.split(separator: " ").map(String.init)
        if let text = board.process(parts) { result.append(text) }
    }
    return result
}
)swift";
    t.outputs={{"src/Board.swift","source"},{"src/Actions.swift","source"},{"src/Interface.swift","source"}};
    t.initial={{"src/Board.swift",R"swift(struct Board {
    var keys: [String] = []
    var focused = "-"
}
)swift"},{"src/Actions.swift",R"swift(extension Board {
    mutating func process(_ args: [String]) -> String? {
        if args[0] == "SET" && !keys.contains(args[1]) { keys.append(args[1]) }
        if args[0] == "PICK" { focused = args[1] }
        if args[0] == "VIEW" {
            return "*|" + focused + "|" + focused + "|00|" + (keys.isEmpty ? "-" : keys.joined(separator: ","))
        }
        return nil
    }
}
)swift"},{"src/Interface.swift",entry}};
    t.solutions={Json{{"src/Board.swift",state},{"src/Actions.swift",commands},{"src/Interface.swift",entry}}};
    auto session=[](const Tape& stream){return example(stream,show(stream));};
    t.open=Json::array({group("basic-views",Json::array({
        session({"VIEW","SET K A 4","VIEW","PICK K","VIEW","PIN K","VIEW"}),
        session({"SET A A 8","SET B B 1","NEXT","VIEW","NEXT","VIEW","DROP A","VIEW","UNDO","VIEW"})}))});
    vector<Tape> scenarios={
        {"SET W A 2","SET R B 2","VIEW","PICK R","FILTER A","VIEW","PICK R","VIEW","FILTER *","VIEW"},
        {"SET K A 1","PIN K","SET Z A 0","SET K A 9","VIEW","DROP K","UNDO","VIEW","DROP G","VIEW","REDO","VIEW"},
        {"SET K A 5","SET T A 9","PREV","VIEW","PICK U","VIEW","DROP T","VIEW","FILTER B","NEXT","VIEW","UNDO","VIEW"},
        {"SET J C 4","SET A B 3","UNDO","SET J C 4","REDO","VIEW","UNDO","DROP J","REDO","VIEW"}
    };
    Draw r(seed^0x12f9aac3u);
    for(int n=0;n<21;++n){
        Tape sample{"VIEW"};
        for(int i=0;i<255;++i){
            auto key="R"+to_string(1+r.below(25));
            auto section=string(1,char('A'+r.below(3)));
            int op=r.below(14);
            if(op<4)sample.push_back("SET "+key+" "+section+" "+to_string(r.below(19)));
            else if(op==4)sample.push_back("PIN "+key);
            else if(op==5)sample.push_back("PICK "+key);
            else if(op==6)sample.push_back("DROP "+key);
            else if(op==7)sample.push_back("FILTER "+(r.below(3)?section:"*"));
            else sample.push_back(Tape{"UNDO","REDO","PREV","NEXT","UNDO","VIEW"}[size_t(op-8)]);
            if(i%5==1)sample.push_back("VIEW");
        }
        sample.push_back("VIEW");scenarios.push_back(sample);
    }
    Json checks=arr();
    int count=0,snapshots=0;
    for(const auto& test:scenarios){
        auto answers=show(test);
        checks.push_back(example(test,answers));count+=int(test.size());snapshots+=int(answers.size());
    }
    t.audit=Json::array({group("navigation-history",checks)});
    t.mutate("ignore-stable-order","src/Board.swift","return a < b","return a > b");
    t.mutate("drop-hidden-focus","src/Actions.swift","scope = args[1]","scope = args[1]; focused = \"-\"");
    t.mutate("expire-redo","src/Actions.swift","if rows != old { back.append(old); future.removeAll() }","if rows != old { back.append(old) }; future.removeAll()");
    t.mutate("reset-pin","src/Actions.swift","pinned: rows[key]?.pinned ?? false","pinned: false");
    t.mutate("wrong-backward-edge","src/Actions.swift","forward ? list.first! : list.last!","list.first!");
    t.mutate("allow-hidden-pick","src/Actions.swift","if visible.contains(args[1])","if rows[args[1]] != nil");
    t.scale={{"sessions",scenarios.size()},{"commands",count},{"views",snapshots}};
    return t;
}
} // namespace reviews
