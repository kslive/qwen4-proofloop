// Compile this driver against either Proofloop checkout. See CALIBRATION.md.
// Only use the generated fixtures. All actions run locally with inference disabled.
#include "script.hpp"

using namespace proof;

namespace {
void measure(test::Suite& suite, const Project& project) {
    auto state = initial(project, suite.opts);
    Inference offline;
    Journal journal(suite.env, suite.dir);
    Turn turn{suite.env, project, suite.dir, suite.opts, offline, journal, state};
    const auto& id = project.brief.id;
    require(id == "calibration" || id == "pocket" || id == "columns" || id == "mosaic",
            "expected-generated-project");

    // Replay the same sequence on the two sizes of the calibration project.
    // These are scripted requests. There is no model-generated plan or edit.
    if (id == "calibration" || id == "pocket") {
        auto step = [&](const Json& op, const string& mode, const string& tag) {
            if (!op.empty()) {
                auto msg = turn.apply(op, "work");
                state["calls"] = num(state, "calls") + 1;
                record(state, "work", msg);
            }
            auto q = turn.question(mode);
            const auto& user = str(q.request.at("user"));
            std::cout << Json{{"test", id}, {"mode", tag}, {"bytes", user.size()},
                {"hash", fingerprint(q.request)}, {"user", sha(user)},
                {"system", sha(text(q.request, "system"))}}.dump() << '\n';
        };
        step(obj(), "explore", "initial");
        state["updated"] = true;
        step(test::read, "design", "planning");
        turn.apply(test::plan, "design");
        step(obj(), "work", "all");
        step(Json{{"read", Json::array({"src/main.mjs"})}}, "work", "specific");
        step(Json{{"find", "function convert"}}, "work", "lookup");
        step(Json{{"read", Json::array({"src/main.mjs", "src/summary.mjs", "src/meter.mjs"})}},
             "work", "three");
        step(obj(), "review", "review");
    }

    // Start independently for each file and operation. Compare delivered
    // text with the original file, including the first 480 bytes for pages.
    state = initial(project, suite.opts);
    state["updated"] = true;
    turn.apply(test::plan, "design");
    const auto start = state;
    const auto& files = project.brief.files;
    const auto names = keys(files);
    require(names.size() == 11, "expected-eleven-files");
    auto full = [&](const string& user, const string& name) {
        return user.find(str(files.at(name))) != string::npos;
    };
    for (size_t i = 0; i < names.size(); ++i) {
        const auto& file = names[i];
        const auto& other = names[(i + 1) % names.size()];
        const auto& body = str(files.at(file));
        require(body.size() > 4, "expected-nonempty-file");
        for (const string mode : {"read", "pair", "carry", "page", "history", "all", "review"}) {
            state = start;
            auto apply = [&](const Json& op) {
                state["calls"] = num(state, "calls") + 1;
                record(state, "work", turn.apply(op, "work"));
            };
            if (mode == "all") apply(test::read);
            else if (mode == "pair") apply(Json{{"read", Json::array({other, file})}});
            else if (mode == "history") apply(Json{{"read", Json::array({file})},
                {"history", Json{{"find", "absent-drawing"}}}});
            else if (mode == "page") apply(Json{{"page", {{"path", file}, {"start", 0}}}});
            else {
                if (mode == "carry") apply(Json{{"read", Json::array({other})}});
                apply(Json{{"read", Json::array({file})}});
            }
            const auto snapshot = state;
            auto q = turn.question(mode == "review" ? "review" : "work");
            require(state == snapshot && state.at("files") == files, "unexpected-state-change");
            const auto& user = str(q.request.at("user"));
            std::cout << Json{{"task", id}, {"mode", mode}, {"k", i}, {"bytes", user.size()},
                {"hash", fingerprint(q.request)}, {"user", sha(user)}, {"full", full(user, file)},
                {"other", full(user, other)}, {"prefix", user.find(body.substr(0, 480)) != string::npos},
                {"view", field(q.receipt, "sourceView")}}.dump() << '\n';
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc > 1, "supply-at-least-one-generated-project");
        test::Suite suite(argv[0]);
        for (int i = 1; i < argc; ++i) measure(suite, load_project(suite.env, argv[i]));
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
