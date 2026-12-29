// Calibrate deterministic evaluators offline. Only the project bundle, never
// the reference files or faulty solutions, is materialized in a task folder.
#include "project.hpp"
#include <sys/stat.h>
using namespace proof;
namespace {
struct Directory {
    fs::path path;
    bool temporary;
    Directory(fs::path p,bool transient):path(std::move(p)),temporary(transient){
        require(fs::create_directory(path),"choose-a-new-directory");
    }
    ~Directory(){
        if(temporary){std::error_code ec;fs::remove_all(path,ec);}
    }
};
void run(const Environment& env,const fs::path& out,bool include_programs){
    const auto study=read_json(env.root/"bench"/"field.json");
    int n=0,valid=0,faults=0,skipped=0;
    for(const auto& series:study.at("runs")){
        const auto label=text(series,"label");
        require(word(label),"invalid-cohort");
        for(const auto& entry:series.at("cases")){
            const auto id=text(entry,"id");
            require(word(id),"invalid-project-id");
            const auto pack=read_json(env.root/"bench"/"tasks"/(id+".json"));
            const auto& doc=pack.at("manifest");
            require(text(doc,"id")==id&&flag(doc,"synthetic")&&num(pack,"seed")==num(entry,"seed"),"different-task");
            const auto folder=out/(label+"-"+id);
            require(fs::create_directory(folder),"duplicate-task");
            durable(folder/"proofloop.json",doc.dump()+"\n",false);
            for(const auto& [path,value]:pack.at("files").items()){
                safe_path(path);
                durable(folder/path,str(value),false);
            }
            auto p=load_project(env,folder);
            require(p.brief.id==id&&p.hidden.is_array(),"invalid-specification");
            if(p.code()&&!include_programs){skipped++;continue;}
            auto check=[&](const Json& files,bool audit){
                p.brief.validate(files);
                auto r=p.evaluate(env,files,audit);
                require(flag(r,"fresh")==audit&&text(r,"hash")==fingerprint(files),"mismatched-receipt");
                require(!audit||(text(r,"note").empty()&&num(r,"count")==num(entry,"checks")),"audit-shape");
                return flag(r,"pass");
            };
            require(i64(pack.at("valid").size())==num(entry,"reference")&&i64(pack.at("faults").size())==num(entry,"mutants"),"calibration-counts");
            for(const auto& files:pack.at("valid")){
                require(check(files,false)&&check(files,true),"rejected-reference-"+id);valid++;
            }
            require(check(p.brief.files,true)==flag(pack,"unchanged"),"wrong-initial-verdict-"+id);
            i64 missed=0;
            for(const auto& files:pack.at("faults")){
                require(!check(files,true),"missed-defect-"+id);
                missed+=check(files,false);faults++;
            }
            require(missed==num(entry,"escaped"),"different-visible-outcomes-"+id);
            p.unchanged();n++;
        }
    }
    require(n>0&&valid>=n&&faults>0,"empty-calibration");
    std::cout<<n<<" projects, "<<valid<<" correct solutions, "<<faults<<" rejected faults, "<<skipped<<" program tasks skipped\n";
}
}
int main(int argc,char** argv){
    try{
        umask(0077);
        bool save=argc>=3&&string_view(argv[1])=="--write",check=argc>=2&&string_view(argv[1])=="--check";
        auto expected=save?3:2;
        bool all=argc==expected+1&&string_view(argv[argc-1])=="--programs";
        require((save||check)&&(argc==expected||all),"replay --check | --write <new-directory> [--programs]");
        auto env=Environment::locate(fs::current_path(),fs::canonical(argv[0]).parent_path()/"bin");
        auto path=save?fs::path(argv[2]):fs::temp_directory_path()/("proofloop-"+random_id());
        Directory workspace(path,!save);
        run(env,workspace.path,all);
    }catch(const std::exception& e){std::cerr<<clean_message(e.what())<<"\n";return 1;}
}
