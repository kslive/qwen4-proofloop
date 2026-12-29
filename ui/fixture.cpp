// Optional, offline build of the synthetic screen fixture. No ADB or signing.
#include "base.hpp"
#include <csignal>
#include <sys/stat.h>
using namespace proof;

namespace {
fs::path location(const char* name){
    auto value=std::getenv(name);
    require(value&&fs::path(value).is_absolute()&&fs::is_directory(value),string("missing-")+name);
    return fs::canonical(value);
}
struct Workspace {
    fs::path path;
    Workspace(const fs::path& out):path(out/("fixture-"+random_id())){
        require(fs::create_directory(path),"temporary-directory");
    }
    ~Workspace(){std::error_code ec;fs::remove_all(path,ec);}
};
void build(const fs::path& out,const string& label){
    auto sdk=location("ANDROID_HOME");
    auto kt=location("KOTLIN_HOME");
    auto home=location("JAVA_HOME"),bin=home/"bin";
    auto tools=sdk/"build-tools/36.0.0",platform=sdk/"platforms/android-36/android.jar";
    Workspace work(out);
    auto dir=work.path;
    vector<string> env={"JAVA_HOME="+home.string(),"PATH="+bin.string()+":/usr/bin:/bin",
        "HOME="+dir.string(),"TMPDIR="+dir.string(),"LANG=en_US.UTF-8"};
    auto call=[&](fs::path binary,vector<string> args){
        auto r=execute(binary,std::move(args),"",120000,1024*1024,env);
        require(r.ok(),"fixture-failed-"+binary.filename().string());
    };
    fs::copy("ui/template",dir,fs::copy_options::recursive);
    for(auto leaf:{"gen","classes","dex"})private_dir(dir/leaf);
    auto activity=dir/"src/MainActivity.kt";
    auto code=read_file(activity);
    const string marker="LAB_FAULTS";
    auto at=code.find(marker);
    require(at!=string::npos&&code.find(marker,at+marker.size())==string::npos,"expected-one-switch");
    code.replace(at,marker.size(),label=="broken"?"true":"false");
    durable(activity,code);
    auto apk=dir/"base.apk";
    call(tools/"aapt2",{"compile","--dir",dir/"res","-o",dir/"res.zip"});
    call(tools/"aapt2",{"link","-I",platform,"--manifest",dir/"AndroidManifest.xml",
        "--java",dir/"gen","-o",apk,dir/"res.zip"});
    call(bin/"javac",{"--release","8","-classpath",platform,"-d",dir/"classes",dir/"gen/lab/q4/transit/R.java"});
    vector<string> args={"-Dkotlin.home="+kt.string(),"-cp",kt/"lib/kotlin-compiler.jar",
        "org.jetbrains.kotlin.cli.jvm.K2JVMCompiler","-no-reflect","-jvm-target","17","-cp",
        platform.string()+":"+(dir/"classes").string(),"-d",dir/"classes"};
    vector<string> sources;
    for(const auto& file:fs::directory_iterator(dir/"src"))
        if(file.path().extension()==".kt")sources.push_back(file.path());
    std::sort(sources.begin(),sources.end());
    args.insert(args.end(),sources.begin(),sources.end());
    call(bin/"java",args);
    call(bin/"jar",{"cf",dir/"app.jar","-C",dir/"classes","."});
    call(tools/"d8",{"--min-api","29","--lib",platform,"--output",dir/"dex",dir/"app.jar",kt/"lib/kotlin-stdlib.jar"});
    vector<string> pack={"-qj",apk};
    for(const auto& file:fs::directory_iterator(dir/"dex"))
        if(file.path().extension()==".dex")pack.push_back(file.path());
    require(pack.size()>2,"missing-dex");
    call("/usr/bin/zip",pack);
    auto target=dir/"ready.apk";
    call(tools/"zipalign",{"4",apk,target});
    call(tools/"zipalign",{"-c","4",target});
    call(tools/"aapt2",{"dump","permissions",target});
    auto data=read_file(target);
    require(data.starts_with("PK"),"invalid-apk");
    durable(out/(label+"-unsigned.apk"),data);
    std::cout<<label<<" unsigned package verified\n";
}
}
int main(int argc,char** argv){
    try{
        std::signal(SIGPIPE,SIG_IGN);
        umask(0077);
        require(argc==1,"fixture-takes-no-arguments");
        const auto out=fs::canonical(argv[0]).parent_path()/"android";
        private_dir(out);
        for(string name:{"broken","fixed"})build(out,name);
    }catch(const std::exception& e){std::cerr<<clean_message(e.what())<<'\n';return 1;}
}
