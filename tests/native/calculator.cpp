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
    for(auto raw:{
        "WITH bins AS (SELECT 2 n UNION ALL SELECT 1) SELECT count(*) FROM bins",
        "with recursive bins(n) as (values(1) union all select n+1 from bins where n<2) select count(*) from bins",
        "WITH bins AS MATERIALIZED (SELECT NULL AS n UNION ALL SELECT NULL) SELECT count(*) FROM bins",
        "WITH bins AS NOT MATERIALIZED (SELECT 1 n UNION ALL SELECT 2) SELECT count(*) FROM bins",
        "WITH rows1 AS (SELECT 'a''b)' v), rows2 AS (SELECT v FROM rows1 UNION ALL SELECT 'z') SELECT count(*) FROM rows2",
        "WITH rows1 AS (SELECT 'a' [)]), bins AS (SELECT 1 UNION ALL SELECT 2) SELECT count(*) FROM bins",
        "WITH data AS (SELECT DISTINCT value FROM json_each('[1,1,2]')) SELECT count(*) FROM data",
        "WITH data AS (SELECT DISTINCT value FROM json_each('[1,1,2]')) SELECT COUNT(1) FROM data",
        "WITH outer_set(label) AS (SELECT 2 UNION ALL SELECT NULL) SELECT count(*) FROM OUTER_SET"}){
        auto v=sql(raw);
        s.check(v["rows"]==parse("[[2]]"),"computed-count");
    }
    auto counts=sql("WITH recs AS (SELECT DISTINCT value->>0 AS k, value->>1 AS rev FROM "
                    "json_each('[[1,2],[1,2],[1,3],[2,4]]')) SELECT (SELECT count(*) FROM recs),"
                    "(SELECT count(distinct k) FROM recs),(SELECT count(*) FROM "
                    "(SELECT k FROM recs GROUP BY k HAVING count(*)>1))");
    s.check(counts.at("rows")==parse("[[3,2,1]]"),"reused-distinct-count");
    for(auto raw:{
        "SELECT count(*) FROM sqlite_schema",
        "WITH items AS (SELECT 1) SELECT count(*) FROM main.sqlite_master",
        "WITH items AS (SELECT 1) SELECT * FROM sqlite_schema",
        "WITH items AS (SELECT random()) SELECT * FROM items",
        "WITH items AS (SELECT 1) DELETE FROM files",
        "WITH data AS (SELECT 1) SELECT count(*) FROM missing",
        "WITH data AS (SELECT 1) SELECT count(*) FROM data; SELECT 1"}){
        s.rejects([&](){sql(raw);},"read-scope-preserved");
        s.check(same(original,t),"rejected-query-does-not-change-workspace");
    }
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
