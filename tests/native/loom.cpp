// An independent submitted program. Exercise the same compiler, program
// interface and sealed checker path that will be used to grade a candidate.
#include "script.hpp"
using namespace proof;
namespace {
const string reference=R"cpp(#include "loom.hpp"
#include <algorithm>
#include <map>
#include <sstream>
#include <tuple>
using namespace std;
struct Order { int rev=-1,start{},end{},units{},bid{}; string zone; };
struct Book {
    map<string,Order> orders;
    map<pair<string,int>,int> ceiling;
    string show(string z,int when)const{
        vector<pair<string,Order>> preferences;
        for(auto& row:orders)if(row.second.zone==z)preferences.push_back(row);
        stable_sort(preferences.begin(),preferences.end(),[](auto& x,auto& y){
            return make_pair(-x.second.bid,x.second.end)<make_pair(-y.second.bid,y.second.end);
        });
        int slots[100];
        for(int i=0;i<100;i++){
            auto it=ceiling.find({z,i});
            slots[i]=it==ceiling.end()?2:it->second;
        }
        map<string,bool> reports;
        for(auto& [key,v]:preferences){
            bool match=*min_element(slots+v.start,slots+v.end)>=v.units;
            if(match)for(int i=v.start;i<v.end;i++)slots[i]-=v.units;
            if(v.start<=when&&when<v.end)reports[key]=match;
        }
        string out;
        for(bool wanted:{true,false}){
            string names;
            for(auto& [name,ok]:reports)if(wanted==ok)names+=(names.empty()?"":",")+name;
            out+=(names.empty()?"-":names)+"/";
        }
        return out+to_string(slots[when]);
    }
};
Tape simulate(const Tape& lines){
    Tape answers;
    vector<Book> states(1);
    for(const auto& line:lines){
        istringstream words(line);
        string op,id,z;
        int a,b,c;
        words>>op;
        if(op=="BEGIN"){states.push_back(states.back());continue;}
        if(op=="KEEP"||op=="UNDO"){
            if(states.size()>1){
                if(op=="KEEP")states[states.size()-2]=states.back();
                states.pop_back();
            }
            continue;
        }
        auto& current=states.back();
        if(op=="CAP"){
            words>>z>>a>>b>>c;
            for(int i=a;i<b;i++)current.ceiling[{z,i}]=c;
        }else if(op=="ASK"){
            words>>z>>a;answers.push_back(current.show(z,a));
        }else{
            Order order;
            words>>id>>order.rev;
            if(op=="PUT")words>>order.zone>>order.start>>order.end>>order.units>>order.bid;
            if(current.orders[id].rev<=order.rev)current.orders[id]=order;
        }
    }
    return answers;
}
)cpp";
}
int main(int argc,char** argv){
    try{
        test::Suite s(argv[0]);
        auto target=s.dir/"case";
        auto generator=fs::canonical(argv[0]).parent_path()/"loom";
        auto seed=argc==2?argv[1]:"36868231";
        auto run=execute(generator,{target.string(),seed},"",30000);
        require(run.ok(),clean_message(run.err));
        auto plan=parse(run.out);
        auto p=load_project(s.env,target);
        auto b=load_project(s.env,target,true);
        s.check(p.brief.identity()==b.brief.identity()&&num(plan,"faults")==20&&num(plan,"held")==32,"equivalent-task");
        s.check(num(plan,"commands")>13000&&num(plan,"answers")>2100,"scale");
#ifdef __APPLE__
        auto broken=p.evaluate(s.env,p.brief.files);
        s.check(!flag(broken,"pass"),"initial-must-fail");
        auto files=p.brief.files;
        files["src/main.cpp"]=reference;
        auto good=p.evaluate(s.env,files);
        if(!flag(good,"pass"))std::cerr<<text(good,"note")<<"\n";
        s.check(flag(good,"pass")&&num(good,"passed")==4,"open-success");
        auto held=p.evaluate(s.env,files,true);
        s.check(flag(held,"pass")&&num(held,"passed")==32,"held-success");
        auto bad=reference;
        bad.replace(bad.find("rev<=order.rev"),14,"rev<order.rev");
        files["src/main.cpp"]=bad;
        auto miss=p.evaluate(s.env,files,true);
        s.check(flag(miss,"executed")&&num(miss,"count")==32,"faulty-program-ran");
        // Some seeds expose the mutation in every case.
        s.check(!flag(miss,"pass")&&num(miss,"passed")<32,"revision-fault");
        auto ill_formed=p;
        ill_formed.visible[0]["cases"][0]["expected"]=42;
        s.rejects([&](){ill_formed.seal(s.env);},"invalid-cpp-test-shape");
#endif
        std::cout<<s.passed<<" loom checks passed "<<num(plan,"answers")<<" answers\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
