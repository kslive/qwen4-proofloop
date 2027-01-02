// Regenerate the repair comparison, including the negative trials.
#pragma once
#include "report.hpp"

namespace report::repairs {
const vector<std::pair<string, string>> projects{
    {"calibration", "Calibration"}, {"columns", "Columns"}, {"mosaic", "Mosaic"}, {"pocket", "Small calibration"}
};

inline string duration(i64 ms) {
    auto seconds = (ms + 500) / 1000;
    return to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + to_string(seconds % 60);
}

inline string delta(i64 before, i64 after) {
    require(before > 0, "missing-baseline");
    return string(after < before ? "−" : after > before ? "+" : "") +
           fixed(std::abs(100.0 * double(after - before) / double(before)), 1) + "%";
}

inline string replace_table(string doc, const string& name, const string& content) {
    const string start = "<!-- " + name + ":start -->", end = "<!-- " + name + ":end -->";
    auto a = doc.find(start), b = doc.find(end);
    require(a != string::npos && b != string::npos && a < b &&
            doc.rfind(start) == a && doc.rfind(end) == b, "repair-markers-" + name);
    return doc.substr(0, a + start.size()) + "\n\n" + trim(content) + "\n\n" + doc.substr(b);
}

struct Study {
    Json trials, development;

    static const Json& row(const Json& rows, const string& project, const string& build, int index) {
        const Json* found = nullptr;
        for (const auto& r : rows) {
            if (text(r, "project") != project || text(r, "variant") != build || integer(r, "run") != index) continue;
            require(!found, "duplicate-repair");
            found = &r;
        }
        require(found, "missing-repair");
        const auto& r = *found;
        require(integer(r, "input") && integer(r, "output") && integer(r, "model") &&
                integer(r, "calls") >= integer(r, "edits") && integer(r, "edits"), "invalid-repair");
        require(integer(r, "active") == integer(r, "model") + integer(r, "checks") &&
                integer(r, "total") == integer(r, "active") + integer(r, "other") +
                    integer(r, "setup") + integer(r, "auditTime") + integer(r, "teardown"), "repair-timing");
        require(integer(r, "cached") <= integer(r, "input") && integer(r, "firstPass") > 0 &&
                integer(r, "firstPass") <= integer(r, "active") + integer(r, "other"), "repair-intervals");
        require(integer(r, "open") <= 7 && integer(r, "audit") <= 27 && integer(r, "program") <= 128,
                "repair-counts");
        require(project == "columns" ? integer(r, "components") <= 128 : !has(r, "components"),
                "component-counts");
        if (project == "columns" && (build == "baseline" || build == "focused")) {
            require(integer(r, "firstOpen") <= 7 && integer(r, "firstProgram") <= 128 &&
                    integer(r, "firstComponents") <= 128, "invalid-first-check");
        } else {
            require(!has(r, "firstOpen") && !has(r, "firstProgram") && !has(r, "firstComponents"),
                    "unexpected-first-check");
        }
        if (boolean(r, "accepted"))
            require(integer(r, "open") == 7 && integer(r, "audit") == 27, "invalid-delivery");
        return r;
    }

    explicit Study(const Json& data) : trials(data.at("runs")), development(data.at("development")) {
        require(text(data, "model") == name && text(data, "effort") == "high" && text(data, "sampling") == "greedy",
                "repair-settings");
        require(trials.is_array() && trials.size() == 16 && development.is_array() && development.size() == 6,
                "incomplete-repair-series");
        for (const auto& project : projects) {
            for (const auto& build : {"baseline", "focused"})
                for (int run : {1, 2}) row(trials, project.first, build, run);
            row(development, project.first, "selection", 1);
        }
        row(development, "columns", "review", 1);
        row(development, "columns", "interfaces", 1);
    }

    i64 combined(const string& project, const string& build, const string& field) const {
        return integer(row(trials, project, build, 1), field) + integer(row(trials, project, build, 2), field);
    }

    string graphic() const {
        Plate p(1024, "Time spent on model calls and checks across two runs per large project");
        p.cap(52, 60, "QWEN4 35B A3B", ice, "start", 25);
        p.cap(1148, 60, "ACTIVE TIME   /   MIN AND SEC", ice, "end", 23);
        p.label(51, 138, 64, "Two runs per project", paper, 900);
        p.chevrons(1088, 135, 3, red);
        i64 peak = 1;
        for (const auto& item : projects) if (item.first != "pocket")
            for (const auto& arm : {"baseline", "focused"})
                peak = std::max(peak, combined(item.first, arm, "active"));
        int y = 172;
        for (const auto& [id, label] : projects) {
            if (id == "pocket") continue;
            i64 before = combined(id, "baseline", "active"), after = combined(id, "focused", "active");
            p.line(52, y, 1148, y, "#384568");
            p.label(52, y + 54, 43, label, paper, 800);
            p.label(1148, y + 54, 42, delta(before, after), paper, 800, "end");
            auto bar = [&](int top, string title, i64 ms, const string& paint) {
                p.label(52, top + 26, 34, title, paper, 500);
                p.box(244, top, 717, 28, "#253456");
                p.box(244, top, int(std::round(717.0 * double(ms) / double(peak))), 28, paint);
                p.label(1148, top + 28, 38, duration(ms), paper, 700, "end");
            };
            bar(y + 83, "Baseline", before, ice);
            bar(y + 138, "Focused", after, red);
            y += 205;
        }
        p.box(0, y, 1200, 1024 - y, paper);
        p.box(0, y, 24, 1024 - y, red);
        p.cap(53, y + 57, "C++   /   COMPONENT CHECKS PASSED", blue, "start", 26);
        p.label(53, y + 141, 61, ratio(combined("columns", "baseline", "components"), 256), ink, 900);
        p.label(681, y + 141, 61, ratio(combined("columns", "focused", "components"), 256), blue, 900);
        p.line(497, y + 121, 584, y + 121, red, 7);
        p.line(562, y + 99, 584, y + 121, red, 7);
        p.line(562, y + 143, 584, y + 121, red, 7);
        p.label(54, y + 193, 32, "Baseline", ink, 500);
        p.label(683, y + 193, 32, "Focused", ink, 500);
        return p.finish();
    }

    string counts(const Json& r) const {
        return table({boolean(r, "accepted") ? "Yes" : "No", ratio(integer(r, "open"), 7),
                      ratio(integer(r, "audit"), 27), ratio(integer(r, "program"), 128),
                      has(r, "components") ? ratio(integer(r, "components"), 128) : "—",
                      number(integer(r, "calls")), number(integer(r, "edits")), duration(integer(r, "active"))});
    }

    Json large(const string& build) const {
        auto rows = select_rows(trials, "variant", build);
        Json group = arr();
        for (const auto& r : rows) if (text(r, "project") != "pocket") group.push_back(r);
        require(group.size() == 6, "missing-large-projects");
        return group;
    }

    string intervals() const {
        const auto base = large("baseline"), focused = large("focused");
        auto rest = [](const Json& rows) {
            return sum(rows, "active") + sum(rows, "other") - sum(rows, "firstPass");
        };
        auto inputs = [](const Json& rows) { return sum(rows, "input") - sum(rows, "cached"); };
        auto change = [](const string& title, i64 before, i64 after, bool time) {
            return table({title, time ? duration(before) : number(before),
                          time ? duration(after) : number(after), before ? delta(before, after) : "—"});
        };
        return table({"Six large runs", "Baseline", "Focused", "Change"}) + "|---|---:|---:|---:|\n" +
            change("First 7/7", sum(base, "firstPass"), sum(focused, "firstPass"), true) +
            change("After 7/7", rest(base), rest(focused), true) +
            change("Input tokens", sum(base, "input"), sum(focused, "input"), false) +
            change("Cached prefix tokens", sum(base, "cached"), sum(focused, "cached"), false) +
            change("Input minus cache", inputs(base), inputs(focused), false) +
            change("Output tokens", sum(base, "output"), sum(focused, "output"), false);
    }

    string details() const {
        string outcomes = "| Project | Build | Run | Delivered | Open | Audit | Extra | Direct | Calls | Edits | Active |\n"
                          "|---|---|---:|---|---:|---:|---:|---:|---:|---:|---:|\n";
        string timing = "| Project | Build | Run | Input | Output | First 7/7 | Inference | Checks | Other | Total |\n"
                        "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|\n";
        string changes = "| Build | Run | Open | Complete program | Component calls |\n"
                         "|---|---:|---:|---:|---:|\n";
        string pilots = "| Project | Change | Delivered | Open | Audit | Extra | Direct | Calls | Edits | Active |\n"
                        "|---|---|---|---:|---:|---:|---:|---:|---:|---:|\n";
        for (const auto& [id, label] : projects) {
            for (int run : {1, 2}) {
                for (const string build : {"baseline", "focused"}) {
                    const auto& r = row(trials, id, build, run);
                    const string title = build == "focused" ? "Focused" : "Baseline";
                    const string prefix = "| " + label + " | " + title + " | " + to_string(run) + " ";
                    outcomes += prefix + counts(r);
                    if (id == "columns") {
                        auto pair = [&](const string& a, const string& b, int n) {
                            return ratio(integer(r, a), n) + " → " + ratio(integer(r, b), n);
                        };
                        changes += table({title, to_string(run), pair("firstOpen", "open", 7),
                                          pair("firstProgram", "program", 128),
                                          pair("firstComponents", "components", 128)});
                    }
                    timing += prefix + table({number(integer(r, "input")), number(integer(r, "output")),
                        duration(integer(r, "firstPass")), duration(integer(r, "model")), duration(integer(r, "checks")),
                        duration(integer(r, "total") - integer(r, "active")), duration(integer(r, "total"))});
                }
            }
            pilots += "| " + label + " | Selection " + counts(row(development, id, "selection", 1));
        }
        pilots += "| Columns | Review " + counts(row(development, "columns", "review", 1));
        pilots += "| Columns | Interfaces " + counts(row(development, "columns", "interfaces", 1));
        string doc = read_file("bench/CALIBRATION.md");
        doc = replace_table(doc, "outcomes", outcomes);
        doc = replace_table(doc, "revisions", changes);
        doc = replace_table(doc, "intervals", intervals());
        doc = replace_table(doc, "timing", timing);
        return replace_table(doc, "development", pilots);
    }

    string headline() const {
        const auto base = large("baseline"), focused = large("focused");
        const auto distribution = [](const Json& rows) {
            vector<i64> values;
            for (const auto& r : rows) values.push_back(integer(r, "active"));
            std::sort(values.begin(), values.end());
            return duration((values[2] + values[3]) / 2) + " (" + duration(values.front()) +
                   "–" + duration(values.back()) + ")";
        };
        auto totals = [&](string label, const string& field, bool time) {
            i64 before = sum(base, field), after = sum(focused, field);
            return table({label, time ? duration(before) : number(before),
                          (time ? duration(after) : number(after)) + " (" + delta(before, after) + ")"});
        };
        return table({"Six runs on three large projects", "Baseline", "Focused"}) + "|---|---:|---:|\n" +
            table({"Delivered", ratio(sum(base, "accepted"), 6), ratio(sum(focused, "accepted"), 6)}) +
            totals("Total active time", "active", true) +
            table({"Median active time (range)", distribution(base), distribution(focused)}) +
            totals("Total with setup and teardown", "total", true) +
            totals("Input tokens", "input", false) +
            table({"Extra examples passed", ratio(sum(base, "program"), 768), ratio(sum(focused, "program"), 768)}) +
            table({"Direct C++ calls passed", ratio(combined("columns", "baseline", "components"), 256),
                                                 ratio(combined("columns", "focused", "components"), 256)});
    }
};

inline string update(Report& out, const string& readme) {
    Study study(read_json("bench/repairs.json"));
    out.save("art/repairs.svg", study.graphic());
    out.save("bench/CALIBRATION.md", study.details());
    return replace_table(readme, "large", study.headline());
}
} // namespace report::repairs
