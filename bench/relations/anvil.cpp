#include "cases.hpp"
namespace relationships {
namespace {
// Oracle retains raw bytes and scans escape runs backwards at each delimiter.
// The target solution instead decodes forward with a pending escape bit.
string visible(string raw){
    vector<string> messages;
    auto escaped=[&](size_t end){
        size_t used=0;
        while(end&&raw[--end]=='~')++used;
        return used%2==1;
    };
    auto segment=[&](size_t first,size_t stop){
        string out;
        for(auto i=first;i<stop;++i)if(raw[i]!='~'||escaped(i))out+=raw[i];
        return to_string(out.size())+":"+out;
    };
    size_t start=0;
    for(size_t i=0;i<raw.size();++i)if(raw[i]=='|'&&!escaped(i)){
        messages.push_back(segment(start,i));start=i+1;
    }
    string out=to_string(messages.size());
    for(const auto& message:messages)out+="/"+message;
    return out+"+"+segment(start,raw.size())+(escaped(raw.size())?"?":".");
}
Tape expected(const Tape& commands){
    string input;map<string,string> saves;Tape result;
    for(const auto& line:commands){
        auto op=line.substr(0,line.find(' '));
        auto arg=line.size()>op.size()?line.substr(op.size()+1):"";
        if(op=="MORE")input+=arg;
        if(op=="UNDO"){
            auto n=size_t(std::stoi(arg));if(n<=input.size())input.erase(input.size()-n);
        }
        if(op=="RESET")input.clear();
        if(op=="SAVE")saves[arg]=input;
        if(op=="LOAD"&&saves.contains(arg))input=saves.at(arg);
        if(op=="DROP")saves.erase(arg);
        if(op=="FLUSH"){
            int count=0;
            for(auto i=input.rbegin();i!=input.rend()&&*i=='~';++i)++count;
            if(count%2)input+='~';
            input+='|';
        }
        if(op=="SHOW")result.push_back(visible(input));
    }
    return result;
}
}
Case anvil(unsigned seed){
    Case t;t.id="anvil";t.code=true;t.language="cpp";
    t.request="Finish the replay engine for a chunked telemetry viewer in C++20. It must survive edits across chunk boundaries, checkpoints and incomplete escape sequences. Make it possible to review the current decoder state at any time.";
    t.update="UNDO counts raw input bytes. Undoing too much does nothing. FLUSH turns an unpaired final escape marker into a literal tilde before closing the current record. The raw bytes added by FLUSH participate in UNDO just like received bytes.";
    t.contract=R"(Implement std::vector<std::string> simulate(const std::vector<std::string>& commands). Each invocation starts with an empty raw stream and empty named checkpoints. Process commands in order. Only SHOW emits one output string. Commands are ASCII with a single space before the argument, if any.
MORE s appends a nonempty chunk of letters, digits, | and ~ to the raw stream. Each unescaped | closes a record, including an empty one. A ~ escapes exactly the following byte, making even | or ~ literal. A trailing unmatched ~ remains pending across chunks and does not count toward the current decoded length. Concatenating chunks must behave like receiving one chunk.
UNDO n removes exactly n raw bytes from the end, for n a nonnegative decimal integer, or leaves the stream unchanged if n exceeds its length. RESET clears the current stream only. SAVE k stores an independent copy of the raw stream under name k, replacing any previous value. LOAD k replaces the stream with a copy of that saved value. DROP k deletes the saved value. An unknown name has no effect on LOAD or DROP. Names are uppercase letters and digits.
FLUSH appends a ~ only if an escape is pending, then always appends |. It can close an empty record. SHOW returns the number of complete records in decimal, then for each completed record append /length:text. Finally append +length:text for the unfinished record and one suffix, ? if an escape is pending or . otherwise. Length counts decoded bytes. Include literal record text verbatim, no padding, spaces or newline. SHOW does not change the stream.)";
    t.inputs={{"wire.txt","The empty stream shows 0+0:.\nAfter MORE abc|d it shows 1/3:abc+1:d.\n"}};
    t.outputs={{"src/Frame.hpp","source"},{"src/Frame.cpp","source"},{"src/Session.cpp","source"}};
    string header=R"src(#pragma once
#include <string>
std::string display(const std::string& raw);
bool pending(const std::string& raw);
)src";
    string codec=R"src(#include "Frame.hpp"
#include <vector>
bool pending(const std::string& s){
    bool bit=false;
    for(char c:s)bit=(!bit&&c=='~');
    return bit;
}
std::string display(const std::string& raw){
    std::string tail;
    std::vector<std::string> complete;
    bool quote=false;
    for(char c:raw){
        if(quote){tail+=c;quote=false;}
        else if(c=='~')quote=true;
        else if(c=='|'){complete.push_back(tail);tail.clear();}
        else tail+=c;
    }
    auto part=[](const auto& s){return std::to_string(s.size())+":"+s;};
    std::string out=std::to_string(complete.size());
    for(auto& text:complete)out+="/"+part(text);
    return out+"+"+part(tail)+(quote?"?":".");
}
)src";
    string session=R"src(#include "Frame.hpp"
#include <map>
#include <vector>
std::vector<std::string> simulate(const std::vector<std::string>& commands){
    std::string raw;
    std::map<std::string,std::string> saved;
    std::vector<std::string> answer;
    for(auto& line:commands){
        auto space=line.find(' ');
        auto op=line.substr(0,space);
        auto arg=space==std::string::npos?"":line.substr(space+1);
        if(op=="MORE")raw+=arg;
        else if(op=="RESET")raw.clear();
        else if(op=="LOAD"&&saved.count(arg))raw=saved.at(arg);
        else if(op=="DROP")saved.erase(arg);
        else if(op=="SAVE")saved[arg]=raw;
        else if(op=="UNDO"){
            auto n=std::stoul(arg);
            if(n<=raw.size())raw.resize(raw.size()-n);
        }else if(op=="FLUSH"){
            if(pending(raw))raw+='~';
            raw+='|';
        }else if(op=="SHOW")answer.push_back(display(raw));
    }
    return answer;
}
)src";
    t.initial={{"src/Frame.hpp",header},{"src/Frame.cpp",R"src(#include "Frame.hpp"
bool pending(const std::string&){return false;}
std::string display(const std::string&){return "0+0:.";}
)src"},{"src/Session.cpp",R"src(#include "Frame.hpp"
#include <vector>
std::vector<std::string> simulate(const std::vector<std::string>& commands){
    std::vector<std::string> result;
    for(auto& op:commands)if(op=="SHOW")result.push_back(display(""));
    return result;
}
)src"}};
    t.solutions={Json{{"src/Frame.hpp",header},{"src/Frame.cpp",codec},{"src/Session.cpp",session}}};
    auto play=[](const Tape& seq){return example(seq,expected(seq));};
    t.open=Json::array({group("sample",Json::array({
        play({"SHOW","MORE abc|d","SHOW","MORE ef","SHOW","FLUSH","SHOW"}),
        play({"MORE A~|Z","SHOW","SAVE A","MORE g","SHOW","LOAD A","SHOW","UNDO 1","SHOW"})
    }))});
    vector<Tape> scripts={
        {"MORE Hi~","SHOW","MORE |A||","SHOW","MORE ~~|~","SHOW","FLUSH","SHOW","UNDO 2","SHOW"},
        {"MORE A","SAVE X","MORE B","SAVE X","RESET","LOAD X","SHOW","UNDO 3","SHOW","UNDO 2","SHOW"},
        {"MORE A","SAVE A","DROP A","MORE B","LOAD A","SHOW","FLUSH","FLUSH","SHOW"},
        {"MORE ~~~","FLUSH","SHOW","UNDO 1","SHOW","UNDO 1","MORE |","SHOW"}
    };
    Draw r(seed^0x9a92881cu);
    for(int k=0;k<23;++k){
        Tape v;
        for(int i=0;i<308;++i){
            auto op=r.below(18);
            string key="X"+to_string(r.below(8));
            if(op<6){
                string block;
                int count=1+r.below(10);
                for(int j=0;j<count;++j)block+="abc7|~|~"[r.below(8)];
                v.push_back("MORE "+block);
            }else if(op<8)v.push_back("UNDO "+to_string(r.below(18)));
            else if(op==8)v.push_back("RESET");
            else if(op==9)v.push_back("SAVE "+key);
            else if(op==10)v.push_back("LOAD "+key);
            else if(op==11)v.push_back("DROP "+key);
            else if(op<14)v.push_back("FLUSH");
            else v.push_back("SHOW");
        }
        v.push_back("SHOW");scripts.push_back(v);
    }
    Json checks=arr();size_t count=0,n=0;
    for(auto& v:scripts){auto answer=expected(v);count+=v.size();n+=answer.size();checks.push_back(example(v,answer));}
    t.audit=Json::array({group("wire-history",checks)});
    t.mutate("escape-at-end","src/Frame.cpp",R"((quote?"?":"."))",R"((quote?".":"."))");
    t.mutate("suppress-empty","src/Frame.cpp","complete.push_back(tail);","if(!tail.empty())complete.push_back(tail);");
    string path="src/Session.cpp";
    t.mutate("lose-flush-escape",path,"if(pending(raw))raw+='~';","if(false)raw+='~';");
    t.mutate("forget-on-reset",path,"if(op==\"RESET\")raw.clear();","if(op==\"RESET\"){raw.clear();saved.clear();}");
    t.mutate("first-save-only",path,"saved[arg]=raw;","saved.emplace(arg,raw);");
    t.mutate("clamp-overflow",path,"if(n<=raw.size())raw.resize(raw.size()-n);","if(n<=raw.size())raw.resize(raw.size()-n);else raw.clear();");
    t.mutate("no-drop",path,"saved.erase(arg);","(void)arg;");
    t.scale={{"sessions",scripts.size()},{"commands",count},{"observations",n}};
    return t;
}
}
