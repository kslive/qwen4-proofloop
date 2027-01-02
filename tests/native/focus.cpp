#include "script.hpp"
using namespace proof;

namespace {
// Generated calibration tables. The requested constant is in the last file.
Project tables(const Environment& env){
    auto p=test::example(env);
    auto& b=p.brief;
    b.update="Keep the unit on every row.";
    for(int i=0;i<12;i++){
        auto name="tables/band"+std::to_string(i)+".txt";
        string body="Table "+std::to_string(i)+"\n";
        for(int k=0;k<1100;k++)
            body+="channel "+std::to_string(k)+" / Δ "+std::to_string(k*i)+" / source = instrument\n";
        body+="last calibration "+std::to_string(i)+" mV\n";
        b.outputs[name]="text";b.files[name]=body;
    }
    b.inputs["guide.txt"]="Use the factory reference for each channel.";
    p.seal(env);
    return p;
}

void exercise(test::Suite& s){
    auto p=tables(s.env);
    auto o=s.opts;
    auto t=initial(p,o);
    t["updated"]=true;
    Inference offline;
    Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,o,offline,journal,t};
    auto next=[&](const Json& op){
        auto note=turn.apply(op,"work");
        record(t,"work",note);
        return turn.question("work");
    };
    const string name="tables/band11.txt";
    const auto request=Json{{"read",Json::array({name})}};
    auto q=next(request);
    auto body=text(q.request,"user");
    std::cout<<"Targeted request bytes "<<body.size()<<"\n";
    s.check(body.find(str(p.brief.files.at(name)))!=string::npos,"complete-target");
    s.check(body.find(p.brief.update)!=string::npos,"latest-requirement");
    s.check(body.size()<140000,"bounded-source-view");
    s.check(body.find("last calibration 7 mV")==string::npos,"unrequested-table-omitted");
    s.check(same(q.request,turn.question("work").request),"stable-prompt");
    auto narrow=next(Json{{"find","last calibration 7 mV"}});
    s.check(text(narrow.request,"user").find("last calibration 7 mV")!=string::npos,"find-switches-source");
    s.check(text(narrow.request,"user").find("tables/band7.txt")!=string::npos,"find-includes-name");
    auto next_file=next(request);
    s.check(text(next_file.request,"user").find("Earlier exact searches")!=string::npos&&
            text(next_file.request,"user").find("last calibration 7 mV")!=string::npos,
            "keep-a-verified-anchor-across-reads");
    s.check(text(next_file.request,"user").find(str(p.brief.files.at("tables/band7.txt")))==string::npos,
            "no-duplicate-full-file");
    s.check(text(turn.question("investigate").request,"user").find("Earlier exact searches")==string::npos,
            "fresh-investigation-omits-trail");
    auto switch_term=next(Json{{"find","last calibration 1 mV"}});
    auto trail=text(switch_term.request,"user");
    s.check(trail.find("Earlier exact searches")!=string::npos&&
            trail.find("last calibration 7 mV")!=string::npos,"search-followed-by-search");
    s.check(t.at("focus")==Json::array({"tables/band1.txt"}),"trail-excluded-from-exact-hits");
    s.check(trail.find(str(p.brief.files.at("tables/band7.txt")))==string::npos,"search-trail-bounded");
    auto missing=next(Json{{"find","vanished"}});
    s.check(text(missing.request,"user").find("Earlier exact searches")==string::npos,"miss-never-suggests-stale-matches");
    auto full=turn.question("review");
    s.check(text(full.request,"user").find("last calibration 2 mV")!=string::npos,"independent-review-input");
    s.check(text(full.request,"user").find("last calibration 11 mV")!=string::npos,"review-all-deliverables");
}

Json read_files(const Json& names){return {{"read",names}};}

void edit_then_read(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    const string target="tables/band5.txt",source="tables/band8.txt",guide="guide.txt";
    const string token="revised gain 77913";
    auto edit=[&](const string& body){
        return Json{{"changes",Json::array({Json{{"path",target},{"content",body}}})}};
    };
    auto next=[&](const Json& op){
        auto action=turn.apply(op,"work");
        record(t,"work",action);
        return turn.question("work");
    };
    auto locate=edit(token);
    locate["read"]=Json::array({guide,source});
    locate["note"]="Check the reference and another channel.";
    auto view=next(locate);
    const auto body=text(view.request,"user");
    s.check(num(view.receipt.at("sourceView"),"complete")==2&&
            body.find(str(p.brief.inputs.at(guide)))!=string::npos&&
            body.find(str(p.brief.files.at(source)))!=string::npos,
            "read-survives-edit");
    s.check(t.at("files").at(target)==token&&t.at("editPaths")==Json::array({target})&&
            t.at("view").at("revision")==t.at("hash"),"read-bound-to-new-revision");
    s.check(num(t,"fileReads")==1&&flag(t,"pendingRun"),"edit-preserves-open-checks");
    auto samefile=edit("Just written.");
    samefile["read"]=Json::array({target});
    auto here=next(samefile);
    s.check(num(here.receipt.at("sourceView"),"selected")==1&&
            text(here.request,"user").find("complete\nJust written.")!=string::npos,
            "read-back-current-file");
    auto search=edit(token);
    search["find"]=token;
    auto match=next(search);
    s.check(num(match.receipt.at("sourceView"),"selected")==1&&
            text(match.request,"user").find("complete\n"+token)!=string::npos,
            "search-new-text");
    auto erase=edit("The reference changed.");
    erase["find"]=token;
    auto miss=next(erase);
    s.check(text(miss.request,"user").find("No exact match for "+json_quote(token))!=string::npos,
            "search-removed-text");
    auto page=edit("AΩ"+token);
    page["page"]={{"path",target},{"start",2}};
    auto part=next(page);
    auto latest=text(part.request,"user");
    s.check(latest.find("Requested range of "+json_quote(target))!=string::npos&&
            latest.find("UTF-8 offsets 1..")!=string::npos&&latest.find("Ω"+token)!=string::npos,
            "updated-page-aligned");
    s.check(text(turn.question("investigate").request,"user").find("Ω"+token)!=string::npos,
            "updated-page-in-fresh-context");
    const auto saved=t;
    auto badpath=edit("new");badpath["read"]=Json::array({guide,"external.txt"});
    s.rejects([&](){turn.apply(badpath,"work");},"invalid-read-rejects-associated-edit");
    auto badpage=edit("new");badpage["page"]={{"path",target},{"start",4}};
    s.rejects([&](){turn.apply(badpage,"work");},"shortened-page-out-of-bounds");
    auto badfind=edit("new");badfind["find"]="";
    s.rejects([&](){turn.apply(badfind,"work");},"empty-find-rejects-associated-edit");
    s.check(same(t,saved),"bad-mixed-command-is-atomic");
    auto noop=edit("AΩ"+token);
    noop["read"]=Json::array({guide});
    next(noop);
    auto signature=text(field(t,"view"),"key");
    noop["note"]="A second note on the same lookup.";
    next(noop);
    s.check(!signature.empty()&&signature==text(field(t,"view"),"key")&&
            num(t,"edits")==num(saved,"edits"),"noop-note-still-repeats");
    next(edit("Done"));
    s.check(!has(t,"view")&&!has(t,"fileReads")&&!has(t,"excerpt"),"edit-alone-resets-read");
}

void navigation(test::Suite& s){
    auto p=tables(s.env);
    const string large="tables/wave.txt";
    const string marker="spectral reference é = 463";
    auto& b=p.brief;
    b.outputs[large]="text";
    b.files[large]=string(160001,'a')+"Ω"+marker+string(165000,'b');
    p.seal(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    auto next=[&](const Json& op){
        auto msg=turn.apply(op,"work");
        record(t,"work",msg);
        auto q=turn.question("work");
        (void)q.request.dump();
        return text(q.request,"user");
    };
    auto subset=next(read_files({large}));
    s.check(subset.find("UTF-8 offsets 0..")!=string::npos&&subset.find(marker)==string::npos,"honest-partial");
    auto hit=next(Json{{"find","spectral reference"}});
    s.check(hit.find(marker)!=string::npos&&hit.size()<170000,"match-beyond-prefix");
    auto page=next(Json{{"page",{{"path",large},{"start",160002}}}});
    s.check(page.find("Ω"+marker)!=string::npos&&page.find("UTF-8 offsets 160001..")!=string::npos,"page-codepoint");
    s.check(next(Json{{"find","no such instrument"}}).find(marker)==string::npos,"empty-hit-no-stale-view");
    auto similar=next(Json{{"find","factory-specification"}});
    s.check(similar.find("No exact match")!=string::npos&&similar.find("Related names only")!=string::npos&&
            similar.find("\"factory\" in \"guide.txt\"")!=string::npos,"literal-miss-adjacent-names");
    s.check(field(t,"focus").empty(),"related-name-not-an-exact-hit");
    s.check(next(Json{{"find","factory"}}).find("Related names only")==string::npos,"exact-hit-first");
    auto immutable=next(read_files({"guide.txt"}));
    s.check(immutable.find("factory reference")!=string::npos,"read-only-source");
    s.rejects([&](){next(Json{{"changes",Json::array({Json{{"path","guide.txt"},{"content","invalid"}}})}});},
              "selection-is-not-permission");
    s.rejects([&](){next(read_files({"unknown.txt"}));},"unknown-path");
    const string name="tables/band8.txt";
    auto edit=parse(R"({"changes":[{"path":"tables/band8.txt","old":"last calibration 8 mV","new":"validated gain"}]})");
    next(read_files({name}));
    next(edit);
    s.check(!has(t,"recentFind"),"no-stale-search-anchors");
    s.check(next(read_files({name})).find("validated gain")!=string::npos,"reopen-current-revision");
    auto both=read_files({"tables/band9.txt"});
    both["history"]={{"id","L0"}};
    auto history=next(both);
    s.check(history.find("last calibration 9 mV")!=string::npos&&history.find("Last tool output")!=string::npos,
            "read-and-history-share-turn");
    auto signature=text(t.at("view"),"key");
    both.erase("history");
    both["recall"]=Json::array({"L0"});
    auto remembered=next(both);
    s.check(remembered.find("last calibration 9 mV")!=string::npos&&
            remembered.find("L0 work Read")!=string::npos,"read-and-recall-share-turn");
    s.check(text(t.at("view"),"key")!=signature,"different-history-operators");
    const auto prior=t.at("files");
    for(bool ambiguous:{false,true}){
        auto batch=parse(R"({"changes":[{"path":"tables/band8.txt","old":"validated gain","new":"partial"}]})");
        batch["changes"].push_back({{"path",name},{"old",ambiguous?"channel":"missing-anchor"},{"new","ignored"}});
        string error;
        try{turn.apply(batch,"work");}catch(const Error& e){error=clean_message(e.what());}
        s.check(error.find(ambiguous?"Change 2 of 2 matches multiple times":"Change 2 of 2 has no match")!=string::npos,
                "explain-atomic-rejection");
        s.check(t.at("files")==prior,"failed-group-never-applied");
    }
    auto shortTask=test::example(s.env);
    s.check(!focus_enabled(shortTask.brief,opts),"small-project-unchanged");
    opts.arm="control";
    s.check(!focus_enabled(b,opts),"control-unchanged");
    opts.arm="full";opts.worker=true;
    s.check(!focus_enabled(b,opts),"worker-unchanged");
}
void stages(test::Suite& s){
    auto p=tables(s.env);auto o=s.opts;
    auto t=initial(p,o);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,o,offline,journal,t};
    auto plan=test::plan;
    plan["stages"]=parse(R"([
        {"goal":"one", "paths":["tables/band2.txt","one.txt"], "checks":["first"]},
        {"goal":"two", "paths":["tables/band8.txt","two.txt"], "checks":["second"]},
        {"goal":"bad", "paths":["other.txt"], "checks":["first"]},
        {"goal":"hidden", "paths":["one.txt"], "checks":["protected-first"]}])");
    auto design=turn.question("design");
    s.check(text(design.request,"user").size()<70000&&
            text(design.request,"user").find("protected-first")==string::npos,"plan-without-private-checks");
    turn.apply(plan,"design");
    s.check(t.at("plan").at("stages").size()==2,"only-known-paths-and-visible-checks");
    auto body=[&](){return text(turn.question("work").request,"user");};
    s.check(body().find("last calibration 2 mV")!=string::npos,"first-stage");
    auto change=parse(R"({"changes":[{"path":"one.txt","content":"Cedar"}]})");
    turn.apply(change,"work");turn.test();
    s.check(body().find("last calibration 8 mV")!=string::npos,"open-outcomes-drive-stage");
    s.check(!flag(t,"submitted")&&!flag(t,"frozen")&&!flag(t.at("tests"),"pass"),"no-implicit-delivery");
    t["tests"]["hash"]=sha("different");
    s.check(body().find("last calibration 2 mV")!=string::npos,"ignore-stale-checks");
}
void cycles(test::Suite& s){
    auto p=tables(s.env);auto opts=s.opts;
    const auto a=read_files({"tables/band1.txt","tables/band6.txt"});
    const auto b=read_files({"tables/band6.txt","tables/band1.txt"});
    auto run=s.dir/"rotate";
    test::Script model({test::read,test::plan,a,b,test::solve,test::pass});
    auto r=play(s.env,p,run,opts,model.client());
    s.check(flag(r,"frozen")&&flag(r,"submitted")&&num(r,"edits")==1,"repair-after-repeat");
    s.check(text(model.requests[4],"role")=="alternate","reordered-repeat-reconsidered");
    s.check(text(model.requests[4],"user").find("last calibration 6 mV")!=string::npos,"retains-target");
    auto result=delivery(s.env,p,run,opts);
    s.check(text(result.at("gate"),"action")=="accept","full-gate");
    const auto x=Json{{"find","last calibration"}},y=Json{{"find","instrument"}};
    test::Script distinct({test::read,test::plan,x,y,test::solve,test::pass});
    auto good=play(s.env,p,s.dir/"distinct",opts,distinct.client());
    s.check(flag(good,"frozen")&&text(distinct.requests[4],"role")=="author","different-literals-not-repeats");
    test::Script stopped({test::read,test::plan,a,b,a,b});
    auto stuck=play(s.env,p,s.dir/"stalled",opts,stopped.client());
    s.check(flag(stuck,"stalled")&&!flag(stuck,"submitted")&&num(stuck,"edits")==0,"finite-read-cycle");
}

void field_notes(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    auto op=parse(R"({"read":"tables/band8.txt","note":"Compare the gain at opposite ends."})");
    record(t,"work",turn.apply(op,"work"));
    auto key=text(t.at("view"),"key");
    auto next=text(turn.question("work").request,"user");
    s.check(next.find("Compare the gain at opposite ends.")!=string::npos,"carry-note-between-reads");
    s.check(text(turn.question("review").request,"user").find("Compare the gain")==string::npos,
            "no-notes-for-review");
    op["note"]="Verify a second sample.";
    turn.apply(op,"work");
    s.check(key==text(t.at("view"),"key"),"rewording-note-cannot-reset-loop");
    op["note"]=string(801,'a');
    s.rejects([&](){turn.apply(op,"work");},"note-too-long");
    s.rejects([&](){turn.apply(Json{{"note","finished"},{"done","done"}},"work");},"note-cannot-submit");
    s.rejects([&](){turn.apply(Json{{"note","finished"}},"work");},"note-needs-an-action");
    s.rejects([&](){turn.apply(Json{{"read","absent"},{"note","ignore"}},"work");},"note-cannot-expand-access");
    s.check(num(t,"fileReads")==2,"only-count-actual-reads");
    turn.apply(Json{{"find","instrument"},{"note","Measure drift."}},"work");
    s.check(text(turn.question("work").request,"user").find("3 times on this revision")!=string::npos,
            "prompt-for-edit-after-navigation");
    turn.apply(read_files({"tables/band8.txt"}),"work");
    turn.apply(read_files({"tables/band3.txt"}),"work");
    auto first=text(turn.question("work").request,"user");
    s.check(first.find("last calibration 8 mV")!=string::npos&&first.find("last calibration 3 mV")!=string::npos,
            "carry-read-before-first-edit");
    auto patch=parse(R"({"changes":[{"path":"one.txt","content":"Cedar"},{"path":"tables/band1.txt","old":"Table 1","new":"Calibrated 1"},{"path":"tables/band4.txt","old":"Table 4","new":"Calibrated 4"}],"run":true,"note":"Refresh the remaining bands."})");
    const auto files=t.at("files");
    auto bad=patch;
    bad["changes"][2]["path"]="guide.txt";
    s.rejects([&](){turn.apply(bad,"work");},"note-cannot-write-input");
    bad=patch;bad["checks"]=arr();
    s.rejects([&](){turn.apply(bad,"work");},"note-cannot-replace-checks");
    s.check(t.at("files")==files&&!num(t,"edits"),"note-cannot-bypass-atomicity");
    auto note=turn.apply(patch,"work");
    s.check(note.find("Refresh the remaining bands.")!=string::npos&&num(t,"edits")==1&&
            field(t,"editPaths").size()==3&&flag(t,"pendingRun")&&!flag(t,"submitted"),"annotated-patch-checked");
    s.check(!has(t,"fileReads"),"new-revision-clears-counter");
    auto again=parse(R"({"changes":[{"path":"one.txt","content":"Cedar"}],"note":"Still working."})");
    s.check(turn.apply(again,"work").find("Still working.")==string::npos&&num(t,"edits")==1,
            "a-new-note-is-not-an-edit");
}

void journal_notes(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    record(t,"work","Unverified observation on the old reading.");
    for(auto raw:{R"({"find":"reading"})",R"({"id":"L0","start":2})"}){
        auto request=parse(raw);
        auto flat=Json{{"history",request},{"note","Follow the second reading."}};
        auto nested=Json{{"history",request}};
        nested["history"]["note"]=flat["note"];
        auto saved=t;
        auto expected=turn.apply(flat,"work");
        auto result=t;
        t=saved;
        auto actual=turn.apply(nested,"work");
        s.check(actual==expected&&same(result,t),"equivalent-history-note");
        auto repeated=turn.apply(flat,"work");
        s.check(repeated.find("already returned")!=string::npos,"history-repeat-is-still-detected");
        auto mixed=nested;mixed["changes"]=test::solve.at("changes");
        auto twice=nested;twice["note"]="Conflicting note.";
        auto unknown=nested;unknown["history"]["other"]=true;
        auto empty=nested;empty["history"]["note"]=" ";
        auto long_note=nested;long_note["history"]["note"]=string(801,'b');
        auto saved_after=t;
        for(const auto& bad:{mixed,twice,unknown,empty,long_note})
            s.rejects([&](){turn.apply(bad,"work");},"invalid-nested-history");
        s.check(same(t,saved_after),"invalid-history-is-atomic");
        opts.guided=false;
        s.rejects([&](){turn.apply(nested,"work");},"no-new-unguided-history");
        opts.guided=true;
        t=saved;
    }

    auto recall=parse(R"({"recall":["L0"],"note":"Compare against the new reading."})");
    record(t,"work",turn.apply(recall,"work"));
    auto key=text(t.at("view"),"key");
    auto q=turn.question("work");
    s.check(num(q.receipt.at("sourceView"),"selected")>0&&
            text(q.request,"user").find("Unverified observation on the old reading.")!=string::npos,
            "recall-alongside-current-stage");
    recall["note"]="Changed my mind.";
    turn.apply(recall,"work");
    s.check(text(t.at("view"),"key")==key,"recall-note-not-progress");
    recall["recall"]=Json::array({"L666"});
    s.rejects([&](){turn.apply(recall,"work");},"recall-note-no-new-event");
    auto query=parse(R"({"history":{"find":"reading"},"note":"Compare the counts."})");
    turn.apply(query,"work");
    key=text(t.at("view"),"key");
    query["note"]="Different opinion.";
    turn.apply(query,"work");
    s.check(text(t.at("view"),"key")==key,"history-note-not-progress");
    record(t,"work","Another reading to compare.");
    turn.apply(query,"work");
    s.check(text(t.at("view"),"key")!=key,"new-history-hit-not-a-repeat");
    s.check(!num(t,"fileReads")&&!flag(t,"submitted")&&t.at("files")==p.brief.files,"journal-only");
}

void page_notes(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    auto flat=parse(R"({"page":{"path":"tables/band1.txt","start":12},"note":"Verify offset."})");
    auto nested=parse(R"({"page":{"path":"tables/band1.txt","start":12,"note":"Verify offset."}})");
    const auto before=t;
    auto read=turn.apply(flat,"work");
    auto after=t;
    t=before;
    auto actual=turn.apply(nested,"work");
    s.check(actual==read&&same(t,after),"equivalent-page-note");
    auto again=turn.apply(flat,"work");
    s.check(again.find("already returned")!=string::npos,"nested-page-repeat");
    auto doubled=nested;
    doubled["note"]="Conflicting note.";
    auto unknown=nested;unknown["page"]["path"]="outside.txt";
    auto longer=nested;longer["page"]["note"]=string(801,'a');
    auto extra=nested;extra["page"]["extra"]=true;
    auto combined=nested;combined["changes"]=test::solve.at("changes");
    auto saved=t;
    for(const auto& bad:{doubled,unknown,longer,extra,combined})
        s.rejects([&](){turn.apply(bad,"work");},"invalid-nested-note");
    s.check(same(t,saved),"invalid-page-has-no-effect");
    opts.guided=false;
    s.rejects([&](){turn.apply(nested,"work");},"unchanged-unguided-format");
}

void draft_recovery(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;t["planOK"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    const string open="```json\n",close="\n```";
    auto patch=test::solve;patch.erase("done");
    const auto body=patch.dump();
    for(const string& broken:vector<string>{
        "preface\n"+open+body+close,open+body+close+"\ncomment",open+body+body,
        open+body+close+"\n"+open+body+close,open+"{",open+test::solve.dump(),
        open+R"({"changes":[{"path":"guide.txt","content":"new"}]})",
        open+R"({"changes":[{"path":"one.txt","content":"A","content":"B"}]})",
        open+R"({"changes":[],"run":true})",open+R"({"query":"SELECT 1"})",
        open+R"({"adopt":"anything"})",open+R"({"verdict":"pass"})",
        open+R"({"changes":[{"path":"one.txt","content":"x"}],"run":"true"})"
    })s.check(!turn.salvage(broken),"no-untrusted-draft");
    s.check(t.at("files")==p.brief.files&&t.at("experiments").empty(),"bad-drafts-are-inert");
    s.check(turn.salvage("```json\r\n"+body+"\r\n```\r\n").has_value()&&!num(t,"edits"),
            "complete-code-block-is-preview-only");
    const auto where=s.dir/"block-draft";
    test::Script model({test::read,test::plan,open+body});
    s.rejects([&](){play(s.env,p,where,opts,model.client());},"pause-before-marked-adoption");
    auto pending=Journal(s.env,where).previous;
    s.check(pending.at("drafts").size()==1&&text(pending.at("drafts").back(),"operation")=="json-fence"&&
            pending.at("files")==p.brief.files&&num(pending,"formatErrors")==1&&!flag(pending,"submitted"),
            "marked-response-no-live-effects");
    auto id=pending.at("candidate").at("id");
    test::Script resume({Json{{"inspect",id}},Json{{"adopt",id}},test::pass,test::done});
    auto end=play(s.env,p,where,opts,resume.client());
    s.check(end.at("adoptions").size()==1&&num(end,"edits")==1&&flag(end,"submitted"),
            "explicit-marked-adoption");
    s.check(text(grade(s.env,p,where,opts).at("gate"),"action")=="accept","marked-draft-normal-gate");
}

void amend_trial(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;t["planOK"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    turn.apply(parse(R"({"changes":[{"path":"one.txt","content":"Cedar"}]})"),"work");
    turn.test();
    auto start=t.at("files");
    auto trial=parse(R"({"trial":{"changes":[{"path":"one.txt","content":"Oak"},{"path":"two.txt","content":"Fir"}]}})");
    turn.apply(trial,"work");
    const auto old=t.at("candidate");
    string hint=turn.pending_trial();
    s.check(hint.find("reviseTrial")!=string::npos&&hint.find("fewer open checks")!=string::npos,
            "warn-on-trial-regression");
    auto fix=Json{{"reviseTrial",old.at("id")},{"changes",parse(R"([
        {"path":"one.txt","old":"Oak","new":"Cedar"},
        {"path":"two.txt","old":"Fir","new":"Pine"}
    ])")}};
    auto invalid=fix;invalid["changes"][1]["path"]="guide.txt";
    s.rejects([&](){turn.apply(invalid,"work");},"revision-respects-ownership");
    invalid=fix;invalid["adopt"]=old.at("id");
    s.rejects([&](){turn.apply(invalid,"work");},"no-combined-adoption");
    invalid=fix;invalid["changes"][0]["old"]="Cedar";
    s.rejects([&](){turn.apply(invalid,"work");},"match-against-draft-only");
    invalid=fix;invalid["changes"]=arr();
    s.rejects([&](){turn.apply(invalid,"work");},"empty-amendment");
    s.check(t.at("candidate")==old&&t.at("files")==start,"keep-trial-on-failed-revision");
    turn.apply(fix,"work");
    const auto ready=t.at("candidate");
    s.check(ready.at("id")!=old.at("id")&&ready.at("edits").size()==4&&flag(ready.at("open"),"pass")&&
            field(t,"experiments").size()==2,"recheck-all-draft-edits");
    s.check(t.at("files")==start&&!flag(t,"submitted")&&num(t,"edits")==1,"revision-not-adoption");
    s.rejects([&](){turn.apply(fix,"work");},"cannot-replay-prior-amendment");
    s.rejects([&](){turn.apply(Json{{"adopt",old.at("id")}},"work");},"cannot-use-old-trial-id");
    turn.apply(Json{{"adopt",ready.at("id")}},"work");
    s.check(num(t,"edits")==2&&flag(t,"pendingRun")&&text(t.at("files"),"two.txt")=="Pine"&&
            !flag(t,"submitted"),"adopt-revised-and-test-again");
}

void checkpoints(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;
    const auto path=s.dir/"checkpoint";
    auto pick=read_files({"tables/band9.txt"});
    test::Script interrupted({pick,test::plan});
    s.rejects([&](){play(s.env,p,path,opts,interrupted.client());},"interrupt-after-focus");
    auto prior=Journal(s.env,path).previous;
    const auto& card=prior.at("context").back();
    s.check(flag(prior,"waiting")&&num(card.at("sourceView"),"complete")==1,"saved-view-receipt");
    auto reply=test::make_reply(Json{{"role","author"},{"effort","high"}},test::solve);
    bind_file(path/"turn-3.json",Json{{"request",card.at("request")},{"result",reply}});
    test::Script resume({test::pass});
    auto replayed=play(s.env,p,path,opts,resume.client());
    s.check(resume.requests.size()==1&&num(replayed,"edits")==1&&
            num(replayed,"abandoned")==0&&num(replayed,"calls")==4,"use-durable-answer-once");

    auto bad=test::pass;
    bad["citation"]={{"source","one.txt"},{"quote","Cedar"}};
    test::Script review({pick,test::plan,test::solve,bad,test::pass});
    auto end=play(s.env,p,s.dir/"citation",opts,review.client());
    s.check(num(end,"formatErrors")==1&&text(review.requests[4],"role")=="check","mutable-citation-rejected");
    s.check(text(review.requests[4],"user").find("citation-must-match-immutable-source")!=string::npos,"explain-retry");
    s.check(text(review.requests[4],"system").find("Omit the optional citation")!=string::npos,"specific-review-guidance");
    auto refused=p;
    refused.hidden[0]["equals"]="rejected";
    refused.seal(s.env);
    test::Script approved({pick,test::plan,test::solve,test::pass});
    auto run=s.dir/"audit";
    auto state=play(s.env,refused,run,opts,approved.client());
    auto verdict=delivery(s.env,refused,run,opts);
    s.check(flag(state,"submitted")&&text(verdict.at("gate"),"action")=="reject"&&
            !present(run/"delivery"),"hidden-failure-blocks-delivery");
}

void misplaced_edits(test::Suite& s){
    auto p=tables(s.env);
    const string a="Use the first tree in this column.";
    const string b="Use the second tree in this column.";
    auto setup=Json{{"changes",Json::array({
        Json{{"path","one.txt"},{"content",a}},
        Json{{"path","two.txt"},{"content",b}}})},{"run",true}};
    auto answer=Json{{"changes",Json::array({
        Json{{"path","one.txt"},{"old",a},{"new","Cedar"}},
        Json{{"path","one.txt"},{"old",b},{"new","Pine"}}})},{"run",true},{"note",string(910,'a')}};

    const auto where=s.dir/"misplaced-edits";
    test::Script model({test::read,test::plan,setup,answer});
    s.rejects([&](){play(s.env,p,where,s.opts,model.client());},"pause-before-correction");
    const auto pending=Journal(s.env,where).previous;
    s.check(has(pending,"candidate")&&pending.at("drafts").size()==1&&
            text(pending.at("drafts").back(),"operation")=="file-hint","misplaced-checked-draft");
    auto info=pending.at("drafts").back();
    const auto& candidate=pending.at("candidate");
    s.check(num(info,"call")==4&&text(info,"from")=="one.txt"&&text(info,"to")=="two.txt"&&
            field(info,"positions")==Json::array({2})&&text(info,"id")==text(candidate,"id"),
            "report-every-suggested-path");
    auto expected=answer.at("changes");
    expected[1]["path"]="two.txt";
    s.check(candidate.at("edits")==expected&&num(candidate.at("open"),"passed")==2&&
            num(pending.at("tests"),"passed")==0,"only-file-name-differs");
    s.check(pending.at("files").at("one.txt")==a&&pending.at("files").at("two.txt")==b&&
            flag(pending.at("meter").back(),"invalid")&&num(pending,"formatErrors")==1&&
            num(pending,"edits")==1&&num(pending,"testRuns")==1&&!flag(pending,"submitted")&&
            pending.at("events").dump().find(string(40,'a'))==string::npos,"no-promotion-or-note-leak");
    const auto id=candidate.at("id");
    test::Script resume({Json{{"inspect",id}},Json{{"adopt",id}},test::pass,test::done});
    auto end=play(s.env,p,where,s.opts,resume.client());
    s.check(end.at("adoptions").size()==1&&num(end,"edits")==2&&num(end,"testRuns")==2&&
            flag(end,"submitted"),"explicit-adoption-and-recheck");
    s.check(text(grade(s.env,p,where,s.opts).at("gate"),"action")=="accept","grade-requires-adoption");
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;t["planOK"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    turn.apply(setup,"work");turn.test();
    const auto checked=t;
    auto omit=[&](const Json& op,const string& name){
        auto original=t;
        s.check(!turn.misplaced(op)&&t==original,name);
        t=checked;
    };
    t["tests"]["fresh"]=true;omit(answer,"file-hint-no-audit");
    t["tests"]["sealed"]=false;omit(answer,"file-hint-no-unverified");
    t["tests"]["hash"]="stale";omit(answer,"file-hint-no-stale");
    t["tests"]["spec"]="other";omit(answer,"file-hint-same-task");
    t["tests"]["pass"]=true;omit(answer,"file-hint-skip-passing");
    t["candidate"]=candidate;omit(answer,"file-hint-leave-current-draft");
    t["planOK"]=false;omit(answer,"file-hint-requires-plan");
    t["updated"]=false;omit(answer,"file-hint-requires-update");
    opts.worker=true;omit(answer,"file-hint-no-worker");opts.worker=false;
    opts.team=true;omit(answer,"file-hint-no-team");opts.team=false;
    opts.arm="control";omit(answer,"file-hint-no-control");opts.arm="full";
    opts.guided=false;omit(answer,"file-hint-guided");opts.guided=true;

    auto bad=answer;bad.erase("run");omit(bad,"file-hint-requires-check-request");
    bad=answer;bad["run"]=false;omit(bad,"file-hint-respect-false");
    bad=answer;bad["done"]="complete";omit(bad,"file-hint-not-a-submission");
    bad=answer;bad["read"]="*";omit(bad,"file-hint-no-combined-lookup");
    bad=answer;bad["note"]=string(4097,'a');omit(bad,"file-hint-ignore-oversized-action");
    bad=answer;bad["note"]=42;omit(bad,"file-hint-requires-string");
    bad=answer;bad["changes"][0]["path"]="unknown.txt";omit(bad,"file-hint-never-add-a-file");
    bad=answer;bad["changes"][1]["path"]="guide.txt";omit(bad,"file-hint-no-unlisted-target");
    bad=answer;bad["changes"][1]["path"]="two.txt";omit(bad,"file-hint-requires-a-mismatch");
    bad=answer;bad["changes"][0].erase("old");omit(bad,"file-hint-replacements-only");
    bad=answer;bad["changes"][1]["old"]=b+" ";omit(bad,"file-hint-no-fuzzy-matches");
    bad=answer;bad["changes"][1]["old"]="second tree";omit(bad,"file-hint-distinctive-spans-only");
    bad=answer;bad["changes"][1]["old"]=p.brief.inputs.at("guide.txt");omit(bad,"file-hint-no-readonly");
    bad=answer;bad["changes"].push_back(answer.at("changes").back());omit(bad,"file-hint-no-reused-positions");
    bad=answer;bad["changes"][0]["new"]=b;omit(bad,"file-hint-check-new-match");
    bad=answer;bad["changes"][1]["old"]="Cedar";omit(bad,"file-hint-no-dependent-edits");
    auto change_file=[&](const string& path,const string& value){
        t["files"][path]=value;
        const auto revision=fingerprint(t.at("files"));
        t["hash"]=revision;t["tests"]["hash"]=revision;
    };
    const string extra="Make this label legible on a poster.";
    change_file("two.txt",extra+"\n"+b);
    bad=answer;bad["changes"][0]["old"]=extra;omit(bad,"file-hint-requires-an-anchor");
    change_file("two.txt",b+"\n"+b);omit(answer,"file-hint-same-file-duplicates");
    change_file("tables/band1.txt",b);omit(answer,"file-hint-different-file-duplicates");
    change_file("two.txt",string(32,'z'));
    bad=answer;bad["changes"][1]["old"]=string(31,'z');omit(bad,"file-hint-overlapping-hits");
    change_file("tables/band1.txt","Use a label on every chart axis.");
    bad=answer;bad["changes"].push_back(Json{{"path","one.txt"},{"old","Use a label on every chart axis."},{"new","ok"}});
    omit(bad,"file-hint-one-destination-only");
    change_file("two.txt",p.brief.inputs.at("guide.txt"));
    bad=answer;bad["changes"][1]["old"]=p.brief.inputs.at("guide.txt");omit(bad,"file-hint-readonly-duplicate");
    auto clean=answer;clean.erase("note");
    s.check(turn.misplaced(clean).has_value()&&field(t,"files")==field(checked,"files")&&
            field(t,"tests")==field(checked,"tests"),"file-hint-also-works-without-a-note");
    const auto reviewed=t;
    auto inspect=Json{{"inspect",candidate.at("id")},{"note","Look at both changes."}};
    auto tip=turn.apply(inspect,"work");
    s.check(tip.find("Author note, unverified")!=string::npos&&tip.find("Look at both changes.")!=string::npos&&
            field(t,"files")==field(reviewed,"files")&&field(t,"tests")==field(reviewed,"tests")&&
            field(t,"candidate")==candidate&&!flag(t,"submitted")&&!flag(t,"pendingRun"),
            "inspect-with-context-is-read-only");
    const auto key=text(t.at("view"),"key");
    inspect["note"]=string(800,'n');inspect["start"]=0;
    s.check(turn.apply(inspect,"work").find("Already inspected")!=string::npos&&key==text(t.at("view"),"key")&&
            flag(t.at("view"),"journalOnly"),"inspect-notes-cannot-reset-repetition");
    inspect.erase("note");
    turn.apply(inspect,"work");
    s.check(text(t.at("view"),"key")==key,"same-page-without-note");
    inspect["start"]=1;
    turn.apply(inspect,"work");
    s.check(text(t.at("view"),"key")!=key,"other-trial-page-changes-key");
    auto deny=[&](Json op,const string& name){
        auto saved=t;
        s.rejects([&](){turn.apply(op,"work");},name);
        s.check(t==saved,name+"-keeps-state");
    };
    inspect["note"]=string(801,'n');deny(inspect,"inspect-note-too-long");
    inspect["note"]=42;deny(inspect,"inspect-note-must-be-text");
    inspect["note"]="   ";deny(inspect,"inspect-note-must-have-content");
    inspect["note"]="Read the second page.";
    opts.worker=true;deny(inspect,"no-worker-trial-notes");opts.worker=false;
    opts.guided=false;deny(inspect,"guidance-required-for-trial-notes");opts.guided=true;
    opts.arm="control";deny(inspect,"control-unchanged-for-trial-notes");opts.arm="full";
    auto accepted=Json{{"adopt",candidate.at("id")},{"run",true},{"note","Validated both files."}};
    auto wrong=accepted;
    wrong["done"]="complete";deny(wrong,"adopt-no-combined-submission");
    wrong=accepted;wrong["run"]=false;deny(wrong,"adopt-never-skip-check");
    wrong["run"]=1;deny(wrong,"adopt-check-is-boolean");
    wrong["run"]="true";deny(wrong,"adopt-no-implicit-boolean");
    wrong=accepted;wrong["adopt"]="not-the-id";deny(wrong,"adopt-requires-current-draft");
    wrong=accepted;wrong["note"]=nullptr;deny(wrong,"adopt-string-note");
    wrong["note"]=string(801,'a');deny(wrong,"adopt-note-limit");
    wrong["note"]="   ";deny(wrong,"adopt-no-blank-note");
    wrong=accepted;wrong["changes"]=setup["changes"];deny(wrong,"adopt-exact-files-only");
    wrong=accepted;wrong["read"]="*";deny(wrong,"adopt-single-action");
    opts.worker=true;deny(accepted,"no-annotated-adoption-for-worker");opts.worker=false;
    opts.guided=false;deny(accepted,"guided-annotated-adoption");opts.guided=true;
    opts.arm="control";deny(accepted,"control-no-annotated-adoption");opts.arm="full";
    auto before=t;
    for(const bool request_run:{true,false})for(const bool comment:{true,false}){
        auto op=accepted;
        if(!request_run)op.erase("run");
        if(!comment)op.erase("note");
        auto result=turn.apply(op,"work");
        s.check((result.find("Author note, unverified")!=string::npos)==comment&&
                text(t,"hash")==text(candidate,"after")&&flag(t,"pendingRun")&&!flag(t,"submitted")&&
                !has(t,"candidate")&&!has(t,"tests")&&!has(t,"review")&&!has(t,"trialView")&&
                t.at("adoptions").size()==1&&t.at("adoptions").back().at("id")==candidate.at("id"),
                "adopt-check-exact-tree-no-submission");
        turn.test();
        s.check(flag(t.at("tests"),"pass")&&num(t,"testRuns")==num(before,"testRuns")+1&&
                !flag(t,"submitted"),"adopt-check-on-fresh-files");
        deny(op,"no-second-adoption");
        t=before;
    }
    deny(Json{{"discardTrial",candidate.at("id")},{"note","test"}},"discard-still-standalone");
    auto another=inspect;another["inspect"]="stale";deny(another,"inspect-note-stale");
    another=inspect;another["start"]=-1;deny(another,"no-negative-inspection");
    another=inspect;another["run"]=true;deny(another,"no-run-during-inspection");
    another=inspect;another["adopt"]=candidate.at("id");deny(another,"inspect-no-combined-commit");
    t=reviewed;
    turn.apply(Json{{"discardTrial",t.at("candidate").at("id")}},"work");
    omit(clean,"file-hint-once-per-revision");
}

void direct_review(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    turn.apply(test::plan,"design");
    turn.apply(test::solve,"work");turn.test();
    auto saved=t;
    auto hint=[&](const string& mode){
        return text(turn.question(mode).request,"system").find("each named interface")!=string::npos;
    };
    s.check(hint("review"),"review-named-interfaces");
    s.check(!hint("work")&&!hint("design")&&!hint("alternate"),"review-just-the-reviewer");
    s.check(t==saved,"review-reminder-is-read-only");
    auto boundary=[&](const string& mode){
        return text(turn.question(mode).request,"system").find("one element means")!=string::npos;
    };
    s.check(boundary("work")&&boundary("alternate")&&boundary("repair"),"direct-call-before-edit");
    s.check(!boundary("design")&&!boundary("review")&&!boundary("explore"),"direct-call-only-author");
    s.check(t==saved,"direct-call-preserve-state");
    opts.worker=true;
    s.check(!hint("review")&&!boundary("work"),"worker-no-direct-review");
    opts.worker=false;opts.arm="control";
    s.check(!hint("review")&&!boundary("work"),"control-no-direct-review");
    opts.arm="full";
    auto tiny=test::example(s.env);
    auto other=initial(tiny,opts);other["updated"]=true;
    Turn small{s.env,tiny,s.dir,opts,offline,journal,other};
    s.check(text(small.question("review").request,"system").find("each named interface")==string::npos,
            "small-prompts-unchanged");
    s.check(text(small.question("work").request,"system").find("one element means")==string::npos,
            "small-repairs-unchanged");
}

void repeated_edit(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    turn.apply(test::plan,"design");
    const string signal="Only \"one.txt\" changed across the last three checked revisions";
    auto body=[&](const string& mode="work"){return text(turn.question(mode).request,"user");};
    auto propose=[&](const string& path,const string& name){
        turn.apply(Json{{"changes",Json::array({Json{{"path",path},{"content",name}}})}},"work");
        turn.test();
        t["tests"]["note"]="No match at the receiver";
        t["events"].back()["note"]=t.at("tests").at("note");
    };
    propose("one.txt","Fir");
    propose("one.txt","Elm");
    s.check(body().find(signal)==string::npos,"two-is-not-a-series");
    propose("one.txt","Birch");
    auto original=t;
    auto q=turn.question("work");
    s.check(text(q.request,"user").find(signal)!=string::npos,"same-output-same-receipts");
    s.check(body("alternate").find(signal)!=string::npos,"show-series-to-alternate");
    s.check(body("review").find(signal)==string::npos,"series-not-review-evidence");
    s.check(same(original,t)&&body()==text(q.request,"user"),"series-stable");
    auto omit=[&](const string& id){
        auto other=turn.question("work");
        s.check(text(other.request,"user").find(signal)==string::npos&&
            field(other.receipt,"sourceView")==field(q.receipt,"sourceView"),id);
        t=original;
    };
    t["events"][0]["kind"]="work";omit("series-requires-check");
    t["events"][0]["note"]="Different place";omit("series-compares-the-full-text");
    t["events"].back()["revision"]="old";omit("series-requires-matching-head");
    t["revisions"][0]["evidence"]["group first"]=true;omit("series-ignores-different-outcome");
    t["revisions"][1]["files"]["two.txt"]=sha("also changed");omit("series-multiple-outputs");
    t["revisions"][0]["files"].erase("two.txt");omit("series-incomplete-revision");
    t["tests"]["fresh"]=true;omit("series-ignores-audit");
    t["tests"]["sealed"]=false;omit("series-ignores-unsealed");
    t["tests"]["pass"]=true;omit("series-requires-failure");
    t["tests"]["spec"]="old";omit("series-requires-contract");
    t["tests"]["hash"]="old";omit("series-requires-current");
    for(int k=0;k<64;++k)record(t,"work","more");
    omit("series-bounds-history");
    propose("two.txt","Aspen");
    s.check(body().find("across the last three checked revisions")==string::npos,"series-ends-on-another-file");
}
void changed_frame(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    turn.apply(test::plan,"design");
    const string first="Timeout while waiting\n    at compare (bench/check.mjs:41:9)\nEnd";
    const string next="Timeout while waiting\n    at compare (bench/check.mjs:76:3)\nEnd";
    record(t,"verify",first);
    turn.apply(parse(R"EDIT({"changes":[{"path":"one.txt","content":"Cedar"}]})EDIT"),"work");
    turn.test();
    t["tests"]["note"]=next;
    record(t,"verify",next);
    auto original=t;
    auto body=[&](const string& mode="work"){return text(turn.question(mode).request,"user");};
    const string signal="moved from line 41 to line 76";
    auto m=body();
    s.check(m.find(signal)!=string::npos,"retain-different-failure-site");
    s.check(m.find("bench/check.mjs")==string::npos,"no-external-path-in-site");
    s.check(body("investigate").find(signal)!=string::npos,"site-in-fresh-investigation");
    s.check(body("review").find(signal)==string::npos,"site-does-not-influence-review");
    s.check(same(original,t)&&m==body(),"site-read-only-and-stable");
    auto omit=[&](const string& id){s.check(body().find(signal)==string::npos,id);t=original;};
    t["events"][0]["kind"]="work";omit("ignore-unverified-source");
    t["events"][0]["revision"]=t.at("hash");omit("require-distinct-revision");
    t["events"][0]["note"]="Other error\n    at compare (bench/check.mjs:41:9)\nEnd";omit("require-same-symptom");
    t["events"][0]["note"]="Timeout while waiting\n    at compare (another/check.mjs:41:9)\nEnd";omit("require-same-frame");
    t["events"][0]["note"]="Timeout while waiting\n    at compare (bench/check.mjs:41:9)\n    at compare (bench/check.mjs:52:10)\nEnd";
    omit("ignore-ambiguous-frames");
    t["tests"]["spec"]="different";omit("ignore-stale-contract");
    t["tests"]["hash"]="outdated";omit("ignore-stale-tests");
    t["tests"]["sealed"]=false;omit("ignore-unsealed-tests");
    t["tests"]["pass"]=true;omit("ignore-passing-tests");
    t["tests"]["note"]="Timeout while waiting\n    at compare (bench/check.mjs:41:23)\nEnd";
    s.check(body().find("moved from line")==string::npos,"column-not-a-step");
}

void interface_links(test::Suite& s){
    auto p=tables(s.env);
    auto& b=p.brief;
    const string legacy="tables/band8.txt",current="tables/band2.txt";
    b.contract+=" Keep gainMode and limit_mv aligned. Preserve displayUnit and factoryBand.";
    b.files[legacy]="old handler takes gainMode on Δ and limit_mv here\n"
        "displayUnit factoryBand\nweakHint staleGuess\n";
    b.files[current]="displayUnit factoryBand\n";
    p.seal(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    turn.apply(test::plan,"design");
    turn.apply(parse(R"EDIT({"changes":[
      {"path":"one.txt","content":"Cedar"},
      {"path":"tables/band2.txt","content":"displayUnit factoryBand\nwrite(limit_mv, gainMode);\nweakHint staleGuess\n"}
    ]})EDIT"),"work");
    turn.test();
    auto body=[&](const string& mode="work"){return text(turn.question(mode).request,"user");};
    const string tag="Two identifiers from the brief";
    t["fileReads"]=5;
    s.check(body().find(tag)==string::npos,"no-pair-on-first-failure");
    t["problem"]["repeated"]=true;
    t["fileReads"]=4;
    s.check(body().find(tag)==string::npos,"no-pair-during-early-navigation");
    turn.apply(Json{{"read","one.txt"}},"work");
    auto original=t;
    auto question=body();
    auto pos=question.find(tag);
    s.check(pos!=string::npos,"connect-edited-and-unchanged-interfaces");
    auto block=question.substr(pos);
    s.check(block.starts_with(tag+" occur together in both files. \"gainMode\" and \"limit_mv\""),
            "prefer-new-lines-and-explicit-names");
    s.check(block.find("old handler takes gainMode on Δ")!=string::npos&&block.find("write(limit_mv, gainMode)")!=string::npos,
            "include-both-ends-of-connection");
    s.check(body("investigate").find(tag)!=string::npos&&body("review").find(tag)==string::npos,
            "no-interface-in-review");
    s.check(t==original&&body()==question,"pair-selection-read-only");
    t["tests"]["spec"]="outdated";
    s.check(body().find(tag)==string::npos,"stale-interface-test");
    t=original;
    t["tests"]["pass"]=true;
    s.check(body().find(tag)==string::npos,"stop-showing-interface");
    t=original;
    turn.apply(Json{{"page",{{"path",current},{"start",0}}}},"work");
    s.check(body().find(tag)==string::npos,"no-interface-in-page");
    t=original;
    turn.apply(Json{{"changes",Json::array({Json{{"path",legacy},{"content","touch\n"+str(b.files.at(legacy))}}})}},"work");
    turn.test();
    t["problem"]["repeated"]=true;t["fileReads"]=6;
    s.check(body().find(tag)==string::npos,"must-include-an-untouched-file");
}

void field_transfer(test::Suite& s){
    auto p=tables(s.env);
    auto& b=p.brief;
    const string writer="emit.ts",reader="plot.js";
    const string old="dispatch({ series, step: m.step, height: m.value })\n";
    const string extended="dispatch({ series, step: m.step, height: m.value, sourceUnit })\n";
    const string narrow="const { height, series, step } = packet.data\n";
    for(auto path:{reader,writer})b.outputs[path]="text";
    b.files[writer]=old;b.files[reader]=narrow;
    p.seal(s.env);
    auto t=initial(p,s.opts);t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,s.opts,offline,journal,t};
    turn.apply(test::plan,"design");
    auto change=[&](const string& out,const string& in){
        turn.apply(Json{{"changes",Json::array({
            Json{{"path","one.txt"},{"content","Cedar"}},
            Json{{"path",writer},{"content",out}},Json{{"path",reader},{"content",in}}})}},"work");
        turn.test();
        t["problem"]["repeated"]=true;
        t["fileReads"]=3;
    };
    change(extended,narrow);
    auto body=[&](const string& mode="work"){return text(turn.question(mode).request,"user");};
    const string tag="An object passed to a call gained the field ";
    auto saved=t;
    auto result=body();
    auto at=result.find(tag);
    s.check(at!=string::npos,"missing-object-field");
    auto part=result.substr(at);
    s.check(part.starts_with(tag+"\"sourceUnit\"")&&part.find("\"emit.ts\"")!=string::npos&&
            part.find("\"plot.js\"")!=string::npos&&part.find("const { height")!=string::npos,
            "report-both-object-sites");
    s.check(t==saved&&body()==result,"same-object-hint-on-replay");
    s.check(body("review").find(tag)==string::npos,"no-object-hint-in-review");
    t["tests"]["hash"]="stale";
    s.check(body().find(tag)==string::npos,"no-object-hint-for-stale-checks");
    t=saved;t["fileReads"]=0;
    s.check(body().find(tag)==string::npos,"wait-before-object-hint");
    t=saved;t["problem"]["repeated"]=false;
    s.check(body().find(tag)==string::npos,"wait-for-repeated-failure");
    t=saved;turn.apply(Json{{"page",{{"path",writer},{"start",0}}}},"work");
    s.check(body().find(tag)==string::npos,"skip-object-hint-on-pages");
    t=saved;
    change(extended,"const { series, height, step, sourceUnit } = packet.data\n");
    s.check(body().find(tag)==string::npos,"binding-already-updated");
    change(extended,narrow+"draw(packet.data.sourceUnit)\n");
    s.check(body().find(tag)==string::npos,"field-mentioned-elsewhere");
    change(extended,narrow+"const { series, step, height } = other.data\n");
    s.check(body().find(tag)==string::npos,"ambiguous-reader");
    change(extended,"const { height, series, step, ...rest } = packet.data\n");
    s.check(body().find(tag)==string::npos,"rest-binding");
    change("dispatch({ series, step, height, sourceUnit, scale })\n",narrow);
    s.check(body().find(tag)==string::npos,"more-than-one-field");
    change("archive({ series, step, height, sourceUnit })\n",narrow);
    s.check(body().find(tag)==string::npos,"different-call");
    change("dispatch({ series, step, height, sourceUnit, ...meta })\n",narrow);
    s.check(body().find(tag)==string::npos,"spread-object");
    change("// "+extended,narrow);
    s.check(body().find(tag)==string::npos,"ignore-commented-out-object");
    change(extended+extended,narrow);
    s.check(body().find(tag)==string::npos,"ambiguous-publisher");
    change(extended,"const { height, series, step, } = packet.data;\n");
    s.check(body().find(tag)!=string::npos,"binding-with-trailing-comma");
}

void locations(test::Suite& s){
    auto p=tables(s.env);
    const string path="tables/signal.txt";
    const string marker="source line above range, check gain";
    const string common="gain is outside allowable range";
    auto& b=p.brief;
    b.outputs[path]="text";
    b.files[path]=string(160000,'a')+"\n"+marker+"\n"+common+"\ntheta gamma daylight\ntheta gamma daylight\n"+string(165000,'b');
    // Mix ambiguous phrases with unique UTF-8 text at the end of a file.
    const string last="offset equals π radians";
    const string edge="alpha gamma daylight";
    b.inputs["guide.txt"]=common+"\n"+last+"\n\"gain invalid\"\n'input absent'\n"+
        "clipped field\n\"weak signal here\"\n\"noise warning\"\n\"noise warning\"\n"+edge;
    p.seal(s.env);
    auto opts=s.opts;auto t=initial(p,opts);
    t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    auto plan=test::plan;
    plan["stages"]=parse(R"([{"goal":"inspect","paths":["tables/band6.txt"],"checks":["second"]}])");
    turn.apply(plan,"design");
    turn.apply(parse(R"({"changes":[{"path":"one.txt","content":"Cedar"}]})"),"work");
    turn.test();
    auto evidence=t["tests"];
    auto before=t["files"];
    auto show=[&](string note){
        t["tests"]["note"]=std::move(note);
        return text(turn.question("work").request,"user");
    };
    const string label="Possible starting point from the latest open checks";
    auto where=show("at check ("+path+":2:7)");
    s.check(where.find(marker)!=string::npos&&where.find("at UTF-8 byte 160001")!=string::npos,
            "include-source-line-even-in-large-file");
    s.check(where.find("last calibration 6 mV")!=string::npos,"retain-planned-file");
    s.check(show("error "+marker).find("unique phrase in the diagnostic")!=string::npos,"exact-phrase-location");
    s.check(show(common).find(label)==string::npos,"ambiguous-phrase-no-guess");
    string noise;
    for(int i=0;i<32;++i)noise+="field validation outside expected range\n";
    s.check(show(noise+marker).find(label)!=string::npos,"late-match-in-diagnostic");
    s.check(show(noise+noise+marker).find(label)==string::npos,"bound-diagnostic-work");
    s.check(show(noise+noise+path+":2").find(label)!=string::npos,"line-reference-before-phrase-search");
    s.check(show(last).find(label)!=string::npos,"exact-utf8-phrase");
    s.check(edge.size()==20&&show(edge).find(label)!=string::npos,"last-possible-start");
    s.check(show("omega gamma daylight").find(label)==string::npos,"suffix-is-not-a-match");
    s.check(show("Error gain invalid\nnext case OK").find(label)!=string::npos,"brief-double-quoted-error");
    s.check(show("Failure input absent.\r\n").find(label)!=string::npos,"brief-single-quoted-error");
    s.check(show("Error clipped field").find(label)==string::npos,"short-unquoted-is-ambiguous");
    s.check(show("Error weak signal").find(label)==string::npos,"incomplete-literal");
    s.check(show("Error noise warning").find(label)==string::npos,"repeated-literal");
    s.check(show("omega gamma daylight\n"+edge).find(label)!=string::npos,"shared-search-suffix");
    const string repeated="theta gamma daylight\n";
    s.check(show(repeated+repeated).find(label)==string::npos,"retire-multiple-ambiguous-phrases");
    s.check(show(edge+"\n"+repeated+repeated).find("\"guide.txt\" at UTF-8 byte")!=string::npos,"retire-before-unique");
    s.check(show(repeated+edge+"\n"+repeated).find("\"guide.txt\" at UTF-8 byte")!=string::npos,"retire-around-unique");
    s.check(show(repeated+repeated+edge).find("\"guide.txt\" at UTF-8 byte")!=string::npos,"retire-after-unique");
    for(auto line:{"-1","0","12","1a","999999999999999999999"}){
        s.check(show("on "+path+":"+line).find(label)==string::npos,"no-invalid-line");
    }
    s.check(show("at other/"+path+":1:2").find(label)==string::npos,"no-path-suffix");
    s.check(show("at ../sibling.cpp:2:1").find(label)==string::npos,"no-unlisted-source");
    for(auto key:{"hash","spec","sealed","fresh","pass"}){
        t["tests"]=evidence;
        if(t["tests"][key].is_boolean())t["tests"][key]=!flag(evidence,key);
        else t["tests"][key]="stale";
        s.check(show(path+":2").find(label)==string::npos,"only-live-failed-checks");
    }
    t["tests"]=evidence;
    turn.apply(read_files({"tables/band1.txt"}),"work");
    s.check(show(path+":2").find(label)==string::npos,"explicit-read-has-priority");
    s.check(text(turn.question("review").request,"user").find(label)==string::npos,"independent-review-is-separate");
    s.check(t.at("files")==before&&!flag(t,"submitted"),"no-edit-no-submission");
}

void stalled_navigation(test::Suite& s){
    auto p=tables(s.env);
    auto opts=s.opts;
    auto plan=test::plan;
    plan["stages"]=parse(R"([
      {"goal":"label", "paths":["tables/band8.txt"], "checks":["second"]},
      {"goal":"convert", "paths":["tables/band4.txt"], "checks":["second"]}
    ])");
    auto one=parse(R"({"changes":[{"path":"one.txt","content":"Cedar"}]})");
    const auto absent=Json{{"find","instrument-delta"}};
    const auto outside=read_files({"unlisted/validator.cpp"});
    test::Script model({test::read,plan,one,absent,outside,test::solve,test::pass});
    auto end=play(s.env,p,s.dir/"missing",opts,model.client());
    s.check(num(end,"formatErrors")==1&&flag(end,"submitted"),"unknown-source-still-refused");
    auto prompt=text(model.requests[4],"user");
    s.check(prompt.find("last calibration 8 mV")!=string::npos,"failed-lookup-keeps-code");
    s.check(prompt.find("No exact match")!=string::npos,"missing-term-is-explicit");
    s.check(text(model.requests[5],"user").find("unavailable")!=string::npos,"explain-scope-on-error");

    auto t=initial(p,opts);t["updated"]=true;
    Inference offline;Journal journal(s.env,s.dir);
    Turn turn{s.env,p,s.dir,opts,offline,journal,t};
    turn.apply(plan,"design");turn.apply(one,"work");turn.test();
    auto edit=parse(R"({"changes":[{"path":"tables/band8.txt","old":"Table 8","new":"Calibrated 8"}]})");
    turn.apply(edit,"work");turn.test();
    auto text_after=text(turn.question("work").request,"user");
    auto original=t;
    turn.apply(read_files({"tables/band1.txt"}),"work");
    turn.apply(read_files({"tables/band3.txt"}),"work");
    const auto joined=text(turn.question("work").request,"user");
    s.check(joined.find("last calibration 1 mV")!=string::npos&&joined.find("last calibration 3 mV")!=string::npos,
            "keep-both-sides-of-a-repair");
    s.check(t.at("focus")==Json::array({"tables/band3.txt"}),"visible-neighbor-not-a-new-lookup");
    turn.apply(read_files({"tables/band2.txt","tables/band5.txt","tables/band7.txt"}),"work");
    auto limited=turn.question("work");
    s.check(text(limited.request,"system").find("This turn is for implementation")!=string::npos,
            "move-from-lookup-to-implementation");
    s.check(text(limited.request,"user").find("Earlier edits still in effect")!=string::npos,
            "earlier-changes-not-forgotten");
    s.check(text(turn.question("review").request,"system").find("This turn is for implementation")==string::npos,
            "no-implementation-in-review");
    auto verified=t.at("tests");
    t["tests"]["pass"]=true;
    s.check(text(turn.question("work").request,"system").find("This turn is for implementation")==string::npos,
            "stop-pressing-for-edits-after-success");
    t["tests"]=verified;
    auto view=field(limited.receipt,"sourceView");
    s.check(num(view,"complete")==3&&num(view,"selected")==3&&num(view,"bytes")<=144*1024,
            "never-displace-requested-files");
    s.check(text(limited.request,"user").find("last calibration 3 mV")==string::npos,"no-prior-over-budget");
    turn.apply(Json{{"find","last calibration 9 mV"}},"work");
    s.check(!has(t.at("view"),"prior"),"explicit-search-breaks-history");
    t=original;
    string note="Out of range\n    at estimate (tables/band4.txt:31:5)\n    at outside (other/report.mjs:4:5)\n    at high altitude\nLimit exceeded";
    t["tests"]["note"]=note;
    record(t,"verify",note);
    auto summary=text(turn.question("work").request,"user");
    s.check(summary.find("other/report.mjs")==string::npos&&summary.find("1 external stack")!=string::npos,
            "hide-irrelevant-stack-path");
    s.check(summary.find("tables/band4.txt:31:5")!=string::npos&&summary.find("at high altitude")!=string::npos&&
            summary.find("Limit exceeded")!=string::npos,"retain-local-stack-and-diagnostics");
    s.check(text(turn.question("review").request,"user").find(note)!=string::npos,"full-diagnostics-in-review");
    t["recall"]=Json::array({"L"+std::to_string(t.at("events").size()-1)});
    s.check(text(turn.question("work").request,"user").find(note)!=string::npos,"exact-recall-of-frames");
    t=original;
    s.check(text_after.find("last calibration 4 mV")!=string::npos,"move-to-untouched-stage");
    s.check(text_after.find("Calibrated 8")!=string::npos,"keep-edited-interface");
    size_t calls=0,restarts=0;
    Inference client;
    client.ask=[&](const Json& q){
        require(++calls<16,"bounded-recovery");
        if(calls==1)return test::make_reply(q,test::read);
        if(calls==2)return test::make_reply(q,plan);
        if(calls==3)return test::make_reply(q,one);
        if(text(q,"user").find("The previous process stalled")!=string::npos){
            ++restarts;
            return test::make_reply(q,test::solve);
        }
        if(text(q,"role")=="check")return test::make_reply(q,test::pass);
        return test::make_reply(q,absent);
    };
    auto recovered=play(s.env,p,s.dir/"recover",opts,client);
    s.check(restarts==1&&num(recovered,"edits")==2&&flag(recovered,"submitted"),"recover-once-after-partial");
    calls=0;
    client.ask=[&](const Json& q){
        require(++calls<18,"finite-stuck-recovery");
        return test::make_reply(q,calls==1?test::read:calls==2?plan:calls==3?one:absent);
    };
    auto stalled=play(s.env,p,s.dir/"no-repair",opts,client);
    s.check(stalled["recoveries"].size()==1&&flag(stalled,"stalled")&&!flag(stalled,"submitted"),
            "no-infinite-handoff-or-assumed-success");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        navigation(s);
        edit_then_read(s);
        stages(s);
        cycles(s);
        field_notes(s);
        journal_notes(s);
        page_notes(s);
        draft_recovery(s);
        amend_trial(s);
        checkpoints(s);
        misplaced_edits(s);
        direct_review(s);
        repeated_edit(s);
        changed_frame(s);
        interface_links(s);
        field_transfer(s);
        locations(s);
        stalled_navigation(s);
        std::cout<<s.passed<<" checks\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
