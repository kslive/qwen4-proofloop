#include "set.hpp"
namespace transfer {
namespace {
struct Formula {
    string symbol;
    vector<Formula> args;
    string show()const{
        auto value=symbol;
        if(!args.empty()){
            value+='(';
            for(size_t i=0;i<args.size();++i)value+=(i?",":"")+args[i].show();
            value+=')';
        }
        return value;
    }
};
using Sheet=map<string,Formula>;
string value(const Formula& e,const Sheet& cells,set<string> visiting){
    if(e.args.empty()){
        if(e.symbol.starts_with("C")){
            if(!visiting.insert(e.symbol).second)return "#cycle";
            auto i=cells.find(e.symbol);
            return i==cells.end()?"#missing":value(i->second,cells,std::move(visiting));
        }
        return e.symbol;
    }
    auto left=value(e.args[0],cells,visiting);
    if(left.starts_with("#"))return left;
    if(e.symbol=="pick")return value(e.args[left=="0"?1:2],cells,visiting);
    auto right=value(e.args[1],cells,visiting);
    if(right.starts_with("#"))return right;
    auto a=std::stoll(left),b=std::stoll(right);
    if(e.symbol=="add")return to_string(a+b);
    if(e.symbol=="sub")return to_string(a-b);
    require(e.symbol=="div","unexpected-formula");
    return b==0?"#zero":to_string(a/b);
}
Formula build(Draw& rng,int depth){
    if(depth==0||rng.below(5)==0){
        if(rng.below(3)==0)return {"C"+to_string(rng.below(13)),{}};
        return {to_string(rng.below(39)-19),{}};
    }
    auto name=std::array<string,4>{"add","sub","div","pick"}[rng.below(4)];
    auto l=build(rng,depth-1),r=build(rng,depth-1);
    if(name=="pick")return {name,{l,r,build(rng,depth-1)}};
    return {name,{l,r}};
}
const string api=R"src(#pragma once
#include <map>
#include <string>
#include <vector>
using Sheet=std::map<std::string,std::string>;
using Lines=std::vector<std::string>;
std::string evaluate(const Sheet&, const std::string&);
Lines simulate(const Lines&);
)src";
const string events=R"src(#include "sheet.hpp"
using namespace std;
Lines simulate(const Lines& input){
    Sheet cells;
    Lines out;
    for(const auto& cmd:input){
        size_t split=cmd.find(' ');
        string op=cmd.substr(0,split),arg=cmd.substr(split+1);
        if(op=="SET"){
            size_t sep=arg.find(' ');
            cells[arg.substr(0,sep)]=arg.substr(sep+1);
        }else if(op=="CLEAR")cells.erase(arg);
        else out.push_back(evaluate(cells,arg));
    }
    return out;
}
)src";
// The positive control works on serialized input and discovers boundaries
// directly. It shares no parser with the generator's tree representation.
const string calc=R"src(#include "sheet.hpp"
#include <set>
using namespace std;
namespace {
string calc(const Sheet& s,string e,set<string>& active){
    if(e[0]=='C'){
        if(!s.count(e))return "#missing";
        if(active.count(e))return "#cycle";
        active.insert(e);
        string answer=calc(s,s.at(e),active);
        active.erase(e);
        return answer;
    }
    auto split=e.find('(');
    if(split==string::npos)return e;
    string op=e.substr(0,split);
    vector<string> args;
    int depth=0;
    size_t start=split+1;
    for(size_t i=start;i<e.size();i++){
        if((e[i]==','||e[i]==')')&&depth==0){
            args.push_back(e.substr(start,i-start));
            start=i+1;
        }
        if(e[i]=='(')++depth;
        if(e[i]==')')--depth;
    }
    string x=calc(s,args.at(0),active);
    if(x[0]=='#')return x;
    if(op=="pick")return calc(s,args.at(x=="0"?1:2),active);
    string y=calc(s,args.at(1),active);
    if(y[0]=='#')return y;
    auto a=stoll(x),b=stoll(y);
    if(op=="add")return to_string(a+b);
    if(op=="sub")return to_string(a-b);
    if(b==0)return "#zero";
    return to_string(a/b);
}
}
string evaluate(const Sheet& s,const string& e){
    set<string> active;
    return calc(s,e,active);
}
)src";
}
Exercise orrery(unsigned seed){
    Draw rng(seed);Exercise x;
    x.code=true;x.id="orrery";
    x.request="An exhibit uses a small spreadsheet for its counters. Replace a lookup-only prototype with a reliable C++20 interpreter for the formula language. Fix the update logic as needed. Keep both signatures in sheet.hpp. The operator needs exact results even after a cell is edited.";
    x.update="Reference cycles only matter along the currently evaluated path. The pick operator must never evaluate its unchosen branch. Missing cells and division by zero are recoverable per query. When more than one problem is possible the first error encountered wins.";
    x.contract=R"(Implement simulate and evaluate in the supplied files. Use ordinary C++20 without a program entry point, I/O or persistent state. Commands are ASCII with single-space separators. Input is well formed. Each simulation starts with an empty sheet.
SET cell expr stores a formula string, replacing the previous one. CLEAR cell removes it if present. ASK expr appends the exact result of evaluate(sheet,expr) to the answer list. SET and CLEAR produce no answer. Resolve references at query time so edits affect dependents.
An expression is a signed decimal integer in canonical notation, a cell name (C followed by digits), add(x,y), sub(x,y), div(x,y) or pick(c,x,y). No embedded spaces. Arguments are recursively expressions. Numbers and intermediate values fit signed 64-bit. Return canonical decimal strings. Division truncates toward zero.
For add, sub and div evaluate left then right, stop on the first error, then compute x+y, x-y or x/y. For pick evaluate c then only x if c is zero or only y otherwise. Propagate errors without converting to numbers. Use exactly #missing for an absent cell, #cycle for revisiting an active cell and #zero for division by zero. A completed evaluation may be repeated later within the same expression.)";
    x.outputs={{"src/sheet.hpp","source"},{"src/table.cpp","source"},{"src/formula.cpp","source"}};
    x.initial={{"src/sheet.hpp",api},{"src/table.cpp",replace_once(events,"cells.erase(arg)","cells[arg]=\"0\"")},
        {"src/formula.cpp","#include \"sheet.hpp\"\nstd::string evaluate(const Sheet& s,const std::string& e){return s.count(e)?s.at(e):e;}\n"}};
    x.solutions={Json{{"src/sheet.hpp",api},{"src/table.cpp",events},{"src/formula.cpp",calc}}};
    x.defect("src/table.cpp",text(x.initial,"src/table.cpp"));
    x.defect("src/formula.cpp",replace_once(calc,"active.erase(e);",""));
    x.defect("src/formula.cpp",replace_once(calc,"x==\"0\"?1:2","x==\"0\"?2:1"));
    x.defect("src/formula.cpp",replace_once(calc,"return \"#cycle\"","return \"#missing\""));
    x.defect("src/formula.cpp",replace_once(calc,"to_string(a/b)","to_string(a/b-((a<0)!=(b<0)&&a%b!=0))"));
    x.defect("src/formula.cpp",replace_once(calc,"if(x[0]=='#')return x;","if(x[0]=='#')return \"#missing\";"));
    Json visible=arr(),audit=arr();int commands=0,questions=0;
    for(int round=0;round<27;++round){
        Tape seq,answers;Sheet sheet;
        auto put=[&](string name,Formula f){seq.push_back("SET "+name+" "+f.show());sheet[name]=std::move(f);};
        auto clear=[&](string name){seq.push_back("CLEAR "+name);sheet.erase(name);};
        auto ask=[&](Formula f){seq.push_back("ASK "+f.show());answers.push_back(value(f,sheet,{}));};
        const Formula one{"1",{}},zero{"0",{}},seven{"7",{}},a{"C1",{}},b{"C2",{}},c{"C3",{}};
        if(round==0){put("C1",seven);put("C2",{"add",{a,one}});ask(b);put("C1",zero);ask(b);}
        else if(round==1){ask({"sub",{a,b}});put("C1",{"div",{one,zero}});ask(a);clear("C1");ask(a);}
        else if(round==2){ask({"pick",{one,c,seven}});ask({"div",{{"-9",{}},{"3",{}}}});}
        else{
            put("C1",b);put("C2",a);ask(a);ask({"sub",{b,c}});ask({"pick",{zero,seven,a}});
            put("C2",seven);ask({"add",{a,a}});clear("C1");ask(a);
            ask({"div",{{"-13",{}},{"4",{}}}});ask({"sub",{{"div",{one,zero}},c}});
            int rounds=round==26?1400:188+rng.below(91);
            for(int j=0;j<rounds;++j){
                int kind=rng.below(10);
                auto name="C"+to_string(rng.below(12));
                if(kind<4)put(name,build(rng,2));
                else if(kind==4)clear(name);
                else if(kind<8)ask({name,{}});
                else ask(build(rng,3));
            }
        }
        (round<3?visible:audit).push_back({{"input",seq},{"expected",answers}});
        if(round>=3){commands+=int(seq.size());questions+=int(answers.size());}
    }
    x.input("samples.json",visible);
    x.open=Json::array({Json{{"id","operator-examples"},{"cases",visible}}});
    x.audit=Json::array({Json{{"id","generated-sheets"},{"cases",audit}}});
    x.scale={{"commands",commands},{"queries",questions},{"sequences",audit.size()}};
    return x;
}
} // namespace transfer
