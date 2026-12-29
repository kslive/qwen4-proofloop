#include "script.hpp"
#include <sqlite3.h>
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto path=s.dir/"journal";
    Journal writer(s.env,path),competitor(s.env,path);
    Json original={{"hash",sha("one")},{"spec",sha("brief")},{"model",model},{"pin","build"},
        {"arm","full"},{"calls",1},{"files",{{"a","synthetic-content-must-stay-out-of-status"}}},{"waiting",true}};
    writer.save(original);
    s.rejects([&](){competitor.save(original);},"stale-write");
    s.check(same(Journal(s.env,path).previous,original),"restore");
    s.check(writer.status().dump().find("synthetic-content")==string::npos,"redacted");
    for(const string key:{"arm","spec","pin","model"}){
        auto changed=original;changed[key]=sha("unrelated");
        s.rejects([&](){writer.save(changed);},"wrong-scope");
    }
    write_json(path/"state.json",original);
    auto crash=[&](bool side_effect){
        pid_t child=fork();
        require(child>=0,"cannot-fork-test");
        if(child==0){
            try{
                Journal next(s.env,path);
                if(side_effect)require(next.effect("begin","item","payload")=="execute","bad-action");
                else{
                    auto snapshot=next.previous;
                    snapshot["calls"]=2;snapshot["waiting"]=false;
                    next.save(snapshot);
                }
                std::raise(SIGKILL);
            }catch(...){}
            _exit(97);
        }
        int status=0;
        while(waitpid(child,&status,0)<0)require(errno==EINTR,"wait-failed");
        s.check(WIFSIGNALED(status)&&WTERMSIG(status)==SIGKILL,"exact-interruption");
    };
    crash(false);
    s.check(num(Journal(s.env,path).previous,"calls")==2,"stale-sidecar");
    durable(path/"state.json","{");
    s.check(!flag(Journal(s.env,path).previous,"waiting"),"damaged-sidecar");
    crash(true);
    Journal current(s.env,path);
    s.check(current.pending==1&&num(current.status(),"pending")==1,"unresolved");
    s.check(current.effect("begin","item","payload")=="reconcile","no-blind-retry");
    s.rejects([&](){current.effect("begin","item","different");},"conflicting-payload");
    s.check(current.effect("settle","item","payload","confirmed","receipt")=="confirmed","record-result");
    s.rejects([&](){current.effect("settle","item","payload","confirmed","different");},"conflicting-proof");
    s.check(Journal(s.env,path).effect("begin","item","payload")=="confirmed","found-result");
    s.check(current.effect("lookup","new","intent")=="unknown","lookup-only");
    s.check(current.effect("begin","another","request")=="execute","execute-once");
    s.check(current.effect("settle","another","request","absent","observed-absent")=="absent","verified-missing");
    s.check(current.effect("begin","another","request")=="absent"&&current.pending==0,"resolved");
    auto db=path/"progress.sqlite";
    auto other=s.dir/"indirect";
    private_dir(other);fs::create_symlink(db,other/"progress.sqlite");
    s.rejects([&](){Journal ignored(s.env,other);},"no-linked-journal");
    auto shared=s.dir/"shared";private_dir(shared);
    require(chmod(shared.c_str(),0755)==0,"test-permissions");
    s.rejects([&](){Journal(s.env,shared).save(original);},"require-private-root");
    require(chmod(shared.c_str(),0700)==0,"restore-test-permissions");
    sqlite3* handle=nullptr;
    require(sqlite3_open_v2(db.c_str(),&handle,SQLITE_OPEN_READWRITE,nullptr)==SQLITE_OK,"test-sqlite");
    int rc=sqlite3_exec(handle,"UPDATE records SET body='{}' WHERE seq=1",nullptr,nullptr,nullptr);
    auto written=sqlite3_changes(handle);sqlite3_close(handle);
    require(rc==SQLITE_OK&&written==1,"failed-to-damage-test-store");
    s.rejects([&](){Journal broken(s.env,path);},"verify-entire-log");
}
} // namespace
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" ledger checks passed, two interrupted processes\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
