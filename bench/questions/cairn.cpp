#include "tasks.hpp"
namespace questions {
namespace {
// Oracle for the corpus. Store the complete active timeline and a movable head.
Tape timeline(const Tape& commands){
    using State=std::pair<string,int>;
    vector<State> log(1);
    map<string,State> saved;
    size_t index=0;
    Tape result;
    for(auto line:commands){
        std::istringstream input(line);
        string op;input>>op;
        if(op=="undo"){if(index)--index;continue;}
        if(op=="redo"){if(index+1<log.size())++index;continue;}
        if(op=="show"){
            auto& current=log[index];
            result.push_back(current.first+"|"+to_string(current.second)+"|"+to_string(index)+"|"+to_string(log.size()-index-1));
            continue;
        }
        State next=log[index];
        auto& [data,cursor]=next;
        if(op=="mark"||op=="jump"){
            string label;input>>label;
            if(op=="mark"){saved[label]=next;continue;}
            if(saved.contains(label))next=saved.at(label);
        }else if(op=="move"){
            int delta;input>>delta;
            cursor=std::clamp(cursor+delta,0,int(data.size()));
        }else{
            int count=0;
            if(op!="add")input>>count;
            string paste;
            if(op!="del")input>>paste;
            data.replace(cursor,count,paste);
            cursor+=int(paste.size());
        }
        if(next!=log[index]){
            log.resize(++index);
            log.push_back(next);
        }
    }
    return result;
}
const string api=R"src(#pragma once
#include <string>
#include <vector>
#include <map>
struct Sheet {
    std::string text;
    int pos=0;
    bool operator==(const Sheet&) const = default;
};
void change(Sheet&,const std::string&);
std::vector<std::string> simulate(const std::vector<std::string>&);
)src";
const string buffer=R"src(#include "sheet.hpp"
#include <algorithm>
#include <sstream>
using namespace std;
void change(Sheet& s,const string& command){
    istringstream row(command);
    string op;
    row>>op;
    if(op=="move"){
        int d;row>>d;
        s.pos=min(max(0,s.pos+d),int(s.text.size()));return;
    }
    if(op=="del"||op=="swap"){
        int count;row>>count;
        s.text.erase(s.pos,count);
    }
    if(op=="add"||op=="swap"){
        string fragment;row>>fragment;
        s.text.insert(s.pos,fragment);
        s.pos+=int(fragment.size());
    }
}
)src";
// Control implementation. Two stacks, no cursor into a timeline.
const string history=R"src(#include "sheet.hpp"
using namespace std;
vector<string> simulate(const vector<string>& lines){
    vector<string> answers;
    vector<Sheet> before,after;
    map<string,Sheet> saved;
    Sheet cur;
    for(const auto& row:lines){
        if(row=="show"){
            answers.push_back(cur.text+"|"+to_string(cur.pos)+"|"+to_string(before.size())+"|"+to_string(after.size()));
            continue;
        }
        if(row=="undo"||row=="redo"){
            auto& src=row=="undo"?before:after;
            auto& dst=row=="undo"?after:before;
            if(!src.empty()){
                dst.push_back(cur);
                cur=src.back();src.pop_back();
            }
            continue;
        }
        if(row.starts_with("mark ")){
            saved[row.substr(5)]=cur;
            continue;
        }
        Sheet candidate=cur;
        if(row.starts_with("jump ")){
            auto key=row.substr(5);
            if(!saved.count(key))continue;
            candidate=saved.at(key);
        }else change(candidate,row);
        if(candidate==cur)continue;
        before.push_back(cur);
        cur=candidate;
        after.clear();
    }
    return answers;
}
)src";
}
Task cairn(unsigned seed){
    Task t;Draw rng(seed);
    t.id="cairn";t.code=true;
    t.request="Fix the offline text editor library. The prototype loses history during navigation and has incomplete replacement and bookmark behavior. Keep the public functions in sheet.hpp compatible. Return a result for each show command.";
    t.update="A no-op must preserve the redo branch. Bookmarks are named snapshots outside the history. Setting a bookmark again replaces its previous value. Jumping changes the current sheet like a normal edit.";
    t.contract=R"(Implement simulate(lines) for one independent document. Initially text and history are empty and the cursor is 0. A position is the number of characters strictly to the left of the cursor. All text is ASCII. add W inserts letters W at the cursor and moves past them. del K removes up to K characters immediately to the right. swap K W does that deletion and insertion as one edit. move D moves by signed D and clamps to the text bounds. Each of these creates exactly one undo entry and clears redo if and only if either text or cursor changes. undo restores the previous text and cursor, leaving the undone state available to redo. redo does the inverse. Empty undo or redo has no effect. mark NAME stores the current sheet, without changing history. jump NAME restores only the saved text and cursor, ignoring unknown names. Undoing or redoing never affects bookmarks. show emits text|cursor|undo-count|redo-count with decimal integers and no extra spaces. Other commands emit nothing. Arguments are single space separated. All inputs are valid and all lengths fit in an int.)";
    t.outputs={{"src/sheet.hpp","source"},{"src/change.cpp","source"},{"src/history.cpp","source"}};
    const Json valid={{"src/sheet.hpp",api},{"src/change.cpp",buffer},{"src/history.cpp",history}};
    t.solutions={valid};
    t.defect("src/history.cpp",replace_once(history,"if(candidate==cur)continue;",""));
    t.defect("src/history.cpp",replace_once(history,"saved[row.substr(5)]=cur;","saved.emplace(row.substr(5),cur);"));
    t.defect("src/history.cpp",replace_once(history,"candidate=saved.at(key);","candidate.text=saved.at(key).text;candidate.pos=0;"));
    t.defect("src/history.cpp",replace_once(history,"after.clear();",""));
    t.defect("src/change.cpp",replace_once(buffer,"s.text.erase(s.pos,count);","s.text.erase(s.pos,count?count-1:0);"));
    t.defect("src/change.cpp",replace_once(buffer,"s.pos+=int(fragment.size());","if(op==\"add\")s.pos+=int(fragment.size());"));
    t.defect("src/history.cpp",replace_once(history,"if(!saved.count(key))continue;","if(!saved.count(key)){after.clear();continue;}"));
    t.initial=valid;
    t.initial["src/change.cpp"]=text(t.defects[5],"src/change.cpp");
    auto proto=replace_once(history,"if(candidate==cur)continue;","if(candidate.text==cur.text)continue;");
    t.initial["src/history.cpp"]=replace_once(proto,"saved[row.substr(5)]=cur;","saved.emplace(row.substr(5),cur);");

    Json checks=arr(),audit=arr(),examples=arr();size_t size=0,questions=0;
    auto collect=[&](Json& group,const Tape& tape){
        auto expected=timeline(tape);
        require(!expected.empty(),"no-observation");
        group.push_back({{"input",tape},{"expected",expected}});
        size+=tape.size();questions+=expected.size();
    };
    collect(checks,{"show","add book","move -1","show","undo","show","redo","show"});
    collect(checks,{"add road","move -2","del 1","add d","show"});
    for(const Tape& tape:vector<Tape>{
        {"add mint","mark first","add tea","undo","move 10","show","redo","show"},
        {"add sky","move -1","mark point","swap 1 e","undo","jump point","show","redo","show"},
        {"add on","mark p","move -2","add up","mark p","undo","undo","jump p","show","undo","show"}}){
        auto k=examples.size();examples.push_back(tape);
        t.ask({{"from","samples.json"},{"select","/"+to_string(k)}},timeline(tape));
    }
    t.input("samples.json",examples);
    collect(audit,{"add trace","mark a","add abc","undo","del 7","jump a","move 9","redo","show"});
    collect(audit,{"add AB","mark first","move -2","mark first","swap 5 CA","jump first","show","undo","show"});
    collect(audit,{"add abc","move -1","add x","undo","add z","redo","show","jump pending","show"});
    collect(audit,{"add line","add break","undo","jump missing","redo","show"});
    for(int i=0;i<24;i++){
        Tape test;
        for(int j=0;j<110+i*3;j++){
            auto amount=to_string(rng.below(12));
            string word;
            for(int n=1+rng.below(4);n>0;--n)word+=char('a'+rng.below(26));
            auto slot=string(1,char('a'+rng.below(4)));
            auto options=Tape{"undo","redo","add "+word,"mark "+slot,"jump "+slot,"swap "+amount+" "+word,
                "move -"+amount,"move "+amount,"del "+amount,"add "+word,"undo"};
            test.push_back(options[rng.below(int(options.size()))]);
            if(j%4==0)test.push_back("show");
        }
        test.push_back("show");collect(audit,test);
    }
    t.open=Json::array({Json{{"id","basic"},{"cases",checks}}});
    t.audit=Json::array({Json{{"id","editing"},{"cases",audit}}});
    t.scale={{"commands",size},{"observations",questions}};
    return t;
}
} // namespace questions
