#include "report.hpp"
#include "repairs.hpp"
namespace report {

void Report::archive(const Json& history){
        auto count=[&](string key,size_t expected){
            const auto& group=history.at(key);
            require(group.is_array()&&group.size()==expected,"invalid-history-"+key);
        };
        count("pilot",2);count("matrix",6);count("blind",7);count("compaction",6);count("cache",2);
        const auto& packs=history.at("compaction");
        require(sum(packs,"pass")==36&&sum(packs,"checks")==36,"memory-result-changed");
        i64 peak=0;for(auto& x:packs)peak=std::max(peak,integer(x,"history"));
        require(peak==2053873,"changed-memory-range");
        auto lookups=select_rows(history.at("retrieval"),"version","revised");
        require(lookups.size()==2&&sum(lookups,"closed")==2&&sum(lookups,"received")==2&&sum(lookups,"checks")==4,"invalid-retrieval");
        const auto& original=one(history.at("retrieval"),"version","initial");
        require(!boolean(original,"closed"),"missing-initial-failure");
        int n=0;
        for(auto& cache:history.at("cache")){
            auto& probes=cache.at("rows");
            require(probes.size()==6,"incomplete-cache");
            for(auto& row:probes){
                require(integer(row,"n")==integer(cache,"host")&&integer(row,"input")>=integer(row,"cached")&&boolean(row,"correct"),"invalid-cache-result");
                if(text(row,"type").starts_with("tail")){require(integer(row,"cached")==10240,"different-cache-count");++n;}
            }
        }
        require(n>=2,"missing-tail-probe");
        for(const auto& id:{"folio","estuary"}){
            auto pilot=read_json("bench/"+string(id)+".json");
            auto& rows=pilot.at("rows");
            require(rows.size()==2&&sum(rows,"accepted")==2&&text(pilot,"model")==name&&text(pilot,"fixture")==id,"invalid-pilot");
            if(string(id)=="folio"){
                require(flag(pilot,"identical")&&sum(rows,"passed")==16&&num(rows[0],"parentCalls")==5&&
                        num(rows[1],"parentCalls")+num(rows[1],"workerCalls")==10,"folio-summary");
            }else{
                require(sum(rows,"hidden")==180&&num(rows[0],"calls")==8&&num(rows[1],"calls")==14&&
                        num(rows[0],"first")==69&&num(rows[1],"first")==60,"estuary-summary");
            }
        }
    }
void Report::run(bool check){
        auto data=read_json("bench/results.json");
        archive(data);
        paired(data);
        pilots(read_json("bench/native.json"));
        fields(read_json("bench/field.json"));
        prediction(read_json("bench/prediction.json"));
        continuations(read_json("bench/continuations.json"));
        kernels(read_json("bench/prefix.json"));
        comparisons(data,read_json("bench/autonomy.json"));
        const auto doc=repairs::update(*this,read_file("README.md"));
        const string begin="<!-- metrics:start -->",end="<!-- metrics:end -->";
        auto a=doc.find(begin),b=doc.find(end);
        require(a!=string::npos&&b!=string::npos&&a<b&&a==doc.rfind(begin)&&b==doc.rfind(end),"missing-readme-markers");
        auto original=doc.substr(0,a+begin.size())+"\n\n"+trim(front)+"\n\n"+doc.substr(b);
        save("README.md",original);
        int stale=0;
        for(const auto& [path,v]:files){
            if(present(path)&&v==read_file(path))continue;
            if(check){std::cerr<<"outdated "<<path<<"\n";++stale;}
            else durable(path,v);
        }
        require(!stale,"run-measurements-write");
        std::cout<<"Verified "<<files.size()<<" generated files and the historical controls.\n";
    }
} // namespace report
int main(int argc,char** argv){
    try{
        proof::require(argc==2&&(std::string_view(argv[1])=="--check"||std::string_view(argv[1])=="--write"),"measurements --check | --write");
        report::Report{}.run(std::string_view(argv[1])=="--check");
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
