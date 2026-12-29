#pragma once
#include "project.hpp"
namespace proof {
vector<string> catalog(const Environment&);
Project example(const Environment&,const string&);
Json demo(const Environment&);
struct Journal {
    const Environment& env;
    fs::path directory;
    string name,head="root";
    i64 seq=0,pending=0;
    Json previous;
    explicit Journal(const Environment&,fs::path,string name="progress.sqlite");
    void save(const Json&);
    Json frame(i64)const;
    Json status()const;
    Json effect(const string& kind,const string& id,const Json& intent,const string& decision="",const Json& proof=nullptr);
private:
    Json invoke(const string& op,const Json& input=nullptr,string parameter="")const;
    void update(const Json&);
};
struct Inference {
    std::function<Json(const Json&)> ask;
    std::function<i64(const string&)> count;
    size_t slots=1;
};
Inference local_client(const Environment&,const string& route,bool team);
struct Options {
    string pin,arm="full",effort="high";
    bool team=false,guided=true,forecast=true,force_compact=false,worker=false,assure=false,review_tools=true;
    size_t parallelism=1;
    std::function<bool()> can_start=[](){return !interrupted.load();};
    std::function<void(const Json&)> on_event=[](const Json&){};
};
struct Part {string key,body;int priority=0;};
struct Question {Json request,receipt;};
Question pack(const Environment&,const Inference&,Json& state,const string& system,const string& role,
              const string& base,const vector<Part>& parts,const string& tail,bool force);
Json stats(const Json& state);
Json state_gate(const Environment&,const Json& state,const Json& extra=obj());
struct DataFrame {Json value,receipt;};
optional<DataFrame> data_frame(const string& mode,string_view raw);
i64 frame_count(const Json& state);
optional<Json> structural_draft(string_view source);
Json stimuli(const Project&,const Json& files,const Json& checks=Json());
void verify_forecast(const Project&,const Json& state);
void verify_inquiries(const Json& state);
void verify_inquiry_call(const Json& state,const Json& tick,const Json& reply);
Json inquiry_receipts(const Json& state);
Json obligations(const Brief&);
void verify_coverage(const Project&,const Json& state);
bool grounded(const Brief&,const Json& citation);
Json isolation_plan(const Brief&,const Json& files);
Json isolation_edit(const Brief&,const Json& files,const Json& descriptor);
void record(Json& state,const string& kind,const string& message);
Json initial(const Project&,const Options&);
Json play(const Environment&,const Project&,const fs::path&,const Options&,const Inference&);
Json grade(const Environment&,const Project&,const fs::path&,const Options&,bool persist=true);
Json delivery(const Environment&,const Project&,const fs::path&,const Options&);
Json frozen_files(const Environment&,const Project&,const fs::path&,const Options&);
Json brief_run(const Environment&,const Project&,const fs::path&,const Options&,const Inference&);
Json brief_verify(const Environment&,const Project&,const fs::path&,const Options&,const Project&);
Json brief_status(const Environment&,const Project&,const fs::path&,const Options&);
struct Turn {
    const Environment& env;
    const Project& project;
    const fs::path& directory;
    const Options& options;
    const Inference& client;
    Journal& log;
    Json& state;
    void save();
    void test();
    void observe();
    bool investigate()const;
    bool handoff();
    bool begin_isolation();
    void isolate();
    string branch_mode()const;
    string branch_action(const Json&,const string&);
    void branch_finish(const string&,bool);
    void branch_prompt(const string&,string&,vector<Part>&,string&)const;
    void close_handoff(const string& mode,bool invalid);
    string strategy_prompt()const;
    string issue()const;
    string revisions()const;
    string restore(const Json&);
    Json changes(const Json& edits,const Json& source)const;
    string commit(Json files,bool run,const string& description);
    string experiment(const Json&);
    string pending_trial()const;
    optional<string> salvage(string_view raw);
    string calculate(const Json&);
    string compute(const Json&);
    string apply(const Json&,const string& mode);
    Question question(const string& mode);
    void prepare_forecast();
    string resolve_forecast(const Json&);
    void assess_review(const Json&);
    string inquire(const Json&);
    void inquiry_prompt(string&,vector<Part>&,string&)const;
    string assess_coverage(const Json&);
    optional<string> delegate(const Json&);
    void tick(const string& mode);
};
Json check_batches(const Environment&,const Project&,const fs::path&,const Json&);
string display_excerpt(const string& source,size_t start,size_t limit=12000);
} // namespace proof
