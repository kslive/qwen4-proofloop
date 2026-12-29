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
 auto verified=[&](J receipt,const char *namespaceId){
  J wanted=get(v,namespaceId), proof=get(receipt,"checks");
  if(!exact(receipt)||!yes(receipt,"sealed")||!countJ(wanted)||countJ(proof)!=countJ(wanted))return false;
  set<string> required;
  for(size_t i=0;i<countJ(wanted);i++){
   auto id=val(json_object_array_get_idx(wanted,i));
   if(id.empty()||!required.insert(id).second)return false;
  }
  for(size_t i=0;i<countJ(proof);i++){
   auto ck=json_object_array_get_idx(proof,i);
   if(!yes(ck,"ok")||!exact(ck)||!required.erase(s(ck,"id")))return false;
  }
  return required.empty();
 };
 const bool checked=verified(run,"required");
 const bool reviewed=exact(review)&&yes(review,"recorded")&&s(review,"verdict")=="pass";
 const bool challenged=exact(review)&&yes(review,"recorded")&&s(review,"verdict")=="issue";
 if(yes(v,"frozen")){
  if(!exact(audit)||!yes(audit,"sealed")||!yes(audit,"fresh")||json_object_get_int(get(audit,"count"))<=0)return action("block","audit-missing");
  if(!ready||!updated||!checked||(full&&(!reviewed||!yes(v,"planOK"))))return action("reject","not-delivered");
  if(!verified(audit,"finalChecks"))return action("reject","failed-external-checks");
  return action("accept","verified");
 }
 const int calls=json_object_get_int(get(v,"calls")),tokens=json_object_get_int(get(v,"tokens"));
 insist(calls>=0&&tokens>=0,"meter");
 if(ready&&updated&&(!full||(checked&&reviewed&&yes(v,"planOK"))))return action("freeze","proposed");
 if(full&&updated&&yes(v,"planOK")&&yes(v,"investigate")&&exact(run)&&yes(run,"sealed")&&!checked)
   return action("investigate","different-hypothesis-on-visible-failure");
 if(yes(v,"stalled"))return action("stalled","no-progress-after-strategy-change");
 if(!updated)return action("explore","discover");
 if(full&&!yes(v,"planOK"))return action("design","independent-plan");
 if(full&&yes(v,"submitted")&&!exact(run))return action("run","require-current-check");
 if(full&&checked&&challenged)return action(yes(v,"loop")?"alternate":"repair","review-finding");
 if(full&&checked&&!reviewed)return action("review","fresh-eyes");
 if(full&&yes(v,"loop"))return action("alternate","break-repetition");
 if(full&&yes(v,"submitted")&&!checked)return action("repair","completion-refused");
 return action("work","continue");
}
