#pragma once
#include "engine.hpp"
#include <csignal>
#include <sys/stat.h>

namespace proof::test {
struct Suite {
    fs::path dir;
    Environment env;
    Options opts;
    int passed=0;
    explicit Suite(const char* exe){
        umask(0077);
        std::signal(SIGPIPE,SIG_IGN);
        env=Environment::locate(fs::current_path(),fs::canonical(exe).parent_path()/"bin");
        dir=fs::temp_directory_path()/("proofloop-"+random_id());
        private_dir(dir);
        opts.pin="unit";
    }
    void check(bool result,const string& name){
        if(!result)throw Error("failed-"+name);
        ++passed;
    }
    template<typename F> void rejects(F run,const string& name){
        try{run();}catch(const Error&){passed++;return;}
        throw Error("unexpected-accept-"+name);
    }
    ~Suite(){
        if(!dir.empty()){
            std::error_code ec;
            fs::remove_all(dir,ec);
        }
    }
};
inline Json make_reply(const Json& request,const Json& value){
    return Json{{"model",model},{"role",request.at("role")},{"effort",request.at("effort")},
        {"text",value.is_string()?str(value):value.dump()},{"tokens",7},{"ms",11},{"finish","stop"}};
}
inline const auto plan=parse(R"({"criteria":["correct output"],"risks":["ambiguous order"],"checks":["verify values"]})");
inline const auto pass=parse(R"({"verdict":"pass","evidence":"both names match the contract"})");
inline const auto read=parse(R"({"read":"*"})");
inline const auto done=parse(R"({"done":"verified"})");
inline const auto solve=parse(R"({"changes":[{"path":"one.txt","content":"Cedar"},{"path":"two.txt","content":"Pine"}],"run":true,"done":"filled"})");
inline Project example(const Environment& env){
    Project p;
    p.kind="project";p.origin=sha("unit");
    auto& b=p.brief;
    b.id="trees";b.stack="artifact";
    b.request="Copy the trees to one.txt and two.txt in that order.";
    b.contract="Capitalize names. No newline.";
    b.inputs={{"trees","cedar\npine"}};
    b.outputs={{"one.txt","text"},{"two.txt","text"}};
    b.files={{"one.txt",""},{"two.txt",""}};
    p.visible=parse(R"([{"id":"first","path":"one.txt","equals":"Cedar"},{"id":"second","path":"two.txt","equals":"Pine"}])");
    p.hidden=p.visible;
    p.hidden[0]["id"]="protected-first";
    p.seal(env);
    return p;
}
struct Script {
    vector<Json> replies;
    vector<Json> requests;
    explicit Script(vector<Json> r):replies(std::move(r)){}
    Inference client(){
        Inference c;
        c.ask=[this](const Json& q){
            auto ix=requests.size();
            if(ix>=replies.size())throw Error("out-of-replies-next-"+text(q,"role")+"-after-"+std::to_string(ix));
            requests.push_back(q);
            return make_reply(q,replies.at(ix));
        };
        return c;
    }
};
} // namespace proof::test
