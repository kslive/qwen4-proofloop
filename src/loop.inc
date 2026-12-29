// State transitions owned by the host. A text response can never grant a release.
static void agentloop(J v,J out){
 const auto key=[](string t){return regex_match(t,regex("^[0-9a-f]{64}$"));};
 auto spec=s(v,"spec"),finger=s(v,"hash"),arm=s(v,"arm");
 auto action=[&](string a,string reason){prop(out,"action",a);prop(out,"reason",reason);};
 if(!key(spec)||!key(finger)||s(v,"model")!=model||(arm!="control"&&arm!="full")||!yes(v,"synthetic"))return action("block","scope");
 if(yes(v,"cancelled")||yes(v,"offline"))return action("pause","host");
 const auto exact=[&](J r){return r&&s(r,"spec")==spec&&s(r,"hash")==finger;};
 auto run=get(v,"tests"),review=get(v,"review"),audit=get(v,"audit");
 const bool full=arm=="full", ready=yes(v,"submitted"), updated=yes(v,"updated");
 // Trusted contract and checker are separate from all model-controlled files.
 auto checkedAgainst=[&](J receipt,J wanted,const string &expected){
  auto matches=[&](J entry){return entry&&s(entry,"spec")==expected&&s(entry,"hash")==finger;};
  J proof=get(receipt,"checks");
  if(!matches(receipt)||!yes(receipt,"sealed")||!countJ(wanted)||countJ(proof)!=countJ(wanted))return false;
  // Check counters as well as named predicates. One predicate may represent
  // several examples. Compilation and scope checks are separate predicates.
  auto n=get(receipt,"count"),p=get(receipt,"passed");
  if(!yes(receipt,"pass")||!json_object_is_type(n,json_type_int)||!json_object_is_type(p,json_type_int)||
     json_object_get_int64(n)<=0||json_object_get_int64(p)!=json_object_get_int64(n))return false;
  set<string> required;
  for(size_t i=0;i<countJ(wanted);i++){
   auto id=val(json_object_array_get_idx(wanted,i));
   if(id.empty()||!required.insert(id).second)return false;
  }
  for(size_t i=0;i<countJ(proof);i++){
   auto ck=json_object_array_get_idx(proof,i);
   if(!yes(ck,"ok")||!matches(ck)||!required.erase(s(ck,"id")))return false;
  }
  return required.empty();
 };
 auto verified=[&](J receipt,const char *scope){return checkedAgainst(receipt,get(v,scope),spec);};
 const bool checked=!yes(run,"fresh")&&verified(run,"required");
 auto forecast=get(v,"forecast"),plan=get(v,"forecastPlan");
 const bool needsPrediction=full&&yes(v,"forecastRequired");
 const auto outcome=s(forecast,"outcome");
 const bool predicted=!needsPrediction||(exact(plan)&&key(s(plan,"ticket"))&&exact(forecast)&&
       s(plan,"ticket")==s(forecast,"ticket")&&yes(forecast,"recorded")&&key(s(forecast,"receipt"))&&
       (outcome=="agree"||outcome=="dispute"||outcome=="uncertain"));
 const bool reviewed=predicted&&exact(review)&&yes(review,"recorded")&&s(review,"verdict")=="pass"&&
       (!needsPrediction||(s(review,"forecast")==s(forecast,"receipt")&&
       (outcome=="agree"||yes(review,"grounded"))));
 const bool assurance=full&&yes(v,"assurance");
 auto ledger=get(v,"coverage");
 const auto count=get(ledger,"required"),covered=get(ledger,"covered");
 const bool completeLedger=!assurance||(exact(ledger)&&yes(ledger,"recorded")&&s(ledger,"decision")=="ready"&&
       key(s(ledger,"receipt"))&&key(s(ledger,"claim"))&&s(ledger,"claim")==s(v,"claim")&&
       key(s(ledger,"evidence"))&&s(ledger,"evidence")==s(v,"evidence")&&
       json_object_is_type(count,json_type_int)&&json_object_is_type(covered,json_type_int)&&
       json_object_get_int64(count)>0&&json_object_get_int64(count)==json_object_get_int64(covered));
 const bool challenged=exact(review)&&yes(review,"recorded")&&s(review,"verdict")=="issue";
 if(yes(v,"frozen")){
  if(!exact(audit)||!yes(audit,"sealed")||!yes(audit,"fresh")||json_object_get_int(get(audit,"count"))<=0)return action("block","audit-missing");
  if(!ready||!updated||!checked||!completeLedger||yes(v,"stalled")||(full&&(!reviewed||!yes(v,"planOK"))))return action("reject","not-delivered");
  if(!verified(audit,"finalChecks"))return action("reject","failed-external-checks");
  // An assessment written by the model is useful evidence, never authority.
  if(yes(v,"modelChecks")){
   // Only the offline command can attach an independently supplied, pinned project.
   J external=get(v,"independent");
   if(!external)return action("candidate","model-checks-only");
   auto expected=s(external,"spec"),task=s(v,"contractId");
   if(!full||!key(expected)||expected==spec||!key(task)||s(external,"contractId")!=task||
      s(external,"candidate")!=spec||s(external,"hash")!=finger||
      s(external,"authority")!="operator"||!yes(external,"bound"))
     return action("block","mismatched-assessment");
   J open=get(external,"open"),last=get(external,"audit");
   auto complete=[&](J r,J wanted){
    J n=get(r,"count"),p=get(r,"passed");
    return yes(r,"pass")&&json_object_is_type(n,json_type_int)&&json_object_is_type(p,json_type_int)&&
      json_object_get_int64(n)>0&&json_object_get_int64(n)>=static_cast<int64_t>(countJ(wanted))&&
      json_object_get_int64(n)==json_object_get_int64(p);
   };
   if(!yes(last,"fresh")||!complete(open,get(external,"required"))||!complete(last,get(external,"finalChecks"))||
      !checkedAgainst(open,get(external,"required"),expected)||
      !checkedAgainst(last,get(external,"finalChecks"),expected))
     return action("reject","failed-independent-checks");
   return action("accept","independently-verified");
  }
  return action("accept","verified");
 }
 const int calls=json_object_get_int(get(v,"calls")),tokens=json_object_get_int(get(v,"tokens"));
 insist(calls>=0&&tokens>=0,"meter");
 if(ready&&updated&&(!full||(checked&&reviewed&&yes(v,"planOK")))){
  if(yes(v,"stalled"))return action("stalled","no-progress-after-strategy-change");
  if(!completeLedger)return action("coverage","independent-delivery-check");
  return action("freeze","proposed");
 }
 if(full&&updated&&yes(v,"planOK")&&yes(v,"investigate")&&exact(run)&&yes(run,"sealed")&&!checked)
   return action("investigate","different-hypothesis-on-visible-failure");
 if(yes(v,"stalled"))return action("stalled","no-progress-after-strategy-change");
 if(!updated)return action("explore","discover");
 if(full&&!yes(v,"planOK"))return action("design","independent-plan");
 if(full&&yes(v,"submitted")&&!exact(run))return action("run","require-current-check");
 if(full&&checked&&!predicted)return action("forecast","independent-expectation");
 if(full&&checked&&challenged)return action(yes(v,"loop")?"alternate":"repair","review-finding");
 if(full&&checked&&!reviewed)return action("review","fresh-eyes");
 if(full&&yes(v,"loop"))return action("alternate","break-repetition");
 if(full&&yes(v,"submitted")&&!checked)return action("repair","completion-refused");
 return action("work","continue");
}
