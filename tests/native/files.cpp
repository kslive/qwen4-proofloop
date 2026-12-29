#include "script.hpp"
#include <sys/stat.h>
using namespace proof;

namespace {
void exercise(test::Suite& s){
    auto src=s.dir/"input";
    private_dir(src);
    const auto manifest=src/"proofloop.json";
    auto spec=parse(R"({
        "synthetic":true,"format":"proofloop/1","id":"basket",
        "request":"Count the apples.","contract":"Write the count and an exact label.",
        "inputs":["fruit/list.txt"],"outputs":{"result/count.json":"json","result/tag.txt":"text"},
        "checks":[{"id":"sum","path":"result/count.json","equals":2}],
        "audit":[{"id":"label","path":"result/tag.txt","equals":"Two"}]
    })");
    auto load=[&](){return load_project(s.env,src);};
    auto changed=[&](const Json& fields,const string& name){
        Json next=spec;next.update(fields);
        write_json(manifest,next);
        s.rejects(load,name);
    };
    write_json(manifest,spec);
    auto input=src/"fruit/list.txt";
    const string original="apple\r\npear\r\napple\n";
    durable(input,original);
    auto p=load();
    s.check(text(p.brief.inputs,"fruit/list.txt")==original,"input-bytes");
    s.check(text(p.brief.files,"result/count.json")=="null","missing-json");
    s.check(text(p.brief.files,"result/tag.txt").empty(),"missing-text");
    auto f=p.brief.files;
    f["result/count.json"]="2";
    f["result/tag.txt"]="Two";
    s.check(flag(p.evaluate(s.env,f),"pass")&&flag(p.evaluate(s.env,f,true),"pass"),"candidate");
    s.check(p.inspect().dump().find("label")==string::npos,"no-audit-name");
    s.rejects([&](){p.brief.accept("fruit/list.txt","");},"read-only-input");
    s.rejects([&](){p.brief.accept("result/count.json","[");},"invalid-json");
    s.rejects([&](){p.brief.accept("result/tag.txt",string("T\0wo",4));},"no-nul");
    s.rejects([&](){p.brief.accept("result/tag.txt","\xc0\x80");},"invalid-utf8");
    for(const string key:{"synthetic","format","request","id","contract","outputs","inputs","stack","update"})
        changed({{key,nullptr}},key);
    changed({{"synthetic",false}},"no-real-data");
    changed({{"server","elsewhere"}},"unsupported-authority");
    changed({{"outputs",{{"x","text"},{"x/y","text"}}}},"nested-target");
    changed({{"outputs",{{"é","text"},{"e\u0301","json"}}}},"equivalent-unicode-names");
    changed({{"outputs",{{"Straße","text"},{"STRASSE","text"}}}},"casefold");
    changed({{"inputs",Json::array({"fruit/list.txt","FRUIT/LIST.TXT"})}},"case-insensitive-alias");
    changed({{"inputs",Json::array({"result/tag.txt"})}},"overlapping-io");
    changed({{"audit",arr()}},"absent-audit");
    changed({{"checks",parse(R"([{"id":"x","command":"noop"}])")}},"no-commands");
    changed({{"checks",Json::array({spec["checks"][0],spec["checks"][0]})}},"duplicate-checks");
    for(const string path:{"","/root","..","../root","dir/../x",".git/s","dir/.local","dir/","a//b",
        "a\\b","x:stream","__proto__","bad\tfile","bad."," space","trail ","x/./y"})
        s.rejects([&](){safe_path(path);},"unsafe-path");
    for(const string path:{"proofloop.json","assessment.json","BRIEF.JSON","fruit/list.txt/a"})
        changed({{"inputs",Json::array({"fruit/list.txt",path})}},"reserved-file");
    write_json(manifest,spec);
    fs::create_directory_symlink(src/"fruit",src/"result");
    s.rejects(load,"directory-link");
    fs::remove(src/"result");
    fs::create_directory_symlink(src,s.dir/"link");
    s.rejects([&](){load_project(s.env,s.dir/"link");},"symlink-root");
    fs::create_hard_link(input,s.dir/"alias");
    s.rejects(load,"hardlink");
    fs::remove(s.dir/"alias");
    fs::rename(input,s.dir/"seed");
    fs::create_symlink(s.dir/"seed",input);
    s.rejects(load,"file-link");
    fs::remove(input);
    require(mkfifo(input.c_str(),0600)==0,"test-fifo");
    s.rejects(load,"no-streams");
    fs::remove(input);
    fs::rename(s.dir/"seed",input);
    s.check(p.spec==load().spec,"stable-version");
    p.unchanged();
    durable(input,"pear");
    s.rejects(p.unchanged,"input-invalidates");
    durable(input,original);
    durable(src/"result/tag.txt","old");
    s.rejects(p.unchanged,"seed-invalidates");
    fs::remove(src/"result/tag.txt");
    auto next=spec;
    next["audit"][0]["equals"]="OTHER";
    write_json(manifest,next);
    s.rejects(p.unchanged,"audit-invalidates");
    write_json(manifest,spec);
    p.unchanged();
    auto out=s.dir/"delivery";
    export_files(out,p.brief,f);
    export_files(out,p.brief,f);
    s.check(read_file(out/"result/tag.txt")=="Two"&&!present(src/"result/tag.txt"),"separate-idempotent-output");
    auto diff=f;
    diff["result/tag.txt"]="Three";
    s.rejects([&](){export_files(out,p.brief,diff);},"cannot-overwrite");
    verify_export(out,p.brief,f);
    fs::create_directory(out/"extra");
    s.rejects([&](){verify_export(out,p.brief,f);},"extra-directory");
    fs::remove(out/"extra");
    fs::create_symlink(input,out/"other");
    s.rejects([&](){verify_export(out,p.brief,f);},"extra-link");
    fs::remove(out/"other");
    fs::remove(out/"result/tag.txt");
    s.rejects([&](){verify_export(out,p.brief,f);},"missing-file");
    fs::create_symlink(input,out/"result/tag.txt");
    s.rejects([&](){verify_export(out,p.brief,f);},"substitution");
    s.check(read_file(input)==original,"unchanged-original");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" project and export checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
