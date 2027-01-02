// Recheck the four frozen examples. For Columns, test both public interfaces.
// The project, journal and delivered files are read-only throughout.
#include "engine.hpp"
#include <sys/stat.h>
using namespace proof;

namespace {
// Substitute only the outer caller in an in-memory copy. One paragraph
// gets an independent word list before wrap and measure. Blank lines have no
// words, so they are handled here without assuming wrap's empty behavior.
constexpr string_view direct = R"(#include "layout.hpp"
Lines simulate(const Lines& args) {
    Style style{std::stoi(args[0]),std::stoi(args[1]),std::stoi(args[2])};
    Lines output;
    for (std::size_t i = 3; i < args.size(); ++i) {
        const auto& paragraph = args[i];
        Lines tokens;
        auto at = paragraph.find_first_not_of(' ');
        while (at != std::string::npos) {
            const auto end = paragraph.find(' ', at);
            tokens.push_back(paragraph.substr(at, end - at));
            if (end == std::string::npos) break;
            at = paragraph.find_first_not_of(' ', end);
        }
        if (words(paragraph) != tokens || measure(style, "") != 0) return {};
        if (tokens.empty()) {
            output.push_back("0|");
            continue;
        }
        for (const auto& line : wrap(style, tokens))
            output.push_back(std::to_string(measure(style, line)) + "|" + line);
    }
    return output;
}
)";

bool check(const Environment& env, const Project& project, const Json& cases, const Json& files) {
    auto task = project;
    task.hidden = cases;
    task.seal(env);
    auto result = task.evaluate(env, files, true);
    require(flag(result, "sealed") && flag(result, "fresh") &&
            text(result, "hash") == fingerprint(files) &&
            num(result, "count") == 128 && flag(result, "executed"), "incomplete-run");
    std::cout << num(result, "passed") << "/128" << std::endl;
    return flag(result, "pass");
}
} // namespace

int main(int argc, char** argv) {
    umask(0077);
    try {
        require(argc == 4, "usage: check-cases PROJECT FROZEN_STATE PROBES");
        const auto env = Environment::locate(fs::current_path(), fs::current_path() / "build/bin");
        const auto task = load_project(env, argv[1]);
        const auto state = read_json(argv[2]);
        const auto cases = read_json(argv[3]);
        const auto& id = task.brief.id;
        const bool columns = id == "columns";
        const bool meter = id == "calibration" || id == "pocket";
        require((columns || meter || id == "mosaic") &&
                task.brief.stack == (columns ? "cpp" : "js") &&
                task.spec == text(state, "spec"), "wrong-task");
        const auto group = columns ? "layout" : meter ? "unseen" : "new-strokes";
        require(cases.is_array() && cases.size() == 1 && text(cases.front(), "id") == group &&
                field(cases.front(), "cases").is_array() && cases.front().at("cases").size() == 128,
                "wrong-probes");
        auto files = state.at("files");
        task.brief.validate(files);
        require(flag(state, "frozen") && !flag(state, "waiting") &&
                fingerprint(files) == text(state, "hash"), "expected-frozen-files");
        size_t locked = 0;
        for (const auto& item : task.hidden) {
            if (!has(item, "equals")) continue;
            const auto& path = text(item, "path");
            require(task.brief.files.at(path) == files.at(path), "modified-reference");
            ++locked;
        }
        require(locked == (columns ? 7u : meter ? 8u : 5u), "wrong-project-layout");
        std::cout << "Complete program   ";
        const bool program = check(env, task, cases, files);
        if (!columns) return program ? 0 : 1;
        require(has(files, "src/display.cpp"), "missing-driver");
        files.at("src/display.cpp") = string(direct);
        std::cout << "Component calls    ";
        const bool components = check(env, task, cases, files);
        return program && components ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << clean_message(e.what()) << '\n';
        return 2;
    }
}
