#pragma once
#include "base.hpp"

namespace proof {
// These are the only project fields available to the prompt builder.
struct Brief {
    string id,stack,request,update,contract;
    Json inputs=obj(),files=obj(),outputs=obj();
    Json metadata()const;
    string identity()const;
    void accept(const string& path,string_view value)const;
    void validate(const Json& candidate)const;
};
struct Expectation {
    Json stimulus,expected;
    string group;
};
struct Checkpoint {
    Json stimulus;
    string path,at;
};
struct Project {
    Brief brief;
    string spec,origin,kind;
    Json visible=arr(),hidden=arr(),required=arr(),final_checks=arr(),reference=obj();
    bool regression=false,model_checks=false;
    std::function<void()> unchanged=[](){};
    // The host supplies verifiers. No generated action can install one.
    std::function<Json(const Json&,bool)> checker;
    std::function<vector<Expectation>(const Json&)> predictions;
    vector<Checkpoint> probes;
    bool code()const {return brief.stack!="artifact";}
    bool forecastable()const {return bool(predictions)||!probes.empty();}
    void define_probes(const Json&);
    Json observe_probes(const Environment&,const Json& files)const;
    vector<Expectation> claims(const Json& files,const Json& visible_results)const;
    void seal(const Environment&);
    Json evaluate(const Environment&,const Json& files,bool audit=false)const;
    Json probe(const Environment&,const Json& files,const Json& inputs)const;
    Json inspect()const;
};
void safe_path(const string& path);
void input_shape(const string& stack,const Json& v);
void check_cpp(const string& name,string_view content);
void validate_source(const string& stack,const string& name,string_view content);
string frame_inputs(const Json& values);
Json unpack_results(string_view bytes);
Json run_cases(const Environment&,const string& stack,const Json& files,const Json& inputs);
Json select(const Environment&,const Brief&,const Json& files,const string& sql);
string witness_kind(const Json& before,const Json& after,const Json& proposed);
string witness_hint(const string& kind);
string audit_witness(bool in_domain,const Json& claim,const Json& independent,const Json& before,const Json& after);
Json contrast_runs(const Json& inputs,const Json& before,const Json& after);
Json trace_batch(const string& stack,const Json& req);
Json summarize_trace(const Json& plan,const Json& original,const Json& candidate);
Json trace_changes(const Environment& env,const Project& project,const Json& files,const Json& req);
Json compare_case(const Json& want,const Json& got);
Json open_receipt(const string& spec,const Json& files,const Json& checks,bool final);
Json score_documents(const string& id,const Json& docs,const Json& files,const Json& reference,const Json& names,bool final);
bool valid_sample(const string& validator,const Json& sample);
Project load_project(const Environment&,const fs::path& directory,bool brief=false);
Project load_fixture(const Environment&,const string& id);
Project compile_assessment(const Environment&,const Project& brief,const Json& proposal);
void export_files(const fs::path&,const Brief&,const Json& files);
void verify_export(const fs::path&,const Brief&,const Json& files);
} // namespace proof
