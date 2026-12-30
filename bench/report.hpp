// All headline figures must come from checked attempt rows.
#pragma once
#include "plates.hpp"
#include <tuple>
namespace report {
inline const string name="Qwen4 35B A3B";
inline Json select_rows(const Json& rows,string_view key,const string& wanted){
    Json list=arr();
    for(const auto& row:rows)if(text(row,key)==wanted)list.push_back(row);
    return list;
}
inline i64 integer(const Json& v,string_view key){
    auto n=num(v,key,-1);require(n>=0&&n<=9007199254740991LL,"invalid-number-"+string(key));return n;
}
inline bool boolean(const Json& v,string_view key){
    require(field(v,key).is_boolean(),"invalid-boolean-"+string(key));return flag(v,key);
}
inline i64 sum(const Json& rows,string_view key){
    i64 n=0;
    for(const auto& row:rows){
        i64 value=field(row,key).is_boolean()?boolean(row,key):integer(row,key);
        require(value<=INT64_MAX-n,"invalid-sum");
        n+=value;
    }
    return n;
}
inline string fraction(i64 n,i64 total){return total?number(n)+" / "+number(total):"—";}
inline string ratio(i64 a,i64 b){return number(a)+"/"+number(b);}
inline string verdict(bool ok){return ok?"Pass":"Fail";}
inline string link(const string& id){return "["+id+"](../fixtures/"+id+".json)";}
inline string table(const vector<string>& cells){
    string row="|";
    for(auto& c:cells){require(c.find_first_of("|\n")==string::npos,"bad-cell");row+=" "+c+" |";}
    return row+"\n";
}
inline const Json& one(const Json& rows,string_view k,const string& v){
    const Json* item=nullptr;
    for(auto& row:rows)if(text(row,k)==v){require(!item,"duplicate-row-"+v);item=&row;}
    require(item,"missing-row-"+v);return *item;
}
struct Report {
    std::map<string,string> files;
    string front;
    void save(const string& path,string value){
        require(!files.contains(path),"duplicate-report-path");
        files[path]=trim(value)+"\n";
    }
    void timing(const Json&);
    void paired(const Json&);
    void fields(const Json&);
    void pilots(const Json&);
    void prediction(const Json&);
    string traces(const Json&);
    void continuations(const Json&);
    void kernels(const Json&);
    void autonomy(const Json&);
    void comparisons(const Json&,const Json&);
    void archive(const Json&);
    void run(bool check);
};
} // namespace report
