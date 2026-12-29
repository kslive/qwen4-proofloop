// A proposal never advances a release gate. The host checks ownership twice,
// before launching isolated tasks and before applying a single atomic patch.
static void assignments(J input, J out) {
    auto fingerprint=[](const string& value) {
        return value.size()==64 && value.find_first_not_of("0123456789abcdef")==string::npos;
    };
    const string phase=s(input,"phase"), spec=s(input,"spec"), base=s(input,"base");
    const string ticket=s(input,"ticket");
    insist(phase=="dispatch" || phase=="join","bad-delegation-phase");
    insist(s(input,"model")==model && yes(input,"synthetic") &&
           fingerprint(ticket) && fingerprint(spec) && fingerprint(base),"bad-delegation-scope");
    insist(base==s(input,"current"),"stale-delegation");
    insist(!yes(input,"cancelled") && !yes(input,"pendingEffects"),"delegation-paused");
    const auto files=get(input,"files"), jobs=get(input,"jobs"), proposals=get(input,"proposals");
    const size_t n=countJ(jobs);
    insist(n>0 && files && json_object_is_type(files,json_type_array),"no-assignments");
    set<string> allowed, owners, goals;
    for(size_t i=0;i<countJ(files);++i) {
        const auto f=val(json_object_array_get_idx(files,i));
        insist(!f.empty() && f.find('\0')==string::npos && allowed.insert(f).second,"invalid-manifest");
    }
    const bool joining=phase=="join";
    if(joining)insist(countJ(proposals)==n,"incomplete-batch");
    else insist(!proposals,"premature-proposals");

    size_t accepted=0, changes=0;
    for(size_t i=0;i<n;++i) {
        const auto job=json_object_array_get_idx(jobs,i);
        const auto goal=s(job,"goal");
        const auto targets=get(job,"write");
        insist(job && json_object_is_type(job,json_type_object) && json_object_object_length(job)==2 &&
               goal.find_first_not_of(" \n\t\r")!=string::npos &&
               goal.find('\0')==string::npos,"invalid-assignment");
        insist(targets && json_object_is_type(targets,json_type_array),"missing-write-scope");
        // Disjoint writers can receive the same instruction. Only identical
        // read-only requests would represent the very same assignment.
        if(!countJ(targets))insist(goals.insert(goal).second,"duplicate-inspection");
        set<string> own;
        for(size_t k=0;k<countJ(targets);++k) {
            auto f=val(json_object_array_get_idx(targets,k));
            insist(allowed.count(f)==1,"unauthorized-target");
            insist(owners.insert(f).second,"conflicting-owners");
            own.insert(f);
        }
        if(!joining)continue;
        J item=json_object_array_get_idx(proposals,i);
        auto index=get(item,"index");
        insist(index && json_object_is_type(index,json_type_int) &&
               json_object_get_int64(index)==static_cast<int64_t>(i),"wrong-assignment");
        insist(s(item,"ticket")==ticket && s(item,"base")==base && s(item,"spec")==spec &&
               s(item,"model")==model && fingerprint(s(item,"revision")),"wrong-lineage");
        insist(yes(item,"committed") && !yes(item,"pendingEffects"),"unsettled-worker");
        const auto changed=get(item,"changed");
        insist(changed && json_object_is_type(changed,json_type_array),"missing-targets");
        for(size_t k=0;k<countJ(changed);++k) {
            insist(own.erase(val(json_object_array_get_idx(changed,k)))==1,"worker-scope-violation");
            ++changes;
        }
        if(yes(item,"submitted"))++accepted;
    }
    number(out,"jobs",n);
    number(out,"owned",owners.size());
    if(!joining)prop(out,"action","dispatch");
    else {
        const bool ok=accepted==n;
        prop(out,"action",ok?"join":"discard");
        number(out,"submitted",accepted);
        number(out,"changes",ok?changes:0);
    }
}
