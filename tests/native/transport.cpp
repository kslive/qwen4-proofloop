#include "loopback.hpp"
using namespace proof;
namespace {
const Json request={{"role","probe"},{"effort","high"},{"source","synthetic-v1"},
    {"system","Check"},{"user","éΩ"},{"model",model}};
void exercise(test::Suite& s,bool unix_only){
    using namespace test;
    auto scenario=[&](string mode,string action="infer",const Json& q=request){
        Server srv([&](const string& path,const Json& value)->Reply{
            if(path=="/v1/models"){
                if(mode=="wrong")return {R"({"data":[{"id":"other"}]})"};
                if(mode=="multiple")return {R"({"data":[{"id":"qwen4-local"},{"id":"other"}]})"};
                return {identity};
            }
            if(path=="/tokenize"){
                require(text(value,"content")=="éΩ","string-lost");
                return {R"({"tokens":[3,4,5]})"};
            }
            if(path=="/props"){
                if(mode=="missing")return {"",404};
                if(mode=="malformed")return {R"({"total_slots":"999"})"};
                return {R"({"total_slots":3})"};
            }
            if(path=="/metrics")return {"llamacpp:prompt_tokens_cached_total 80\nllamacpp:prompt_tokens_total 102\n"
                "llamacpp:requests_processing 0\nllamacpp:requests_deferred 0\n"};
            require(path=="/v1/chat/completions"&&text(value,"model")==model&&value.at("messages")[1]["content"]==q.at("user"),"request-shape");
            require(!has(value,"max_tokens")&&!has(value,"max_completion_tokens")&&flag(value,"stream"),"unexpected-limits");
            auto effort=text(q,"effort");
            require((effort=="off"?!has(value,"reasoning_effort"):text(value,"reasoning_effort")==effort)&&
                flag(value["chat_template_kwargs"],"enable_thinking")==(effort!="off"),"effort");
            if(text(q,"sampling")=="qwen"){
                bool thinking=effort!="off";
                require(value.at("temperature")==Json(thinking?1.0:0.7)&&
                    value.at("top_p")==Json(thinking?0.95:0.80)&&num(value,"top_k")==20&&
                    value.at("min_p")==Json(0.0)&&value.at("presence_penalty")==Json(thinking?0.0:1.5)&&
                    value.at("repeat_penalty")==Json(1.0)&&!has(value,"sampling"),"qwen-sampling-values");
            }else require(num(value,"temperature")==0&&num(value,"top_p")==1&&!has(value,"top_k"),"greedy-default");
            if(mode=="cycle"||mode=="varied"){
                string payload;
                for(int i=0;i<2600;i++)payload+=part({{"reasoning_content","block "+std::to_string(mode=="cycle"?i%16:i)}});
                return {payload+part({{"content","OK"}},"stop")+measured(2601)+eos};
            }
            if(mode=="redirect")return {"",302};
            if(mode=="error")return {event({{"error","service error"}})+eos};
            if(mode=="wire")return {"invalid payload\n"};
            string stream=": ping\n\nevent: message\n";
            stream+=part({{"reasoning_content","discard"}});
            stream+=part({{"content",R"({"g":"Ω)"}},nullptr,mode=="switch"?"other":string(model));
            if(mode=="tool")stream+=part({{"tool_calls",Json::array({obj()})}},"stop");
            else stream+=part({{"content","\"}"}},mode=="partial-finish"?"tool_calls":"stop");
            if(mode=="fake-meter")stream+=event({{"usage",{{"completion_tokens","20"},{"prompt_tokens",22}}}});
            else if(mode=="missing-input")stream+=event({{"usage",{{"completion_tokens",1}}}});
            else if(mode!="unmetered")stream+=measured(220);
            if(mode=="late-text")stream+=part({{"content","extra"}});
            if(mode!="partial")stream+=eos;
            if(mode=="duplicate")stream+=eos;
            if(mode=="late")stream+=part(obj());
            return {stream,200,3};
        },unix_only);
        auto result=execute(s.env.bin/"controller",{action,srv.route},q.dump(),12000,MiB,
            {"PATH=/usr/bin:/bin","HTTP_PROXY=http://localhost:1","ALL_PROXY=http://localhost:1"});
        srv.finish();
        return result;
    };
    auto ok=[&](string mode,string action="infer",const Json& q=request){
        auto r=scenario(mode,action,q);
        require(r.ok(),"unexpected-rejection-"+mode+"-"+clean_message(r.err));
        return parse(r.out);
    };
    auto reply=ok("ok");
    s.check(text(reply,"text")==R"({"g":"Ω"})"&&reply.dump().find("discard")==string::npos,"fragmented-utf8");
    s.check(flag(reply,"reasoningObserved")&&num(reply,"tokens")==220&&num(reply,"promptTokens")==22&&
        num(reply,"chunks")==3&&num(reply,"cachedTokens")==13,"stream-counts");
    if(unix_only)return;
    for(const string effort:{"off","low","xhigh"}){
        auto alt=request;alt["effort"]=effort;
        s.check(text(ok("ok","infer",alt),"effort")==effort,"effort-supported");
    }
    for(const string effort:{"off","low","high","xhigh"}){
        auto alt=request;alt["effort"]=effort;alt["sampling"]="qwen";
        s.check(text(ok("ok","infer",alt),"effort")==effort,"fixed-recipe-"+effort);
    }
    auto stats=ok("ok","metrics");
    s.check(num(stats,"cached")==80&&num(stats,"total")==102&&num(stats,"busy")==0&&num(stats,"queued")==0,"metrics");
    s.check(num(ok("ok","count"),"tokens")==3,"token-count");
    s.check(num(ok("ok","capacity"),"slots")==3&&num(ok("missing","capacity"),"slots")==1&&
            num(ok("malformed","capacity"),"slots")==1,"local-capacity");
    auto stopped=ok("cycle");
    s.check(text(stopped,"finish")=="cycle"&&!has(stopped,"text")&&!has(stopped,"tokens"),"cycle");
    s.check(text(ok("varied"),"text")=="OK","long-non-cycle");
    for(const string name:{"wrong","multiple","switch","tool","partial","duplicate","late","unmetered","partial-finish",
                            "wire","redirect","error","fake-meter","missing-input","late-text"}){
        auto r=scenario(name);
        s.check(r.status==2&&r.out.empty(),"rejected-"+name);
    }
    Server dummy([](const string&,const Json&)->Reply{return {"",400};},true);
    for(const auto& [key,v]:Json::object_t{{"role","system"},{"source","external"},{"model","other"},{"effort","invalid"},{"sampling","custom"}}){
        auto bad=request;bad[key]=v;
        auto r=execute(s.env.bin/"controller",{"infer",dummy.route},bad.dump(),5000);
        s.check(r.status==2,"invalid-"+key);
    }
    for(const string route:{"0","65536","1/foreign","-5","1?","http://localhost","/tmp/not-a-socket"})
        s.check(execute(s.env.bin/"controller",{"infer",route},request.dump(),5000).status==2,"invalid-route");
    fs::permissions(dummy.directory,fs::perms::group_read,fs::perm_options::add);
    s.check(execute(s.env.bin/"controller",{"infer",dummy.route},request.dump(),5000).status==2,"permissions");
    dummy.finish();
    s.check(dummy.requests==0,"refuse-before-network");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s,true);exercise(s,false);
        std::cout<<s.passed<<" transport checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
