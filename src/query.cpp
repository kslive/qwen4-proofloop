// Proofloop scratch interpreter. The only input is a host-selected file snapshot.
// This executable never opens a journal or a project directory.
#include <sqlite3.h>
#include <json-c/json.h>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <sys/resource.h>

namespace {
using namespace std;
using JSON = unique_ptr<json_object, decltype(&json_object_put)>;
using DB = unique_ptr<sqlite3, decltype(&sqlite3_close)>;
using Statement = unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;
using Clock = chrono::steady_clock;
void need(bool x,const char* why){if(!x)throw runtime_error(why);}
json_object *field(json_object *v,const char *k,json_type kind){
 json_object *p=nullptr;
 need(json_object_object_get_ex(v,k,&p)&&json_object_is_type(p,kind),"input shape");
 return p;
}
string text(json_object* v){
 int n=json_object_get_string_len(v);
 auto s=json_object_get_string(v);
 need(s&&n>=0&&!memchr(s,0,n),"invalid text");
 return string(s,n);
}
void execute(sqlite3 *db,const char* trusted){
 need(sqlite3_exec(db,trusted,nullptr,nullptr,nullptr)==SQLITE_OK,"scratch setup");
}
// SQLite can report COUNT(*) on a transient WITH result as a read of
// an empty column with no schema. Names alone cannot distinguish this
// from a real table. Limit that case to unqualified top-level CTEs,
// excluding all database objects and registered table modules up front.
struct QueryScope {
 vector<string> tables;
 bool has(const char* key)const noexcept{
  for(const auto& item:tables)if(!sqlite3_stricmp(item.c_str(),key))return true;
  return false;
 }
 static bool ident(char c){
  return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||(c>='0'&&c<='9');
 }
 static vector<string> declared(const string& sql){
  size_t i=0;
  auto space=[&](){while(i<sql.size()&&strchr(" \t\r\n\f",sql[i]))++i;};
  auto word=[&](const char* key){
   space();size_t n=strlen(key);
   if(i+n>sql.size()||sqlite3_strnicmp(sql.data()+i,key,int(n))||
       (i+n<sql.size()&&ident(sql[i+n])))return false;
   i+=n;return true;
  };
  auto group=[&](){
   space();
   if(i==sql.size()||sql[i]!='(')return false;
   int depth=0;
   while(i<sql.size()){
    char c=sql[i++];
    if(c=='(')++depth;
    else if(c==')'){if(--depth==0)return true;}
    else if(c=='\''||c=='"'||c=='['||c=='`'){
     auto end=c=='['?']':c;
     for(;;){
      auto z=sql.find(end,i);if(z==string::npos)return false;
      i=z+1;
      if(c=='['||i==sql.size()||sql[i]!=end)break;
      ++i;
     }
    }else if(i<sql.size()&&((c=='-'&&sql[i]=='-')||(c=='/'&&sql[i]=='*')))return false;
   }
   return false;
  };
  vector<string> names;
  if(!word("WITH"))return names;
  word("RECURSIVE");
  do{
   space();auto start=i;
   while(i<sql.size()&&ident(sql[i]))++i;
   if(start==i||i-start>128||names.size()>=256)return names;
   auto key=sql.substr(start,i-start);space();
   if(i<sql.size()&&sql[i]=='('&&!group())return names;
   if(!word("AS"))return names;
   if(word("NOT")){if(!word("MATERIALIZED"))return names;}
   else word("MATERIALIZED");
   if(!group())return names;
   names.push_back(std::move(key));
   space();
  }while(i<sql.size()&&sql[i++]==',');
  return names;
 }
 QueryScope(sqlite3* db,const string& sql){
  auto candidates=declared(sql);
  if(candidates.empty())return;
  // This is a fixed host query executed before the authorization callback.
  // Leave the exception disabled on builds without module introspection.
  sqlite3_stmt* p=nullptr;
  int rc=sqlite3_prepare_v2(db,"PRAGMA module_list",-1,&p,nullptr);
  Statement list(p,sqlite3_finalize);
  if(rc!=SQLITE_OK||!p)return;
  QueryScope modules;
  while((rc=sqlite3_step(p))==SQLITE_ROW){
   const auto* key=sqlite3_column_text(p,0);
   if(!key)return;
   modules.tables.emplace_back(reinterpret_cast<const char*>(key));
  }
  if(rc!=SQLITE_DONE||!modules.has("json_each")||!modules.has("json_tree"))return;
  for(const auto& candidate:candidates){
   const auto* key=candidate.c_str();
   if(!sqlite3_strnicmp(key,"sqlite_",7)||!sqlite3_strnicmp(key,"pragma_",7)||modules.has(key))continue;
   if(sqlite3_table_column_metadata(db,nullptr,key,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr)==SQLITE_ERROR)
    tables.push_back(candidate);
  }
 }
 QueryScope()=default;
};
int allow(void* context,int code,const char* name,const char* value,const char* schema,const char*){
 switch(code){
  case SQLITE_SELECT:
  case SQLITE_RECURSIVE: return SQLITE_OK;
  case SQLITE_READ:
   if(name&&(!sqlite3_stricmp(name,"files")||!sqlite3_stricmp(name,"json_each")||!sqlite3_stricmp(name,"json_tree")))return SQLITE_OK;
   if(!schema&&value&&!*value&&name&&*name&&context&&
      static_cast<const QueryScope*>(context)->has(name))return SQLITE_OK;
   break;
  case SQLITE_FUNCTION:{
   static const char *const allowed[]={
    "abs","avg","char","coalesce","count","dense_rank","first_value","glob","group_concat","hex",
    "ifnull","iif","instr","lag","last_value","lead","length","like","lower",
    "ltrim","max","min","nth_value","ntile","nullif","printf","rank","replace","round",
    "row_number","rtrim","substr","substring","sum","total","trim","typeof","unicode","upper",
    "json","json_array","json_array_length","json_extract","json_group_array","json_group_object",
    "json_insert","json_object","json_patch","json_quote","json_remove","json_replace","json_set",
    "json_type","json_valid","->","->>"
   };
   if(value)for(auto f:allowed)if(!sqlite3_stricmp(value,f))return SQLITE_OK;
   break;
  }
 }
 return SQLITE_DENY;
}
int interrupt(void *arg) noexcept{return Clock::now()>=*static_cast<Clock::time_point*>(arg);}
void dbError(sqlite3* db){
 const auto code=sqlite3_errcode(db);
 if(code==SQLITE_AUTH)throw runtime_error("query denied by file and function policy");
 if(code==SQLITE_INTERRUPT)throw runtime_error("query interrupted. Reduce the join or filter rows first");
 if(code==SQLITE_NOMEM||code==SQLITE_TOOBIG)throw runtime_error("intermediate value too large");
 // Diagnostics may contain untrusted text copied from the statement. Keep
 // the class and byte position so a retry has a direction without echoing it.
 const string message(sqlite3_errmsg(db));
 string reason="invalid statement";
 if(message.find("nested too deep")!=string::npos||message.find("too large")!=string::npos)
    reason="nested too deep. Split the computation or materialize an intermediate CTE";
 else for(const char* item:{"no such column","wrong number of arguments","ambiguous column name",
       "malformed JSON","JSON path error","no such function","no such table","not authorized",
       "misuse of","syntax error","incomplete input","circular reference","must have the same number",
       "too many columns","parser stack overflow","integer overflow","no such collation sequence",
       "aggregate functions are not allowed","unrecognized token","json_object requires"}){
    if(message.find(item)!=string::npos){reason=item;break;}
 }
 const int offset=sqlite3_error_offset(db);
 throw runtime_error("SQL "+reason+(offset<0?"":" at UTF-8 byte "+to_string(offset)));
}
Statement compile(sqlite3 *db,const string& sql){
 const char* tail=nullptr;
 sqlite3_stmt* p=nullptr;
 const int result=sqlite3_prepare_v3(db,sql.c_str(),int(sql.size()),0,&p,&tail);
 Statement stmt(p,sqlite3_finalize);
 if(result!=SQLITE_OK)dbError(db);
 need(p&&tail&&strspn(tail," \r\n\t")==strlen(tail),"exactly one SELECT expected");
 need(sqlite3_stmt_readonly(p)&&sqlite3_bind_parameter_count(p)==0&&!sqlite3_stmt_isexplain(p),"read-only SELECT without parameters expected");
 return stmt;
}
json_object *cell(sqlite3_stmt *stmt,int i,size_t& bytes){
 switch(sqlite3_column_type(stmt,i)){
  case SQLITE_NULL:return nullptr;
  case SQLITE_INTEGER:{
   auto v=sqlite3_column_int64(stmt,i);
   need(v>=-9007199254740991LL&&v<=9007199254740991LL,"cast large integers to text");
   bytes+=24;return json_object_new_int64(v);
  }
  case SQLITE_FLOAT:{
   double d=sqlite3_column_double(stmt,i);
   need(isfinite(d),"non-finite result");
   bytes+=24;return json_object_new_double(d);
  }
  case SQLITE_TEXT:{
   auto p=reinterpret_cast<const char*>(sqlite3_column_text(stmt,i));
   int n=sqlite3_column_bytes(stmt,i);
   need(p&&n>=0&&!memchr(p,0,n),"invalid result text");
   bytes+=size_t(n)+2;
   return json_object_new_string_len(p,n);
  }
  default:throw runtime_error("binary result");
 }
}
void run(){
 const rlimit cpu{12,14};
 need(setrlimit(RLIMIT_CPU,&cpu)==0,"cpu guard");
 const rlimit core{0,0};
 need(setrlimit(RLIMIT_CORE,&core)==0,"core guard");
 constexpr size_t MiB=1024u*1024u;
 string input;
 char buf[16384];
 while(cin.read(buf,sizeof buf)||cin.gcount()){
  need(input.size()+size_t(cin.gcount())<=64*MiB,"input too large");
  input.append(buf,size_t(cin.gcount()));
 }
 unique_ptr<json_tokener,decltype(&json_tokener_free)> lexer(json_tokener_new(),json_tokener_free);
 need(bool(lexer),"lexer");
 json_tokener_set_flags(lexer.get(),JSON_TOKENER_STRICT|JSON_TOKENER_VALIDATE_UTF8);
 JSON arg(json_tokener_parse_ex(lexer.get(),input.c_str(),int(input.size()+1)),json_object_put);
 need(arg&&json_tokener_get_error(lexer.get())==json_tokener_success&&json_object_is_type(arg.get(),json_type_object),"invalid request");
 auto docs=field(arg.get(),"files",json_type_array);
 auto sql=text(field(arg.get(),"sql",json_type_string));
 need(!sql.empty()&&sql.size()<=MiB,"query size");
 QueryScope scope;
 sqlite3 *raw=nullptr;
 int rc=sqlite3_open_v2(":memory:",&raw,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_MEMORY|SQLITE_OPEN_PRIVATECACHE,nullptr);
 DB db(raw,sqlite3_close);
 need(rc==SQLITE_OK,"scratch database");
 sqlite3_hard_heap_limit64(192*MiB);
 sqlite3_limit(raw,SQLITE_LIMIT_ATTACHED,0);
 sqlite3_limit(raw,SQLITE_LIMIT_LENGTH,32*MiB);
 sqlite3_limit(raw,SQLITE_LIMIT_SQL_LENGTH,MiB);
 sqlite3_limit(raw,SQLITE_LIMIT_COLUMN,128);
 // Valid, shared CTEs can expand well beyond their apparent nesting.
 // Retain a finite bound alongside CPU, heap, output and opcode guards.
 sqlite3_limit(raw,SQLITE_LIMIT_EXPR_DEPTH,200);
 sqlite3_limit(raw,SQLITE_LIMIT_COMPOUND_SELECT,32);
 sqlite3_limit(raw,SQLITE_LIMIT_LIKE_PATTERN_LENGTH,1024);
 sqlite3_limit(raw,SQLITE_LIMIT_VARIABLE_NUMBER,32);
 sqlite3_limit(raw,SQLITE_LIMIT_VDBE_OP,250000);
 sqlite3_limit(raw,SQLITE_LIMIT_WORKER_THREADS,0);
 for(const auto &[op,value]:{pair{SQLITE_DBCONFIG_DEFENSIVE,1},pair{SQLITE_DBCONFIG_TRUSTED_SCHEMA,0},
     pair{SQLITE_DBCONFIG_DQS_DML,0},pair{SQLITE_DBCONFIG_DQS_DDL,0},pair{SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION,0}}){
  int state=-1;
  need(sqlite3_db_config(raw,op,value,&state)==SQLITE_OK&&state==value,"database controls unavailable");
 }
 execute(raw,"PRAGMA temp_store=MEMORY; CREATE TABLE files(path TEXT PRIMARY KEY NOT NULL, content TEXT NOT NULL, writable INTEGER NOT NULL);");
 {
  sqlite3_stmt *ins=nullptr;
  need(sqlite3_prepare_v2(raw,"INSERT INTO files VALUES (?,?,?)",-1,&ins,nullptr)==SQLITE_OK,"setup insert");
  Statement stmt(ins,sqlite3_finalize);
  for(size_t i=0;i<json_object_array_length(docs);i++){
   auto row=json_object_array_get_idx(docs,i);
   auto key=text(field(row,"path",json_type_string));
   auto data=text(field(row,"content",json_type_string));
   int flag=json_object_get_boolean(field(row,"writable",json_type_boolean));
   need(!key.empty()&&sqlite3_bind_text(ins,1,key.c_str(),int(key.size()),SQLITE_TRANSIENT)==SQLITE_OK&&
     sqlite3_bind_text(ins,2,data.c_str(),int(data.size()),SQLITE_TRANSIENT)==SQLITE_OK&&
     sqlite3_bind_int(ins,3,flag)==SQLITE_OK&&sqlite3_step(ins)==SQLITE_DONE&&sqlite3_reset(ins)==SQLITE_OK,"bad document");
  }
 }
 // Connect the two built-in, eponymous JSON tables before restricting compilation.
 execute(raw,"SELECT key,value FROM json_each('[]'); SELECT key,value FROM json_tree('{}'); PRAGMA query_only=ON;");
 auto end=Clock::now()+chrono::seconds(8);
 sqlite3_progress_handler(raw,4000,interrupt,&end);
 scope=QueryScope(raw,sql);
 need(sqlite3_set_authorizer(raw,allow,&scope)==SQLITE_OK,"authorizer unavailable");
 auto q=compile(raw,sql);
 const int cols=sqlite3_column_count(q.get());
 need(cols>0,"empty projection");
 JSON rows(json_object_new_array(),json_object_put),keys(json_object_new_array(),json_object_put);
 size_t bytes=0,cells=0;
 for(int i=0;i<cols;i++){
  const char* name=sqlite3_column_name(q.get(),i);
  need(name,"column label unavailable");
  // A computed predicate can have a long generated label. Preserve it exactly.
  bytes+=strlen(name);
  need(bytes<=24*MiB,"result too large, give expressions concise labels");
  json_object_array_add(keys.get(),json_object_new_string(name));
 }
 while((rc=sqlite3_step(q.get()))==SQLITE_ROW){
  cells+=size_t(cols);
  need(cells<=200000,"too many cells, use aggregation or LIMIT");
  JSON row(json_object_new_array(),json_object_put);
  for(int i=0;i<cols;i++){
   json_object_array_add(row.get(),cell(q.get(),i,bytes));
   need(bytes<=24*MiB,"result too large, filter or aggregate");
  }
  json_object_array_add(rows.get(),row.release());
 }
 if(rc!=SQLITE_DONE)dbError(raw);
 JSON result(json_object_new_object(),json_object_put);
 json_object_object_add(result.get(),"columns",keys.release());
 json_object_object_add(result.get(),"rows",rows.release());
 cout<<json_object_to_json_string_ext(result.get(),JSON_C_TO_STRING_PLAIN)<<'\n';
}
}
int main(){
 try{run();return 0;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
