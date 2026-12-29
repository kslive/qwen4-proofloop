#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;auto dir=s.dir/"calc";private_dir(dir);
    auto t=initial(p,opts);
    Inference offline;
    Journal log(s.env,dir);
    Turn op{s.env,p,dir,opts,offline,log,t};
    auto sql=[&](const string& q){return select(s.env,p.brief,t["files"],q);};
    auto original=t;
    for(const string q:{"SELECT 1; SELECT 2","PRAGMA user_version","DELETE FROM files","SELECT * FROM sqlite_master",
            "SELECT random()","SELECT current_timestamp","SELECT ?1","ATTACH ':memory:' AS other",
            "INSERT INTO files VALUES ('z','q',1)","EXPLAIN SELECT 3","SELECT 1e500","SELECT 9007199254740993",
            "SELECT x'AA'","SELECT 1 AS x FROM missing","SELECT char(0)","SELECT char(55299)",
            "SELECT printf('%40000000s','x')","SELECT load_extension('extension')"}){
        s.rejects([&](){op.apply(Json{{"query",q}},"work");},"unsupported-select");
        s.check(t==original,"unchanged");
    }
    s.rejects([&](){sql(string("SELECT 1\0",9));},"nul");
    for(auto raw:{R"({"query":"SELECT 0","save":"trees","as":"rows"})",
                  R"({"query":"SELECT 1","done":"done"})",R"({"query":"SELECT 1","save":"one.txt","as":"text"})",
                  R"({"query":"SELECT 1","save":["one.txt","one.txt"]})",
                  R"({"query":"SELECT 'one.txt' path,'A' content","save":["two.txt"]})",
                  R"({"query":"SELECT 'one.txt' path,'A' content UNION ALL SELECT 'one.txt','B'","save":["one.txt","two.txt"]})",
                  R"({"query":"SELECT 1","save":[]})",R"({"query":"SELECT 1","as":"unknown"})",
                  R"({"query":"SELECT 1 x,2 x","save":"one.txt","as":"objects"})",
                  R"({"query":"SELECT 1","run":"yes"})"}){
        s.rejects([&](){op.apply(parse(raw),"work");},"invalid-save");
        s.check(t==original,"atomic-refusal");
    }
    auto row=sql("SELECT hex(char(65,769)),printf('%06d',17),unicode(char(128640))");
    s.check(row["rows"]==parse(R"([["41CC81","000017",128640]])"),"unicode");
    auto label="length('"+string(2048,'Z')+"')=2048";
    auto answer=sql("SELECT "+label);
    s.check(answer["rows"]==parse("[[1]]")&&answer["columns"][0]==label,"long-expression");
    auto events=arr(),expected=parse("[[0,0,0],[1,0,0],[2,0,0]]");
    for(int i=0;i<5000;i++){
        events.push_back(Json::array({i,"α号",i%3}));
        auto& k=expected[i%3];
        k[1]=k[1].get<int>()+1;k[2]=k[2].get<int>()+i;
    }
    auto extra=p.brief;extra.inputs["events"]=events.dump();
    auto result=select(s.env,extra,t["files"],"SELECT value->>2 AS bucket,count(*),sum(value->>0) FROM files f,json_each(f.content) WHERE f.path='events' GROUP BY bucket ORDER BY bucket");
    s.check(result["rows"]==expected,"large-input");
    auto preview=op.calculate({{"query","SELECT path,writable FROM files ORDER BY path"}});
    s.check(preview.find("one.txt")!=string::npos&&preview.find("progress.sqlite")==string::npos&&num(t,"edits")==0,"read-scope");
    auto query=parse(R"({"query":"SELECT 'one.txt' AS path,'Cedar' AS content UNION ALL SELECT 'two.txt','Pine'","save":["one.txt","two.txt"],"run":true})");
    op.calculate(query);
    s.check(num(t,"edits")==1&&flag(t,"pendingRun")&&t["files"]["one.txt"]=="Cedar"&&t["files"]["two.txt"]=="Pine","multi-write");
    test::Script start({test::plan,query});
    auto live=s.dir/"recovery";
    opts.can_start=[&](){return start.requests.size()<2;};
    auto previous=play(s.env,p,live,opts,start.client());
    s.check(flag(previous["tests"],"pass")&&previous["computations"].size()==1,"saved");
    opts.can_start=[](){return true;};
    test::Script finish({test::pass,test::done});
    auto last=play(s.env,p,live,opts,finish.client());
    auto scored=grade(s.env,p,live,opts);
    s.check(num(last,"edits")==1&&num(last,"testRuns")==1&&text(scored["gate"],"action")=="accept","recovered");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" calculator checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
