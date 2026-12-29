// Q4 Lab. No URL, provider, tools or model can be overridden by a response.
#include <json-c/json.h>
#include <curl/curl.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <memory>
#include <regex>
#include <set>
#include <exception>
#include <cstdlib>
#include <deque>
#include <vector>
#include <functional>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
using namespace std;
using J=json_object*;
using Ptr=unique_ptr<json_object,decltype(&json_object_put)>;
static Ptr hold(J obj){return {obj,json_object_put};}
static void insist(bool q,string s){if(!q)throw runtime_error(s);}
static J get(J a,const char* k){J v=nullptr;return a&&json_object_object_get_ex(a,k,&v)?v:nullptr;}
static string val(J a){return a&&json_object_is_type(a,json_type_string)?string(json_object_get_string(a),json_object_get_string_len(a)):"";}
static string s(J a,const char* k){return val(get(a,k));}
static bool yes(J a,const char* k){J v=get(a,k);return v&&json_object_is_type(v,json_type_boolean)&&json_object_get_boolean(v);}
static void prop(J a,const char* k,string v){json_object_object_add(a,k,json_object_new_string_len(v.c_str(),v.size()));}
static void number(J a,const char* k,int64_t n){json_object_object_add(a,k,json_object_new_int64(n));}
static void boolean(J a,const char* k,bool f){json_object_object_add(a,k,json_object_new_boolean(f));}
static string encode(J j){return json_object_to_json_string_ext(j,JSON_C_TO_STRING_PLAIN);}
static Ptr decode(const string& raw){
  auto t=unique_ptr<json_tokener,decltype(&json_tokener_free)>(json_tokener_new_ex(40),json_tokener_free);
  json_tokener_set_flags(t.get(), JSON_TOKENER_STRICT | JSON_TOKENER_VALIDATE_UTF8);
  auto r=hold(json_tokener_parse_ex(t.get(),raw.data(),raw.size()));
  insist(r&&json_tokener_get_error(t.get())==json_tokener_success,"JSON");
  return r;
}
static size_t countJ(J x){return x&&json_object_is_type(x,json_type_array)?json_object_array_length(x):0;}
static bool allowed(string role){return role=="author"||role=="designer"||role=="repair"||role=="alternate"||role=="check"||role=="probe";}
static const string model="qwen4-local";
// Parse the stream incrementally. Only the candidate, counters and timestamps
// outlive a chunk. Heartbeats never contain tokens, prompt text or file paths.
// A growing response may be valid. A long exact repeating suffix is a
// different signal. Keep one-way in-memory fingerprints, never raw analysis.
class Cycle {
  deque<size_t> tail;
  size_t position = 0;
public:
  bool add(const string& token){
    if(token.empty())return false;
    tail.push_back(hash<string>{}(token));
    if(tail.size()>32768)tail.pop_front();
    if(++position%256||tail.size()<2048)return false;
    // The prefix function on reversed tokens finds periodic suffixes.
    vector<size_t> prefix(tail.size());
    const auto at=[&](size_t i){return tail[tail.size()-1-i];};
    for(size_t i=1;i<tail.size();++i){
      size_t j=prefix[i-1];
      while(j&&at(j)!=at(i))j=prefix[j-1];
      if(at(j)==at(i))++j;
      prefix[i]=j;
      const auto period=i+1-j;
      if(i+1>=2048&&(i+1)/period>=6)return true;
    }
    return false;
  }
};
struct Completion {
  string answer,finish,pending;
  int64_t tok=-1,pref=-1,frames=0,cached=-1;
  Cycle cycle;bool looping=false;
  size_t thought=0;
  bool done=false;
  chrono::steady_clock::time_point start=chrono::steady_clock::now(),last=start;
  int64_t first=-1;
  bool pulse=false;
  Completion(){const auto f=getenv("PROOFLOOP_PULSE");pulse=f&&string(f)=="1";}
  int64_t elapsed() const{return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-start).count();}
  void lineIn(string line){
    if(!line.empty()&&line.back()=='\r')line.pop_back();
    if(line.empty()||line[0]==':'||line.starts_with("event:"))return;
    insist(line.starts_with("data:"),"not-event-stream");string piece=line.substr(5);
    while(piece.size()&&piece.front()==' ')piece.erase(0,1);
    if(piece=="[DONE]"){insist(!done,"duplicate-finish");done=true;return;}
    insist(!done,"event-after-done");auto chunk=decode(piece);auto c=chunk.get();
    insist(!get(c,"error"),"server-stream-error");
    if(!s(c,"model").empty())insist(s(c,"model")==model,"model-changed");
    J u=get(c,"usage");
    if(u&&get(u,"completion_tokens")){
      auto output=get(u,"completion_tokens"),input=get(u,"prompt_tokens");
      insist(json_object_is_type(output,json_type_int)&&input&&json_object_is_type(input,json_type_int),"invalid-usage");
      tok=json_object_get_int64(output);pref=json_object_get_int64(input);
    }
    if(auto detail=get(u,"prompt_tokens_details")){
      if(auto hits=get(detail,"cached_tokens");hits&&json_object_is_type(hits,json_type_int))cached=json_object_get_int64(hits);
    }
    auto choices=get(c,"choices");if(!countJ(choices))return;
    insist(finish.empty(),"choice-after-finish");
    insist(countJ(choices)==1,"choice-count");J ch=json_object_array_get_idx(choices,0),delta=get(ch,"delta");
    auto tools=get(delta,"tool_calls");
    insist((!tools||(json_object_is_type(tools,json_type_array)&&!countJ(tools)))&&!get(delta,"function_call"),"unexpected-tool");
    for(auto key:{"content","reasoning","reasoning_content"})
      if(auto item=get(delta,key))insist(json_object_is_type(item,json_type_string),"invalid-delta");
    const auto hidden=s(delta,"reasoning_content")+s(delta,"reasoning");
    thought+=hidden.size();
    if(!hidden.empty()&&cycle.add(hidden)){
       looping=true;
       throw runtime_error("repeated-inference");
    }
    answer+=s(delta,"content");
    if(!s(ch,"finish_reason").empty())finish=s(ch,"finish_reason");
    ++frames;
    if(first<0)first=elapsed();
    if(pulse&&chrono::steady_clock::now()-last>=chrono::seconds(3)){
      last=chrono::steady_clock::now();
      cerr<<"@pulse "<<frames<<" "<<elapsed()<<'\n';
    }
  }
  void append(const char* data,size_t n){
    pending.append(data,n);
    size_t i=0,end;
    while((end=pending.find('\n',i))!=string::npos){
      lineIn(pending.substr(i,end-i));i=end+1;
    }
    if(i)pending.erase(0,i);
  }
  void flush(){if(!pending.empty())lineIn(std::move(pending));pending.clear();}
};
struct Sink {
  Completion* stream;
  string buf;
  exception_ptr error;
};
static size_t collect(char* buf,size_t sz,size_t n,void* ptr) noexcept {
  auto& v=*static_cast<Sink*>(ptr);size_t l=sz*n;
  try{
    if(v.stream)v.stream->append(buf,l);
    else v.buf.append(buf,l);
    return l;
  }catch(...){v.error=current_exception();return 0;}
}
static string local(const string& path,string endpoint,const string& body="",Completion* stream=nullptr){
  auto h=unique_ptr<CURL,decltype(&curl_easy_cleanup)>(curl_easy_init(),curl_easy_cleanup);
  insist(bool(h),"curl-init");Sink sink{stream,{},{}};const bool tcp=!path.empty()&&path[0]!='/';
  string url=(tcp?"http://127.0.0.1:"+path+"/":"http://localhost/")+((endpoint=="tokenize"||endpoint=="metrics"||endpoint=="props")?endpoint:"v1/"+endpoint);
  curl_easy_setopt(h.get(),CURLOPT_URL,url.c_str());
  if(!tcp)curl_easy_setopt(h.get(),CURLOPT_UNIX_SOCKET_PATH,path.c_str());
  curl_easy_setopt(h.get(),CURLOPT_PROXY,"");curl_easy_setopt(h.get(),CURLOPT_NOPROXY,"*");
  curl_easy_setopt(h.get(),CURLOPT_FOLLOWLOCATION,0L);
  curl_easy_setopt(h.get(),CURLOPT_CONNECTTIMEOUT,5L);curl_easy_setopt(h.get(),CURLOPT_LOW_SPEED_LIMIT,1L);curl_easy_setopt(h.get(),CURLOPT_LOW_SPEED_TIME,300L);
  if(endpoint=="props")curl_easy_setopt(h.get(),CURLOPT_TIMEOUT_MS,2000L);
  curl_easy_setopt(h.get(),CURLOPT_NOSIGNAL,1L);
  curl_easy_setopt(h.get(),CURLOPT_WRITEFUNCTION,collect);curl_easy_setopt(h.get(),CURLOPT_WRITEDATA,&sink);
  auto headers=unique_ptr<curl_slist,decltype(&curl_slist_free_all)>(curl_slist_append(nullptr,"Content-Type: application/json"),curl_slist_free_all);
  if(!body.empty()){
    curl_easy_setopt(h.get(),CURLOPT_HTTPHEADER,headers.get());curl_easy_setopt(h.get(),CURLOPT_POSTFIELDS,body.c_str());
    curl_easy_setopt(h.get(),CURLOPT_POSTFIELDSIZE,(long)body.size());
  }
  auto code=curl_easy_perform(h.get());long status=0;curl_easy_getinfo(h.get(),CURLINFO_RESPONSE_CODE,&status);
  if(sink.error)rethrow_exception(sink.error);
  insist(code==CURLE_OK,"local-transport-"+to_string(code));
  insist(status==200,"station-status-"+to_string(status));if(stream)stream->flush();return std::move(sink.buf);
}
static void confirm(J r){J data=get(r,"data");insist(countJ(data)==1&&s(json_object_array_get_idx(data,0),"id")==model,"unexpected-model");}
static void request(J x,J result,string path,bool counting=false,bool metrics=false,bool capacity=false){
  const bool loopback=regex_match(path,regex("^[1-9][0-9]{0,4}$"))&&stoi(path)<=65535;
  if(!loopback){
  insist(regex_match(path,regex("^/tmp/q4-[A-Za-z0-9]+/(model|[12])\\.sock$")),"unsafe-route");
  struct stat st{},d{};auto dir=path.substr(0,path.rfind('/'));
  insist(!lstat(dir.c_str(),&d)&&S_ISDIR(d.st_mode)&&d.st_uid==getuid()&&!(d.st_mode&0077)
          &&!lstat(path.c_str(),&st)&&S_ISSOCK(st.st_mode)&&st.st_uid==getuid(),"bad-socket");
  }
  auto role=s(x,"role"),eff=s(x,"effort");
  insist(allowed(role)&&s(x,"model")==model&&s(x,"source")=="synthetic-v1","blocked-route");
  insist(eff=="off"||eff=="high"||eff=="xhigh"||eff=="low","unknown-effort");
  J ignored=nullptr;
  bool use_qwen=json_object_object_get_ex(x,"sampling",&ignored);
  if(use_qwen)insist(!counting&&!metrics&&!capacity&&s(x,"sampling")=="qwen","unknown-sampling-recipe");
  if(capacity){
    insist(role=="probe","capacity-scope");
    auto check=decode(local(path,"models"));confirm(check.get());
    // Capacity is optional. Only the local, operator-selected client can
    // supply this hint. The controller does not enumerate hosts or devices.
    int64_t slots=1;
    try{
      auto props=decode(local(path,"props"));
      J n=get(props.get(),"total_slots");
      if(n&&json_object_is_type(n,json_type_int)){
        const auto reported=json_object_get_int64(n);
        if(reported>0&&reported<=2147483647LL)slots=reported;
      }
    }catch(const runtime_error&){ /* retain a serial queue */ }
    number(result,"slots",slots);
    prop(result,"model",model);prop(result,"role",role);return;
  }
  if(metrics){
    insist(role=="probe","metrics-scope");
    auto check=decode(local(path,"models"));confirm(check.get());
    auto raw=local(path,"metrics");
    const vector<pair<string,string>> fields={
      {"llamacpp:prompt_tokens_cached_total","cached"},
      {"llamacpp:prompt_tokens_total","total"},
      {"llamacpp:requests_processing","busy"},
      {"llamacpp:requests_deferred","queued"}};
    for(const auto& [label,name]:fields){
      const regex line("(^|\\n)"+label+"[ \\t]+([0-9]+)(\\.0+)?[ \\t\\r]*(\\n|$)");
      smatch x;
      if(regex_search(raw,x,line))number(result,name.c_str(),stoll(x[2].str()));
    }
    prop(result,"model",model);prop(result,"role",role);return;
  }
  if(counting){
    insist(role=="probe"&&!s(x,"user").empty(),"bad-token-count");
    auto check=decode(local(path,"models"));confirm(check.get());
    auto q=hold(json_object_new_object());prop(q.get(),"content",s(x,"user"));
    auto ans=decode(local(path,"tokenize",encode(q.get())));
    const auto len=countJ(get(ans.get(),"tokens"));insist(len>0,"invalid-token-count");
    number(result,"tokens",len);prop(result,"model",model);prop(result,"role",role);return;
  }
  // Gufo resolves an omitted max_tokens to available context.
  auto req=hold(json_object_new_object());J o=req.get();prop(o,"model",model);
  if(use_qwen){
    auto real=[&](const char* key,double value){json_object_object_add(o,key,json_object_new_double(value));};
    const bool thinking=eff!="off";
    real("temperature",thinking?1.0:0.7);
    real("top_p",thinking?0.95:0.80);
    number(o,"top_k",20);
    real("min_p",0.0);
    real("presence_penalty",thinking?0.0:1.5);
    real("repeat_penalty",1.0);
  }else{
    number(o,"temperature",0);number(o,"top_p",1);
  }
  boolean(o,"stream",true);
  auto opts=json_object_new_object();boolean(opts,"include_usage",true);json_object_object_add(o,"stream_options",opts);
  auto kw=json_object_new_object();boolean(kw,"enable_thinking",eff!="off");
  if(eff!="off"){prop(o,"reasoning_effort",eff);prop(kw,"reasoning_effort",eff);}
  json_object_object_add(o,"chat_template_kwargs",kw);
  J msgs=json_object_new_array();
  for(auto k:{"system","user"}){auto v=s(x,k);insist(!v.empty(),"invalid-request");
    auto item=json_object_new_object();prop(item,"role",k);prop(item,"content",v);json_object_array_add(msgs,item);}
  json_object_object_add(o,"messages",msgs);
  auto check=decode(local(path,"models"));confirm(check.get());
  Completion response;
  try{local(path,"chat/completions",encode(o),&response);}
  catch(const runtime_error& e){
    if(!response.looping)throw;
    prop(result,"finish","cycle");prop(result,"model",model);prop(result,"role",role);prop(result,"effort",eff);
    number(result,"chunks",response.frames);number(result,"ms",response.elapsed());
    return;
  }
  auto elapsed=response.elapsed();
  auto& answer=response.answer;
  auto& finish=response.finish;
  auto& thought=response.thought;
  const auto frames=response.frames,tok=response.tok,pref=response.pref;
  const bool done=response.done;
  number(result,"firstChunkMs",response.first);
  number(result,"chunks",frames);
  insist(done&&frames>0&&(finish=="length"||finish=="stop"),"partial-stream");
  insist(tok>0&&pref>=0,"unmetered-output");
  if(auto end=answer.rfind("</think>");end!=string::npos){thought+=end;answer=answer.substr(end+8);}
  if(answer.starts_with("<think>")){thought+=answer.size();answer.clear();}
  if(response.cached>=0&&response.cached<=pref)number(result,"cachedTokens",response.cached);
  prop(result,"text",answer);prop(result,"model",model);prop(result,"effort",eff);
  prop(result,"finish",finish);prop(result,"role",role);number(result,"ms",elapsed);number(result,"tokens",tok);number(result,"promptTokens",pref);boolean(result,"reasoningObserved",thought>0);
}

#include "loop.inc"
#include "delegate.inc"
int main(int argc,char** argv){
 try{
   insist(argc==2||argc==3,"usage");
   string raw((istreambuf_iterator<char>(cin)),istreambuf_iterator<char>());
   auto input=decode(raw),out=hold(json_object_new_object());
   if(string(argv[1])=="step"&&argc==2)agentloop(input.get(),out.get());
   else if(string(argv[1])=="assign"&&argc==2)assignments(input.get(),out.get());
   else if(string(argv[1])=="capacity"&&argc==3)request(input.get(),out.get(),argv[2],false,false,true);
   else if(string(argv[1])=="metrics"&&argc==3)request(input.get(),out.get(),argv[2],false,true);
   else if(string(argv[1])=="count"&&argc==3)request(input.get(),out.get(),argv[2],true);
   else if(string(argv[1])=="infer"&&argc==3)request(input.get(),out.get(),argv[2]);
   else throw runtime_error("invalid-mode");
   cout<<encode(out.get())<<"\n";
 }catch(const exception& e){cerr<<e.what()<<"\n";return 2;}return 0;
}
