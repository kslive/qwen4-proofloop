// An explicit tool exercise. No pagination rules live in the agent.
#include "project.hpp"
#include <random>
#include <sstream>
#include <sys/stat.h>
namespace {
using namespace proof;
constexpr int capacity=88;
struct Token {
    int width,fee;
    bool allowed;
};
using Page=vector<Token>;
struct Answer {
    i64 cost=INT64_MAX;
    vector<int> ends;
    bool operator==(const Answer&)const=default;
    bool better(const Answer& other)const{
        return cost<other.cost||(cost==other.cost&&ends>other.ends);
    }
    string lines()const{
        string s;
        for(auto n:ends)s+=std::to_string(n)+"\n";
        return s;
    }
};
// Fill from the right. Ties are settled by the first distinct endpoint.
Answer suffix(const Page& words){
    int n=int(words.size());
    vector<i64> best(n+1,INT64_MAX);
    vector<int> next(n+1,-1);
    best[n]=0;
    for(int i=n-1;i>=0;--i){
        int space=capacity;
        for(int j=i;j<n;++j){
            space-=words[j].width+(j!=i);
            if(space<0)break;
            if(!words[j].allowed||best[j+1]==INT64_MAX)continue;
            i64 price=(j+1==n?0:space*space+words[j].fee)+best[j+1];
            if(price<=best[i]){best[i]=price;next[i]=j+1;}
        }
    }
    Answer a{best[0],{}};
    for(int i=0;i<n;i=next[i]){
        require(next[i]>i,"unreachable");
        a.ends.push_back(next[i]);
    }
    return a;
}
// Independent prefix enumeration keeps the actual sequence on ties.
Answer prefix(const Page& words){
    vector<Answer> paths(words.size()+1);
    vector<int> total={0};
    paths[0].cost=0;
    for(int end=1;end<=int(words.size());++end){
        const auto& token=words[end-1];
        total.push_back(total.back()+token.width+1);
        if(!token.allowed)continue;
        for(int start=end-1;start>=0;--start){
            int used=total[end]-total[start]-1;
            if(used>capacity)break;
            if(paths[start].cost==INT64_MAX)continue;
            auto next=paths[start];
            next.ends.push_back(end);
            if(size_t(end)<words.size())next.cost+=(capacity-used)*(capacity-used)+token.fee;
            if(next.better(paths[end]))paths[end]=std::move(next);
        }
    }
    return paths.back();
}
Answer brute(const Page& p){
    Answer best;
    require(!p.empty()&&p.size()<=16,"short-check-only");
    for(unsigned mask=0;mask<(1u<<(p.size()-1));++mask){
        Answer a{0,{}};
        int width=0;
        for(size_t i=0;i<p.size();i++){
            width+=p[i].width+(width>0);
            if(width>capacity)break;
            if(i+1==p.size()){
                a.ends.push_back(int(i+1));
                if(a.better(best))best=std::move(a);
            }else if(mask&(1u<<i)){
                if(!p[i].allowed)break;
                a.cost+=p[i].fee+(capacity-width)*(capacity-width);
                a.ends.push_back(int(i+1));
                width=0;
            }
        }
    }
    return best;
}
Page generate(unsigned seed,size_t size){
    std::mt19937 g(seed);
    Page p;
    for(size_t i=0;i<size;i++){
        int width=2+int(g()%21),fee=int(g()%1901);
        bool allowed=i%3!=1||i+1==size||g()%3!=0;
        p.push_back({width,fee,allowed});
    }
    return p;
}
void exercise(const Environment& env,const fs::path& out){
    constexpr unsigned seed=491582;
    for(unsigned i=1;i<=128;i++){
        auto p=generate(seed+i,i%13+1);
        auto answer=brute(p);
        require(answer==prefix(p)&&answer==suffix(p),"exhaustive-control");
    }
    // Both first breaks cost 625. The longer first line wins.
    const Page tie={{63,0,true},{24,625,true},{12,0,true}};
    auto t=brute(tie);
    require(t.cost==625&&t.ends==vector<int>{2,3}&&prefix(tie)==t&&suffix(tie)==t,"tie-control");
    auto words=generate(seed,6144);
    auto a=suffix(words);
    require(prefix(words)==a,"oracle-disagreement");
    std::ostringstream data;
    for(auto w:words)data<<w.width<<' '<<w.fee<<' '<<w.allowed<<'\n';
    Json d={{"format","proofloop/1"},{"synthetic",true},{"id","pagination"},
        {"request","Prepare the line ends and minimum cost for the typesetter. Use the isolated C++ compute tool on the original input. Inspect its proposed files, then adopt them if correct."},
        {"contract","tokens.txt contains one space-separated triple per token in input order, no header. The three decimal integers are width, end fee, and allowed (0 or 1). Each nonempty line contains consecutive whole tokens, separated by one unit of space, with no leading or trailing space. The width limit is 88. A line may end only after a token with allowed=1. Use every token exactly once in order. Charge each line the square of its unused width plus the fee on its last token. Find the globally lowest total cost. Write cost.json as a JSON integer. Write ends.txt as the one-based inclusive last index of each line in decimal, one index per line, including the final token. Use LF after every number, including the last. No other bytes."},
        {"update","The last line is free, including its end fee. It still obeys the width and break rules. For tied total costs prefer the lexicographically greatest sequence of integer endpoints."},
        {"inputs",Json::array({"tokens.txt"})},{"outputs",{{"cost.json","json"},{"ends.txt","text"}}},
        {"checks",parse(R"([{"id":"cost","sql":"SELECT json_type(content)='integer' AND CAST(content AS INTEGER)>=0 FROM files WHERE path='cost.json'"},{"id":"last-break","sql":"SELECT substr(content,-5)='6144'||char(10) AND instr(content,char(13))=0 FROM files WHERE path='ends.txt'"}])")},
        {"audit",Json::array({Json{{"id","optimal-cost"},{"path","cost.json"},{"equals",a.cost}},
                              Json{{"id","exact-breaks"},{"path","ends.txt"},{"equals",a.lines()}}})}};
    require(!present(out),"choose-unused-destination");
    private_dir(out);
    write_json(out/"proofloop.json",d);
    durable(out/"tokens.txt",data.str());
    auto p=load_project(env,out);
    auto valid=Json{{"cost.json",std::to_string(a.cost)},{"ends.txt",a.lines()}};
    require(flag(p.evaluate(env,valid),"pass")&&flag(p.evaluate(env,valid,true),"pass"),"valid-rejected");
    i64 faults=0;
    for(const auto& [path,bad]:vector<std::pair<string,string>>{
        {"cost.json",std::to_string(a.cost+1)},{"ends.txt","6144\n"},{"ends.txt","1\n"+a.lines()},
        {"ends.txt",a.lines().substr(a.lines().find('\n')+1)}}){
        auto v=valid;v[path]=bad;
        require(flag(p.evaluate(env,v),"pass")&&!flag(p.evaluate(env,v,true),"pass"),"mutant-control");
        ++faults;
    }
    emit({{"tokens",words.size()},{"shortControls",129},{"faults",faults},{"revision",p.spec}});
}
}
int main(int argc,char** argv){
    using namespace proof;
    umask(0077);
    bool scratch=argc==2&&string_view(argv[1])=="--check";
    auto tmp=fs::temp_directory_path()/("pagination-"+random_id());
    try{
        require(scratch||(argc==3&&string_view(argv[1])=="--write"),"expected-check-or-write-destination");
        auto env=Environment::locate(".",fs::canonical(argv[0]).parent_path()/"bin");
        exercise(env,scratch?tmp:fs::path(argv[2]));
        if(scratch)fs::remove_all(tmp);
    }catch(const std::exception& e){if(scratch){std::error_code ec;fs::remove_all(tmp,ec);}std::cerr<<clean_message(e.what())<<'\n';return 1;}
}
