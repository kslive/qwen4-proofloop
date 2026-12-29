#include "base.hpp"
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <random>
#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/sha.h>
#endif

namespace proof {
std::atomic_bool interrupted{false};

string clip(string_view s,size_t limit){
    auto n=std::min(s.size(),limit);
    while(n&&n<s.size()&&(static_cast<unsigned char>(s[n])&0xc0)==0x80)--n;
    return string(s.substr(0,n));
}
string json_quote(string_view s){return Json(string(s)).dump(-1,' ',false,Json::error_handler_t::replace);}
bool same(const Json& a,const Json& b){
    if(a.is_object()&&b.is_object()){
        if(a.size()!=b.size())return false;
        for(auto it=a.begin();it!=a.end();++it)if(!has(b,it.key())||!same(*it,b.at(it.key())))return false;
        return true;
    }
    if(a.is_array()&&b.is_array()){
        if(a.size()!=b.size())return false;
        for(size_t i=0;i<a.size();i++)if(!same(a[i],b[i]))return false;
        return true;
    }
    return a==b;
}
Json parse(string_view s,const string& reason){
    require(s.find('\0')==string_view::npos,reason);
    using Event=Json::parse_event_t;
    vector<set<string>> stack;
    try{
        return Json::parse(s.begin(),s.end(),[&](int depth,Event e,Json& v){
            require(depth<=128,"nested-data-too-deep");
            if(e==Event::object_start)stack.emplace_back();
            if(e==Event::key)require(!stack.empty()&&stack.back().insert(str(v)).second,"duplicate-json-key");
            if(e==Event::object_end){require(!stack.empty(),reason);stack.pop_back();}
            return true;
        });
    }catch(const Json::exception&){throw Error(reason);}
}
Json action(string_view raw){
    string s=trim(raw);
    if(s.starts_with("```")&&s.ends_with("```")&&s.size()>=6){
        s=trim(string_view(s).substr(3,s.size()-6));
        if(s.starts_with("json")||s.starts_with("JSON"))s=trim(string_view(s).substr(4));
    }
    auto v=parse(s,"return-one-json-action");
    require(v.is_object(),"return-one-json-action");
    if(auto it=v.find("changes");it!=v.end()&&it->is_array()&&it->size()>1&&
       !has(v,"run")&&exactly(it->back(),{"run"})&&flag(it->back(),"run")){
        it->erase(it->end()-1);v["run"]=true;
    }
    return v;
}
string sha(string_view bytes){
    unsigned char digest[32];
#ifdef __APPLE__
    require(bytes.size()<=UINT32_MAX,"input-too-large");
    CC_SHA256(bytes.data(),static_cast<CC_LONG>(bytes.size()),digest);
#else
    SHA256(reinterpret_cast<const unsigned char*>(bytes.data()),bytes.size(),digest);
#endif
    constexpr char digits[]="0123456789abcdef";
    string result;
    result.reserve(64);
    for(auto byte:digest){result+=digits[byte>>4];result+=digits[byte&15];}
    return result;
}
string random_id(){
    std::random_device entropy;
    std::array<unsigned,4> values;
    for(auto& n:values)n=entropy();
    return sha(string_view(reinterpret_cast<char*>(values.data()),sizeof values)).substr(0,24);
}
namespace {
struct Fd {
    int fd=-1;
    Fd()=default;
    explicit Fd(int n):fd(n){}
    Fd(const Fd&)=delete;
    Fd& operator=(const Fd&)=delete;
    void reset(){if(fd>=0){close(fd);fd=-1;}}
    ~Fd(){reset();}
};
void sync_dir(const fs::path& dir){
    Fd d(open(dir.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW));
    require(d.fd>=0&&fsync(d.fd)==0,"directory-sync");
}
}
bool present(const fs::path& p){
    struct stat s{};
    if(lstat(p.c_str(),&s)==0)return true;
    require(errno==ENOENT,"path-lookup");
    return false;
}
string read_file(const fs::path& path,size_t limit){
    Fd f(open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));
    struct stat s{};
    require(f.fd>=0&&fstat(f.fd,&s)==0&&S_ISREG(s.st_mode)&&s.st_size>=0&&size_t(s.st_size)<=limit,"unreadable-file");
    string out;
    out.reserve(s.st_size);
    std::array<char,32768> buf;
    for(;;){
        auto n=read(f.fd,buf.data(),buf.size());
        if(n<0&&errno==EINTR)continue;
        require(n>=0&&out.size()+size_t(n)<=limit,"read-failed");
        if(!n)break;
        out.append(buf.data(),size_t(n));
    }
    require(out.size()==size_t(s.st_size),"file-changed-during-read");
    return out;
}
void ensure_dir(const fs::path& p){
    require(!p.empty(),"empty-directory");
    if(!present(p)){
        if(!p.parent_path().empty()&&!present(p.parent_path()))ensure_dir(p.parent_path());
        require(mkdir(p.c_str(),0700)==0||errno==EEXIST,"directory-create");
    }
    struct stat st{};
    require(lstat(p.c_str(),&st)==0&&S_ISDIR(st.st_mode),"not-a-directory");
}
void private_dir(const fs::path& p){
    ensure_dir(p);
    struct stat st{};
    require(lstat(p.c_str(),&st)==0&&st.st_uid==getuid()&&!(st.st_mode&0077),"private-directory-required");
}
void durable(const fs::path& target,string_view data,bool replace){
    fs::path parent=target.has_parent_path()?target.parent_path():fs::path(".");
    ensure_dir(parent);
    const auto tmp=parent/(".pending-"+random_id());
    Fd f(open(tmp.c_str(),O_CLOEXEC|O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600));
    require(f.fd>=0,"cannot-open-staging-file");
    try{
        while(!data.empty()){
            auto n=write(f.fd,data.data(),data.size());
            if(n<0&&errno==EINTR)continue;
            require(n>0,"write-failed");data.remove_prefix(size_t(n));
        }
        require(fsync(f.fd)==0,"sync-failed");f.reset();
        if(replace)require(rename(tmp.c_str(),target.c_str())==0,"rename-failed");
        else{
            require(link(tmp.c_str(),target.c_str())==0,"record-already-exists");
            require(unlink(tmp.c_str())==0,"staging-cleanup");
        }
        sync_dir(parent);
    }catch(...){unlink(tmp.c_str());throw;}
}
void bind_file(const fs::path& p,const Json& j){
    if(!present(p))durable(p,j.dump()+"\n",false);
    require(same(read_json(p),j),"different-immutable-record");
}
Lease::Lease(const fs::path& p){
    fd=open(p.c_str(),O_CLOEXEC|O_CREAT|O_RDWR|O_NOFOLLOW,0600);
    struct stat s{};
    if(fd<0||fstat(fd,&s)!=0||!S_ISREG(s.st_mode)||s.st_nlink!=1||s.st_uid!=getuid()||flock(fd,LOCK_EX|LOCK_NB)!=0){
        if(fd>=0)close(fd);
        throw Error("trial-already-active-or-unsafe-lock");
    }
}
Lease::~Lease(){if(fd>=0)close(fd);}
string clean_message(string v,size_t limit){
    v=trim(v);
    if(v.empty()||v.size()>limit||v.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_ .")!=string::npos)return "tool-failed";
    return v;
}
void emit(const Json& j){
    static std::mutex io;
    std::lock_guard lock(io);
    std::cout<<j.dump()<<'\n'<<std::flush;
}

// The set of executable paths is selected by the host. Input always travels on stdin.
Response execute(const fs::path& binary,vector<string> args,string_view input,
                 int timeout_ms,size_t max_bytes,vector<string> env){
    require(binary.is_absolute(),"absolute-program-required");
    static std::mutex start_child;
    std::unique_lock spawn_lock(start_child);
    Fd in,in_child,out,out_child,err,err_child;
    auto channel=[](Fd& r,Fd& w){
        int fd[2];
        require(pipe(fd)==0,"pipe-create");r.fd=fd[0];w.fd=fd[1];
        for(auto f:fd)require(fcntl(f,F_SETFD,FD_CLOEXEC)==0,"pipe-flags");
    };
    channel(in_child,in);channel(out,out_child);channel(err,err_child);
    for(auto fd:{in.fd,out.fd,err.fd})require(fcntl(fd,F_SETFL,O_NONBLOCK)==0,"pipe-flags");
    args.insert(args.begin(),binary.string());
    if(env.empty())env={"PATH=/usr/bin:/bin","LANG=C","LC_ALL=C"};
    auto pointers=[](vector<string>& data){
        vector<char*> a;
        for(auto& x:data){require(x.find('\0')==string::npos,"invalid-argument");a.push_back(x.data());}
        a.push_back(nullptr);
        return a;
    };
    auto argv=pointers(args),envp=pointers(env);
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attr;
    require(posix_spawn_file_actions_init(&actions)==0&&posix_spawnattr_init(&attr)==0,"spawn-init");
    struct Cleanup {
        posix_spawn_file_actions_t& file;
        posix_spawnattr_t& attr;
        ~Cleanup(){posix_spawn_file_actions_destroy(&file);posix_spawnattr_destroy(&attr);}
    } cleanup{actions,attr};
    require(posix_spawn_file_actions_adddup2(&actions,in_child.fd,0)==0&&
            posix_spawn_file_actions_adddup2(&actions,out_child.fd,1)==0&&
            posix_spawn_file_actions_adddup2(&actions,err_child.fd,2)==0,"spawn-descriptors");
    short options=POSIX_SPAWN_SETPGROUP;
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
    options|=POSIX_SPAWN_CLOEXEC_DEFAULT;
#endif
    require(posix_spawnattr_setpgroup(&attr,0)==0&&posix_spawnattr_setflags(&attr,options)==0,"spawn-attributes");
    pid_t pid{};
    require(posix_spawn(&pid,binary.c_str(),&actions,&attr,argv.data(),envp.data())==0,"cannot-start-tool");
    in_child.reset();out_child.reset();err_child.reset();spawn_lock.unlock();
    Response result;int code=0;bool finished=false;
    const auto start=Tick::now();
    if(input.empty())in.reset();
    auto drain=[&](Fd& handle,string& target){
        std::array<char,32768> buf;
        auto n=read(handle.fd,buf.data(),buf.size());
        if(n<0&&(errno==EAGAIN||errno==EINTR))return;
        if(n==0){handle.reset();return;}
        require(n>0&&result.out.size()+result.err.size()+size_t(n)<=max_bytes,"tool-output-limit");
        target.append(buf.data(),size_t(n));
    };
    try{
        while(in.fd>=0||out.fd>=0||err.fd>=0||!finished){
            require(!interrupted.load(),"interrupted");
            require(timeout_ms<=0||elapsed(start)<timeout_ms,"tool-timeout");
            if(in.fd<0&&out.fd<0&&err.fd<0&&timeout_ms==0){
                auto r=waitpid(pid,&code,0);
                if(r<0&&errno==EINTR)continue;
                require(r==pid,"wait-failed");finished=true;break;
            }
            pollfd fds[]={{in.fd,POLLOUT,0},{out.fd,POLLIN,0},{err.fd,POLLIN,0}};
            int rc=poll(fds,3,(!finished&&in.fd<0&&out.fd<0&&err.fd<0)?1:100);
            if(rc<0&&errno==EINTR)continue;
            require(rc>=0,"poll-failed");
            if(fds[0].revents){
                auto n=write(in.fd,input.data(),std::min(input.size(),size_t(32768)));
                if(n>0)input.remove_prefix(size_t(n));
                if(input.empty()||(n<0&&errno!=EAGAIN&&errno!=EINTR))in.reset();
            }
            if(fds[1].revents)drain(out,result.out);
            if(fds[2].revents)drain(err,result.err);
            if(!finished){
                pid_t r=waitpid(pid,&code,WNOHANG);
                require(r>=0||errno==EINTR,"wait-failed");
                if(r==pid){finished=true;in.reset();}
            }
        }
        result.status=WIFEXITED(code)?WEXITSTATUS(code):-1;
        return result;
    }catch(...){
        kill(-pid,SIGKILL);
        if(!finished)while(waitpid(pid,&code,0)<0&&errno==EINTR){}
        throw;
    }
}
Environment Environment::locate(const fs::path& home,const fs::path& tools){
    Environment env;
    env.root=fs::canonical(home);env.bin=fs::canonical(tools);
    env.calculator=present(env.bin/"proofquery");
    Json digests=obj();
    for(const string name:{"proofloop","controller","proofpack","proofdb","proofquery"}){
        if(name=="proofquery"&&!env.calculator)continue;
        digests[name]=sha(read_file(env.bin/name));
    }
    if(present(env.bin/"prooffence"))digests["prooffence"]=sha(read_file(env.bin/"prooffence"));
#if defined(__APPLE__) && defined(PROOFLOOP_COMPUTE)
    env.compute=has(digests,"prooffence")&&access("/usr/bin/sandbox-exec",X_OK)==0&&
        present(env.root/"fixtures/drivers/calculate.cpp")&&present(env.root/"policies/build.sb")&&present(env.root/"policies/calculate.sb");
# ifdef PROOFLOOP_COMPUTE_JSON
    env.compute_json=env.compute&&present(env.bin/"compute-json.hpp");
    if(env.compute_json)digests["compute-json.hpp"]=sha(read_file(env.bin/"compute-json.hpp"));
# endif
#endif
    for(const string p:{"policies/build.sb","policies/run.sb","policies/calculate.sb","policies/rn.package.json","policies/jest.cjs",
                       "fixtures/drivers/tape.cpp","fixtures/drivers/calculate.cpp","fixtures/drivers/Main.kt","fixtures/drivers/main.swift","fixtures/drivers/probe.cjs","fixtures/drivers/unit.test.js"})
        if(present(env.root/p))digests[p]=sha(read_file(env.root/p));
    env.build=fingerprint(digests);
    return env;
}
fs::path Environment::run(const string& trial,const string& id)const{
    require(word(trial)&&word(id),"invalid-trial-or-project");
    auto r=root/"runs";
    private_dir(r);private_dir(r/trial);private_dir(r/trial/id);
    return r/trial/id;
}
Json Environment::tool(const string& name,vector<string> args,const Json& data)const{
    require(name=="controller"||name=="proofdb"||name=="proofpack"||name=="proofquery","unexpected-tool");
    auto r=execute(bin/name,std::move(args),data.is_null()?string():data.dump());
    require(r.ok(),clean_message(r.err));
    return parse(r.out,"invalid-tool-reply");
}
} // namespace proof
