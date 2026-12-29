// Proofloop. Private host primitives. Model responses never set command lines, routes or host paths.
#pragma once

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace proof {
namespace fs = std::filesystem;
using std::string;
using std::string_view;
using std::vector;
using std::set;
using std::map;
using std::optional;
using Json = nlohmann::ordered_json;
using Tick = std::chrono::steady_clock;
using i64 = std::int64_t;
inline constexpr string_view model = "qwen4-local";
inline constexpr i64 window = 1048576;
inline constexpr size_t MiB = 1024*1024;
inline const Json nil = nullptr;
inline Json obj() { return Json::object(); }
inline Json arr() { return Json::array(); }
using Fields = std::initializer_list<string_view>;
struct Error : std::runtime_error { using runtime_error::runtime_error; };
inline void require(bool ok, const string& msg) { if (!ok) throw Error(msg); }
inline const Json& field(const Json& j, string_view k) {
    auto it=j.find(string(k));
    return it==j.end()?nil:*it;
}
inline bool has(const Json& j, string_view k) { return j.contains(string(k)); }
inline bool flag(const Json& j,string_view k) {
    const auto& v=field(j,k);
    return v.is_boolean() && v.get<bool>();
}
inline i64 num(const Json& j,string_view k,i64 fallback=0) {
    const auto& v=field(j,k);
    return v.is_number_integer()?v.get<i64>():fallback;
}
inline const string& str(const Json& v) {
    static const string empty{};
    return v.is_string()?v.get_ref<const string&>():empty;
}
inline const string& text(const Json& j,string_view k) { return str(field(j,k)); }
inline string trim(string_view v) {
    size_t i=v.find_first_not_of(" \n\t\r");
    return i==string_view::npos?string():string(v.substr(i,v.find_last_not_of(" \n\t\r")-i+1));
}
inline bool nonempty(const Json& j) { return j.is_string()&&!trim(str(j)).empty(); }
inline bool string_key(string_view v) { return v.size()==64&&v.find_first_not_of("0123456789abcdef")==string_view::npos; }
inline bool word(string_view v) {
    return !v.empty()&&v.size()<=128&&v.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==string_view::npos;
}
inline bool only(const Json& v, Fields keys) {
    if(!v.is_object())return false;
    for(auto it=v.begin();it!=v.end();++it)if(std::find(keys.begin(),keys.end(),it.key())==keys.end())return false;
    return true;
}
inline bool exactly(const Json& v, Fields keys){return v.size()==keys.size()&&only(v,keys);}
inline Json pick(const Json& v, Fields keys){
    Json r=obj();
    for(auto k:keys)if(has(v,k))r[string(k)]=field(v,k);
    return r;
}
inline vector<string> keys(const Json& v){
    vector<string> out;
    for(auto it=v.begin();it!=v.end();++it)out.push_back(it.key());
    return out;
}
inline bool contains(const Json& a,const Json& v){return a.is_array()&&std::find(a.begin(),a.end(),v)!=a.end();}
inline bool unique_push(Json& a,const Json& v){
    if(contains(a,v))return false;
    a.push_back(v);
    return true;
}
inline i64 elapsed(Tick::time_point t){return std::chrono::duration_cast<std::chrono::milliseconds>(Tick::now()-t).count();}
inline i64 now(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();}
string clip(string_view s,size_t limit);
string json_quote(string_view s);
bool same(const Json&,const Json&);
Json parse(string_view s,const string& reason="invalid-json");
Json action(string_view s);
string sha(string_view bytes);
inline string fingerprint(const Json& j){return sha(j.dump());}
string random_id();
string read_file(const fs::path& path,size_t limit=256*MiB);
inline Json read_json(const fs::path& p){return parse(read_file(p),"invalid-record");}
void ensure_dir(const fs::path& path);
void private_dir(const fs::path& path);
void durable(const fs::path& path, string_view bytes, bool replace=true);
inline void write_json(const fs::path& p,const Json& j){durable(p,j.dump()+"\n");}
void bind_file(const fs::path& path,const Json& j);
bool present(const fs::path& p);
struct Lease {
    int fd=-1;
    explicit Lease(const fs::path&);
    ~Lease();
    Lease(const Lease&)=delete;
    Lease& operator=(const Lease&)=delete;
};
struct Response {
    int status=-1;
    string out,err;
    bool ok() const {return status==0;}
};
struct Environment {
    fs::path root,bin;
    string build;
    bool calculator=false,compute=false,compute_json=false;
    static Environment locate(const fs::path&, const fs::path&);
    fs::path run(const string& trial,const string& id) const;
    Json tool(const string& name,vector<string> args,const Json& data) const;
};
Response execute(const fs::path& binary,vector<string> args,string_view input,
                 int timeout_ms=0,size_t max_bytes=256*MiB,vector<string> env={});
void emit(const Json&);
string clean_message(string v,size_t limit=128);
extern std::atomic_bool interrupted;
} // namespace proof
