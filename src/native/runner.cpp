#include "project.hpp"
#include <regex>
#include <sstream>
#include <unistd.h>

namespace proof {
namespace {
string unescape_identifiers(string_view source){
    string result;
    result.reserve(source.size());
    for(size_t i=0;i<source.size();i++){
        if(source[i]!='\\'||i+1>=source.size()||source[i+1]!='u'){
            result+=source[i];continue;
        }
        size_t start=i+2;
        bool braced=start<source.size()&&source[start]=='{';
        if(braced)start++;
        size_t finish=braced?source.find('}',start):start+4;
        if(finish>source.size()||finish-start>6||start==finish){result+=source[i];continue;}
        auto token=source.substr(start,finish-start);
        if(token.find_first_not_of("abcdefABCDEF0123456789")!=string_view::npos){result+=source[i];continue;}
        unsigned u=std::stoul(string(token),nullptr,16);
        result+=u<128?char(u):'?';i=finish-(braced?0:1);
    }
    return result;
}
}
void validate_source(const string& stack,const string& name,string_view content){
    static const std::regex path(R"(^src/[a-zA-Z0-9_-]+\.[a-z]+$)");
    require(std::regex_match(name,path)&&
        ((stack=="cpp"&&(name.ends_with(".cpp")||name.ends_with(".hpp")))||
         (stack=="rn"&&(name.ends_with(".ts")||name.ends_with(".tsx")))||
         (stack=="swift"&&name.ends_with(".swift"))||(stack=="kt"&&name.ends_with(".kt"))||
         (stack=="js"&&name.ends_with(".mjs"))),"source-out-of-scope");
    require(content.find('\0')==string::npos,"invalid-source");
    // Early diagnostics. The OS sandbox remains mandatory even for a clean source file.
    if(stack=="js"||stack=="rn"){
        const auto raw=unescape_identifiers(content);
        static const std::regex forbidden(R"(\b(eval|Function|process|require|globalThis|Deno|Bun|fetch|WebSocket|XMLHttpRequest|navigator|Buffer|constructor|__proto__|setImmediate)\b|\bimport\s*\(|\bimport\.meta\b|sourceMappingURL)");
        static const std::regex ref(R"((\bfrom\s*|\bimport\s*)['"]([^'"]+)['"])");
        static const std::regex relative(R"(^\./[a-zA-Z0-9_-]+(\.mjs)?$)");
        require(!std::regex_search(raw,forbidden),"forbidden-capability");
        for(std::sregex_iterator it(raw.begin(),raw.end(),ref),end;it!=end;it++){
            auto dep=(*it)[2].str();
            require(std::regex_match(dep,relative)||(stack=="rn"&&(dep=="react"||dep=="react-native")),"module-boundary");
        }
    }else if(stack=="cpp"){
        check_cpp(name,content);
    }else{
        static const std::regex forbidden(R"(\b(exec|system|exit|abort|fork|Process|Runtime|ProcessBuilder|Network|URLSession|FileManager|FileHandle|File|Application|UserDefaults|Thread|stdin|stdout|readLine|readln|loadLibrary|native|Unsafe\w*|NS\w*Task)\b|java\.(io|nio|net|lang\.reflect)|kotlin\.(io|reflect)|#(file|sourceLocation|externalMacro)|@(main|_silgen_name)|@file:DependsOn|Darwin|Glibc)");
        require(!std::regex_search(content.begin(),content.end(),forbidden),"forbidden-capability");
    }
}
#if defined(__APPLE__)
namespace {
struct ArtifactDir {
    fs::path path;
    explicit ArtifactDir(const fs::path& root){
        const auto sandbox=root/"sandbox";
        private_dir(sandbox);
        path=sandbox/("job_"+random_id());
        require(fs::create_directory(path),"create-sandbox");
        private_dir(path/"src");private_dir(path/"tmp");private_dir(path/"tmp"/"cache");
    }
    ~ArtifactDir(){std::error_code ec;fs::remove_all(path,ec);}
};
void replace(string& s,const string& needle,const string& replacement){
    if(needle.empty())return;
    size_t i=0;
    while((i=s.find(needle,i))!=string::npos){s.replace(i,needle.size(),replacement);i+=replacement.size();}
}
string toolchain(vector<string> args){
    auto r=execute("/usr/bin/xcrun",std::move(args),"",12000);
    require(r.ok(),"developer-toolchain-required");
    return trim(r.out);
}
string node_runtime(){
    if(auto p=std::getenv("PROOFLOOP_NODE");p&&fs::path(p).is_absolute()&&access(p,X_OK)==0)return fs::canonical(p).string();
    for(const auto& p:{"/opt/homebrew/bin/node","/usr/local/bin/node","/usr/bin/node"})if(access(p,X_OK)==0)return fs::canonical(p).string();
    if(auto search=std::getenv("PATH")){
        std::istringstream paths(search);
        string dir;
        while(std::getline(paths,dir,':')){
            auto node=fs::path(dir)/"node";
            if(node.is_absolute()&&access(node.c_str(),X_OK)==0&&fs::is_regular_file(node))
                return fs::canonical(node).string();
        }
    }
    throw Error("node-required-for-selected-target");
}
Json read_output(const string& mode,const string& out,size_t count){
    std::istringstream read(out);
    Json answers=arr();
    string line;
    bool seen=false;
    while(std::getline(read,line)){
        if(mode=="krun"||mode=="srun"||mode=="crun"){
            require(line=="!"||line.starts_with("!\t"),"invalid-program-output");
            Json fields=arr();
            for(size_t i=1;i<line.size();){
                size_t next=line.find('\t',i+1);
                fields.push_back(line.substr(i+1,next-i-1));i=next;
            }
            answers.push_back(std::move(fields));
        }else if(line.starts_with("Q4RESULT ")){
            require(!seen,"duplicate-result");
            answers=parse(string_view(line).substr(9),"invalid-program-output");seen=true;
        }
    }
    require(answers.is_array()&&answers.size()==count,"invalid-output-count");
    return answers;
}
} // namespace
#endif
Json run_cases(const Environment& env,const string& stack,const Json& files,const Json& inputs){
    const bool calc=stack=="compute";
    require(files.is_object()&&!files.empty()&&files.size()<48&&inputs.is_array()&&(calc||!inputs.empty()),"expected-code-and-samples");
    if(calc)require(env.compute&&exactly(files,{"src/calculation.cpp"})&&nonempty(field(files,"src/calculation.cpp")),"calculation-not-enabled");
    for(const auto& [p,c]:files.items())validate_source(calc?"cpp":stack,p,str(c));
    if(!calc)for(const auto& x:inputs)input_shape(stack,x);
#ifndef __APPLE__
    (void)env;
    throw Error("macos-sandbox-required");
#else
    require(access("/usr/bin/sandbox-exec",X_OK)==0,"macos-sandbox-required");
    ArtifactDir sandbox(env.root);
    const auto& base=sandbox.path;
    string d=base.string(),node=d+"/tmp/no-node",jdk=d+"/tmp/no-jdk",kt=d+"/tmp/no-kotlin",rn=d+"/tmp/no-rn",sdk="/";
    const auto templates=env.root/"fixtures"/"drivers";
    auto install=[&](const string& name){durable(base/name,read_file(templates/name),false);};
    vector<string> paths;
    for(const auto& [path,value]:files.items()){
        require(value.is_string(),"expected-code-file");
        durable(base/path,str(value),false);paths.push_back(path);
    }
    std::sort(paths.begin(),paths.end());
    string input=calc?frame_inputs(inputs):inputs.dump();
    if(stack=="kt"||stack=="swift"||stack=="cpp"){
        input.clear();
        for(const auto& row:inputs){
            for(size_t i=0;i<row.size();i++){if(i)input+='\t';input+=str(row[i]);}
            input+='\n';
        }
    }
    using Command=std::pair<string,vector<string>>;
    vector<Command> modes;
    if(stack=="cpp"||calc){
        auto compiler=toolchain({"--find","clang++"});sdk=toolchain({"--show-sdk-path"});
        const string driver=calc?"calculate.cpp":"tape.cpp";
        install(driver);
        if(calc&&env.compute_json)durable(base/"src/json.hpp",read_file(env.bin/"compute-json.hpp"),false);
        vector<string> build={compiler,"-std=c++20","-O1","-Werror=return-type","-fno-color-diagnostics",
            "-isysroot",sdk,"-I",d+"/src",driver};
        for(const auto& path:paths)if(path.ends_with(".cpp"))build.push_back(path);
        build.insert(build.end(),{"-o","cpp-case"});
        modes.emplace_back("cpp",build);
        modes.emplace_back("crun",vector<string>{d+"/cpp-case"});
    }else if(stack=="swift"){
        auto sw=toolchain({"--find","swiftc"});sdk=toolchain({"--show-sdk-path"});
        install("main.swift");
        vector<string> compile{sw,"-swift-version","6","-module-cache-path",d+"/tmp/cache","-sdk",sdk,"-module-name","Lab","main.swift"};
        compile.insert(compile.end(),paths.begin(),paths.end());
        compile.insert(compile.end(),{"-o","swift-case"});
        modes.emplace_back("swift",compile);modes.emplace_back("srun",vector<string>{d+"/swift-case"});
    }else if(stack=="kt"){
        install("Main.kt");
        jdk=fs::canonical(env.root/"kits/jdk/Contents/Home").string();
        kt=fs::canonical(env.root/"kits/kotlin").string();
        vector<string> java{jdk+"/bin/java","-Djava.io.tmpdir="+d+"/tmp","-Duser.home="+d,"-XX:-UsePerfData"};
        string coroutines=kt+"/lib/kotlinx-coroutines-core-jvm.jar";
        auto compile=java;
        compile.insert(compile.end(),{"-Dkotlin.home="+kt,"-XX:ActiveProcessorCount=3","-Xmx1g","-cp",kt+"/lib/kotlin-compiler.jar",
          "org.jetbrains.kotlin.cli.jvm.K2JVMCompiler","-no-reflect","-cp",coroutines,"-jvm-target","17","-d",d+"/classes","Main.kt"});
        compile.insert(compile.end(),paths.begin(),paths.end());
        java.insert(java.end(),{"-XX:ActiveProcessorCount=2","-Xmx192m","-cp",d+"/classes:"+kt+"/lib/kotlin-stdlib.jar:"+coroutines,"MainKt"});
        modes.emplace_back("kotlin",compile);modes.emplace_back("krun",java);
    }else if(stack=="js"){
        install("probe.cjs");node=node_runtime();
        modes.emplace_back("check",vector<string>{node,d+"/probe.cjs"});
    }else if(stack=="rn"){
        node=node_runtime();rn=fs::canonical(env.root/"kits/rn").string();
        auto root=rn+"/node_modules";
        auto config=parse(R"({"compilerOptions":{"target":"es2022","module":"commonjs","jsx":"react-jsx","esModuleInterop":true,"strict":true,"allowSyntheticDefaultImports":true,"noEmit":true,"lib":["ES2022"],"skipLibCheck":true,"moduleResolution":"node","types":["react"],"baseUrl":"."},"include":["src/*.ts","src/*.tsx"]})");
        auto& options=config["compilerOptions"];
        options["typeRoots"]=Json::array({root+"/@types"});
        options["paths"]={{"react",Json::array({root+"/@types/react/index.d.ts"})},{"react/*",Json::array({root+"/@types/react/*"})},
                          {"react-native",Json::array({root+"/react-native/types/index.d.ts"})}};
        write_json(base/"tsconfig.json",config);
        durable(base/"jest.config.cjs",read_file(env.root/"policies/jest.cjs"),false);
        durable(base/"inputs.json",input,false);input.clear();install("unit.test.js");
        modes.emplace_back("tsc",vector<string>{node,root+"/typescript/bin/tsc","--noEmit","--pretty","false","--project",d+"/tsconfig.json"});
        modes.emplace_back("jest",vector<string>{node,root+"/jest/bin/jest.js","--runInBand","--no-cache","--silent","--config",d+"/jest.config.cjs","--runTestsByPath",d+"/unit.test.js"});
    }else throw Error("unsupported-stack");
    vector<string> environment={"HOME="+d,"CFFIXED_USER_HOME="+d,"USER=bench","LOGNAME=bench","LANG=en_US.UTF-8",
        "LC_ALL=en_US.UTF-8","TZ=UTC","TMPDIR="+d+"/tmp","TMP="+d+"/tmp","TEMP="+d+"/tmp","PATH=/usr/bin:/bin",
        "SDKROOT="+sdk,"NODE_ENV=test","CI=1","NODE_PATH="+rn+"/node_modules","JAVA_HOME="+jdk};
    for(size_t i=0;i<modes.size();i++){
        const auto& [mode,command]=modes[i];
        const bool last=i+1==modes.size();
        bool build=mode=="kotlin"||mode=="swift"||mode=="cpp";
        vector<string> argv={d,"/usr/bin/sandbox-exec","-D","WORK="+d,"-D","NODE="+node,"-D","JDK="+jdk,
            "-D","KOTLIN="+kt,"-D","RN="+rn,"-D","EXEC="+d+(stack=="cpp"||calc?"/cpp-case":"/swift-case"),"-f",(env.root/"policies"/(build?"build.sb":calc?"calculate.sb":"run.sb")).string()};
        argv.insert(argv.end(),command.begin(),command.end());
        try{
            auto r=execute(env.bin/"prooffence",argv,last?input:"",build||mode=="tsc"?80000:mode=="jest"?32000:10000,1800000,environment);
            if(!r.ok()){
                auto message=trim(r.err+"\n"+r.out);
                if(message.empty())message="Process ended with status "+std::to_string(r.status);
                replace(message,d,"[work]");replace(message,env.root.string(),"[project]");
                message=std::regex_replace(clip(message,3000),std::regex(R"(/(Users|private|opt|home)/[^\s:]+)"),"[local]");
                string safe=Json(clip(message,1850)).dump(-1,' ',false,Json::error_handler_t::replace);
                return {{"ok",false},{"stage",mode},{"error",parse(safe)}};
            }
            if(last&&calc){
                auto values=unpack_results(r.out);
                auto again=execute(env.bin/"prooffence",argv,input,10000,1800000,environment);
                require(again.ok()&&again.out==r.out,"non-repeatable-calculation");
                return {{"ok",true},{"stage","compute"},{"outputs",std::move(values)}};
            }
            if(last)return {{"ok",true},{"stage",mode},{"outputs",read_output(mode,r.out,inputs.size())}};
        }catch(const Error& e){
            if(interrupted||string_view(e.what())=="cannot-start-tool")throw;
            return {{"ok",false},{"stage",mode},{"error",clean_message(e.what())}};
        }
    }
    throw Error("no-stage");
#endif
}
} // namespace proof
