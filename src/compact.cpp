// Proofloop • deterministic context selection. The original bytes live in the
// controller's journal. The language model has no authority over pinned data.
#include <json-c/json.h>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
using J=json_object*;
static void check(bool b,const char* why){if(!b)throw runtime_error(why);}
static J get(J x,const char* key){J v=nullptr;return x&&json_object_object_get_ex(x,key,&v)?v:nullptr;}
static string field(J x,const char* key) {
    auto v=get(x,key);check(v&&json_object_is_type(v,json_type_string),"expected-string");
    return {json_object_get_string(v),size_t(json_object_get_string_len(v))};
}
static int64_t integer(J o,const char* k) {
    auto a=get(o,k);
    check(a&&json_object_is_type(a,json_type_int),"expected-int");
    auto n=json_object_get_int64(a);
    check(n>=0&&n<=INT32_MAX,"bad-size");
    return n;
}
struct Piece {
    string id;
    int64_t priority,cost;
    int index;
};
int main(){
 try{
    string raw(istreambuf_iterator<char>(cin),{});
    check(raw.size()<INT32_MAX,"input-size");
    auto t=unique_ptr<json_tokener,decltype(&json_tokener_free)>(json_tokener_new_ex(24),json_tokener_free);
    check(bool(t),"oom");
    json_tokener_set_flags(t.get(),JSON_TOKENER_STRICT|JSON_TOKENER_VALIDATE_UTF8);
    auto doc=unique_ptr<json_object,decltype(&json_object_put)>(json_tokener_parse_ex(t.get(),raw.data(),int(raw.size())),json_object_put);
    check(doc&&json_tokener_get_error(t.get())==json_tokener_success,"invalid-envelope");
    J root=doc.get(),sections=get(root,"parts");
    check(sections&&json_object_is_type(sections,json_type_array),"missing-parts");
    int64_t window=integer(root,"window"), reserve=integer(root,"reserve");
    check(window>=4096&&reserve>=256&&reserve<window/2,"window-reserve");
    int64_t threshold=window-reserve, pinned=integer(root,"pinned");
    check(pinned>0&&pinned<=threshold,"pinned-overflow");
    int64_t total=pinned;
    set<string> ids;
    vector<Piece> items;
    for(size_t i=0;i<json_object_array_length(sections);++i){
        J j=json_object_array_get_idx(sections,i);
        string name=field(j,"id");
        check(!name.empty()&&name.size()<=128&&name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")==string::npos
                &&ids.insert(name).second,"duplicate-or-invalid-id");
        auto cost=integer(j,"cost"), priority=integer(j,"priority");
        check(cost>0,"invalid-estimate");
        total+=cost;
        items.push_back({name,priority,cost,int(i)});
    }
    bool manual=get(root,"force")&&json_object_is_type(get(root,"force"),json_type_boolean)&&json_object_get_boolean(get(root,"force"));
    bool compact=manual||total>threshold;
    // Hysteresis leaves room for the next turn. No answer or step limit.
    int64_t target=compact?max(pinned,window*55/100):threshold;
    target=min(target,threshold);
    vector<bool> keep(items.size(),false);
    auto order=items;
    stable_sort(order.begin(),order.end(),[](auto const& a,auto const& b){
        return a.priority==b.priority?a.index>b.index:a.priority>b.priority;
    });
    int64_t used=pinned;
    for(const auto& item:order){
        if(used+item.cost<=target){keep[item.index]=true;used+=item.cost;}
    }
    auto output=unique_ptr<json_object,decltype(&json_object_put)>(json_object_new_object(),json_object_put);
    auto out=output.get();
    J live=json_object_new_array(),archived=json_object_new_array();
    json_object_object_add(out,"live",live);json_object_object_add(out,"archived",archived);
    for(const auto& p:items)json_object_array_add(keep[p.index]?live:archived,json_object_new_string(p.id.c_str()));
    json_object_object_add(out,"before",json_object_new_int64(total));
    json_object_object_add(out,"after",json_object_new_int64(used));
    json_object_object_add(out,"threshold",json_object_new_int64(threshold));
    json_object_object_add(out,"compacted",json_object_new_boolean(compact));
    cout<<json_object_to_json_string_ext(out,JSON_C_TO_STRING_PLAIN)<<'\n';
 }catch(const exception& e){cerr<<e.what()<<'\n';return 2;}
}
