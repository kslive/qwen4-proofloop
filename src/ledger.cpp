// Proofloop • process-independent checkpoints and side-effect receipts.
// The controller owns the database. Never give it to the model's sandbox.
#include <sqlite3.h>
#include <json-c/json.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/sha.h>
#endif

using namespace std;
namespace fs = std::filesystem;
using Obj = json_object *;
using Doc = unique_ptr<json_object, decltype(&json_object_put)>;
static void check(bool b, const char* message) {
    if (!b) throw runtime_error(message);
}
static Doc object(const string &s) {
    auto parser=unique_ptr<json_tokener, decltype(&json_tokener_free)>(json_tokener_new_ex(96), json_tokener_free);
    check(bool(parser) && s.size()<INT32_MAX,"invalid-json-input");
    json_tokener_set_flags(parser.get(), JSON_TOKENER_STRICT|JSON_TOKENER_VALIDATE_UTF8);
    Doc v(json_tokener_parse_ex(parser.get(),s.data(),int(s.size())),json_object_put);
    check(v && json_tokener_get_error(parser.get())==json_tokener_success &&
          json_object_is_type(v.get(),json_type_object),"invalid-record");
    return v;
}
static string digest(string_view b) {
    unsigned char bytes[32];
#ifdef __APPLE__
    check(b.size()<=UINT32_MAX,"oversize-digest");
    CC_SHA256(b.data(),CC_LONG(b.size()),bytes);
#else
    SHA256(reinterpret_cast<const unsigned char*>(b.data()),b.size(),bytes);
#endif
    string out;
    const char* hex="0123456789abcdef";
    for(unsigned char c:bytes){out+=hex[c>>4];out+=hex[c&15];}
    return out;
}
static bool key(const string& s){
    return s.size()==64 && s.find_first_not_of("0123456789abcdef")==string::npos;
}
static Obj get(Obj obj,const char* field){Obj v=nullptr;return obj&&json_object_object_get_ex(obj,field,&v)?v:nullptr;}
static string str(Obj o, const char* f) {
    Obj v=get(o,f);
    if(!v||!json_object_is_type(v,json_type_string))return {};
    return {json_object_get_string(v),size_t(json_object_get_string_len(v))};
}
static string encode(Obj v){return json_object_to_json_string_ext(v,JSON_C_TO_STRING_PLAIN);}
static int64_t now(){
    using namespace chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
struct Db {
    sqlite3* db=nullptr;
    explicit Db(const string& file, bool canWrite) {
        fs::path p=fs::absolute(file);
        struct stat st{};
        check(lstat(p.parent_path().c_str(),&st)==0&&S_ISDIR(st.st_mode)&&
              st.st_uid==getuid()&&!(st.st_mode&0077),"use-private-state-directory");
        if(lstat(p.c_str(),&st)==0)
            check(S_ISREG(st.st_mode)&&st.st_uid==getuid()&&st.st_nlink==1&&!(st.st_mode&0077),"unsafe-store");
        int flags=canWrite?(SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE):SQLITE_OPEN_READONLY;
#ifdef SQLITE_OPEN_NOFOLLOW
        flags|=SQLITE_OPEN_NOFOLLOW;
#endif
        check(sqlite3_open_v2((fs::canonical(p.parent_path())/p.filename()).c_str(),&db,flags,nullptr)==SQLITE_OK,"cannot-open-store");
        sqlite3_busy_timeout(db,5000);
        exec("PRAGMA trusted_schema=OFF");
        if(canWrite){
            exec("PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL; PRAGMA fullfsync=ON;");
            exec("CREATE TABLE IF NOT EXISTS records("
                 " seq INTEGER PRIMARY KEY, created INTEGER NOT NULL, kind TEXT NOT NULL,"
                 " prev TEXT NOT NULL, digest TEXT NOT NULL UNIQUE, body TEXT NOT NULL);"
                 "CREATE TABLE IF NOT EXISTS head(one INTEGER PRIMARY KEY CHECK(one=1), n INTEGER NOT NULL, tip TEXT NOT NULL);"
                 "INSERT OR IGNORE INTO head VALUES(1,0,'root');"
                 "CREATE TABLE IF NOT EXISTS effects(id TEXT PRIMARY KEY, intent TEXT NOT NULL, resolution TEXT, proof TEXT);");
        }
    }
    void exec(const char* sql){check(sqlite3_exec(db,sql,nullptr,nullptr,nullptr)==SQLITE_OK,"database-transaction");}
    ~Db(){if(db)sqlite3_close_v2(db);}
    Db(const Db&)=delete;
};
struct Stmt {
    sqlite3_stmt* q=nullptr;
    Stmt(Db& d,const char* sql){
        check(sqlite3_prepare_v2(d.db,sql,-1,&q,nullptr)==SQLITE_OK,"database-statement");
    }
    Stmt(const Stmt&)=delete;
    ~Stmt(){sqlite3_finalize(q);}
    void set(int i,const string& v){check(sqlite3_bind_text(q,i,v.data(),int(v.size()),SQLITE_TRANSIENT)==SQLITE_OK,"bind-text");}
    void set(int i,int64_t v){check(sqlite3_bind_int64(q,i,v)==SQLITE_OK,"bind-number");}
    bool next(){int x=sqlite3_step(q);check(x==SQLITE_ROW||x==SQLITE_DONE,"database-step");return x==SQLITE_ROW;}
    int64_t num(int i){return sqlite3_column_int64(q,i);}
    string text(int i){auto p=sqlite3_column_text(q,i);return p?string(reinterpret_cast<const char*>(p),size_t(sqlite3_column_bytes(q,i))):"";}
};
struct Tip{int64_t n;string hash;};
static Tip head(Db& d){
    Stmt s(d,"SELECT n,tip FROM head WHERE one=1");check(s.next(),"missing-head");
    Tip t{s.num(0),s.text(1)};
    Stmt r(d,"SELECT coalesce(max(seq),0) FROM records");check(r.next()&&r.num(0)==t.n,"truncated-journal");
    return t;
}
static string link(const string& prev,int64_t n,int64_t ts,const string& kind,const string& body){
    return digest(prev+"\n"+to_string(n)+"\n"+to_string(ts)+"\n"+kind+"\n"+body);
}
static Tip append(Db& d,const Tip& t,const string& kind,const string& body){
    int64_t created=now();
    string h=link(t.hash,t.n+1,created,kind,body);
    Stmt s(d,"INSERT INTO records VALUES(?,?,?,?,?,?)");
    s.set(1,t.n+1);s.set(2,created);s.set(3,kind);s.set(4,t.hash);s.set(5,h);s.set(6,body);s.next();
    Stmt u(d,"UPDATE head SET n=?,tip=? WHERE one=1 AND tip=?");
    u.set(1,t.n+1);u.set(2,h);u.set(3,t.hash);u.next();check(sqlite3_changes(d.db)==1,"stale-head");
    return {t.n+1,h};
}
// A named frame is read under the same transaction and integrity checks as
// the head. Looking up an old revision must not rewind the journal.
static string replay(Db& d,Tip t,int64_t frame=0) {
    string last="root", state="null";
    int64_t n=0;
    Stmt s(d,"SELECT seq,created,kind,prev,digest,body FROM records ORDER BY seq");
    while(s.next()){
        auto kind=s.text(2), body=s.text(5);
        check(s.num(0)==++n&&s.text(3)==last&&link(last,n,s.num(1),kind,body)==s.text(4),"journal-integrity");
        if(kind=="snapshot"&&(!frame||n==frame))state=std::move(body);
        last=s.text(4);
    }
    check(n==t.n&&last==t.hash,"head-integrity");
    check(!frame||state!="null","unknown-snapshot");
    return state;
}
static string projection(const string& raw){
    if(raw=="null")return raw;
    Doc input=object(raw), result(json_object_new_object(),json_object_put);
    for(const char* k:{"calls","testRuns","edits","tokens","revision","compactions","spent","waiting","submitted","frozen","updated","planOK","stalled"}){
        auto v=get(input.get(),k);
        if(v&&(json_object_is_type(v,json_type_int)||json_object_is_type(v,json_type_boolean)))
            json_object_object_add(result.get(),k,json_object_get(v));
    }
    string version=str(input.get(),"hash");auto tests=get(input.get(),"tests");
    if(key(version))json_object_object_add(result.get(),"hash",json_object_new_string(version.c_str()));
    if(key(version)&&tests&&str(tests,"hash")==version&&str(tests,"spec")==str(input.get(),"spec")){
        for(auto f:{"passed","count","pass"}){
            auto v=get(tests,f);if(v&&(json_object_is_type(v,json_type_int)||json_object_is_type(v,json_type_boolean)))
                json_object_object_add(result.get(),f,json_object_get(v));
        }
    }
    return encode(result.get());
}
int main(int argc,char** argv){
    try{
        umask(0077);
        check(argc==3||argc==4,"usage: proofdb <file> <save|restore|frame|status|begin|settle|lookup> [previous-head|sequence]");
        string op=argv[2];
        bool write=op=="save"||op=="begin"||op=="settle";
        check(write||op=="lookup"||op=="restore"||op=="frame"||op=="status","unknown-operation");
        check((op=="save"||op=="frame")==bool(argc==4),"wrong-parameters");
        string input;
        if(write||op=="lookup")input=string(istreambuf_iterator<char>(cin),{});
        Db db(argv[1],write);
        db.exec(write?"BEGIN IMMEDIATE":"BEGIN");
        Tip t=head(db);
        string data="null",outcome;
        if(op=="save"){
            check(t.hash==argv[3],"stale-checkpoint");
            auto valid=object(input);
            check(key(str(valid.get(),"hash"))&&key(str(valid.get(),"spec")),"invalid-scope");
            if(t.n){
                Stmt s(db,"SELECT body FROM records WHERE kind='snapshot' ORDER BY seq DESC LIMIT 1");
                if(s.next()){
                    auto prev=object(s.text(0));
                    for(auto k:{"arm","spec","pin","model"})check(str(prev.get(),k)==str(valid.get(),k),"wrong-task");
                }
            }
            t=append(db,t,"snapshot",input);
        }else if(op=="frame"){
            const string arg=argv[3];
            check(!arg.empty()&&arg.size()<19&&arg.front()!='0'&&arg.find_first_not_of("0123456789")==string::npos,"invalid-frame");
            data=replay(db,t,stoll(arg));
        }else if(op=="restore"||op=="status"){
            data=replay(db,t);
            if(op=="status")data=projection(data);
        }else{
            Doc v=object(input);
            auto id=str(v.get(),"id"),intent=str(v.get(),"intent");
            check(key(id)&&key(intent),"invalid-effect");
            Stmt s(db,"SELECT intent,resolution,proof FROM effects WHERE id=?");
            s.set(1,id);
            bool exists=s.next();
            if(exists)check(s.text(0)==intent,"effect-conflict");
            if(op=="begin"&&!exists){
                Stmt b(db,"INSERT INTO effects(id,intent) VALUES(?,?)");
                b.set(1,id);b.set(2,intent);b.next();outcome="execute";
                t=append(db,t,op,input);
            }else if(op=="settle"){
                auto proof=str(v.get(),"proof"),decision=str(v.get(),"result");
                check(exists&&key(proof)&&(decision=="confirmed"||decision=="absent"||decision=="failed"),"invalid-settlement");
                if(!s.text(1).empty()){
                    check(s.text(2)==proof&&s.text(1)==decision,"conflicting-receipt");
                }else{
                    Stmt u(db,"UPDATE effects SET resolution=?, proof=? WHERE id=? AND resolution IS NULL");
                    u.set(1,decision);u.set(2,proof);u.set(3,id);u.next();
                    t=append(db,t,op,input);
                }
                outcome=decision;
            }else outcome=!exists?"unknown":s.text(1).empty()?"reconcile":s.text(1);
        }
        Stmt pending(db,"SELECT count(*) FROM effects WHERE resolution IS NULL");
        check(pending.next(),"unknown-pending");auto n=pending.num(0);
        db.exec("COMMIT");
        cout<<"{\"seq\":"<<t.n<<",\"head\":\""<<t.hash<<"\",\"pending\":"<<n
            <<",\"decision\":\""<<outcome<<"\",\"data\":"<<data<<"}\n";
    }catch(const exception& e){cerr<<e.what()<<'\n';return 2;}
}
