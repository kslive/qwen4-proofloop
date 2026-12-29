#include "set.hpp"
namespace transfer {
namespace {
string route_name(int i){return "/exhibit/"+pad(i,2);}
}
Exercise spindle(unsigned seed){
    Draw rng(seed);Exercise x;x.id="spindle";
    x.request="Migrate the links in guide.md and index.md for an exhibition relaunch. Make the smallest possible text changes, leave an already correct document alone and prepare a machine-readable review log. Do not fetch any destinations.";
    x.update="Leave complete cycle chains unchanged, including paths leading into a cycle. Record each unresolved occurrence. Treat the archived catalog heading and its entire section as protected through the next level-two heading. Only guide.md and index.md are migration targets. license.txt is already final.";
    x.contract=R"(Use redirects.json as an exact, case-sensitive map of local paths. Follow replacements to the first path absent from the map. A repeated path anywhere in a traversal is a cycle. Preserve the entire original query or fragment suffix starting at the first ? or #. No decoding or normalization.
Only Markdown inline links of the form [label](destination) are eligible. Labels and destinations have no spaces, nested delimiters or escaping. Ignore images (a preceding exclamation mark), absolute URLs, inline code delimited by a single backtick, and whole fenced code blocks delimited by lines starting with three backticks. Protected sections start at the literal heading ## Archived catalog and end immediately before the next line starting with ## followed by a space. Headings inside a code block have no effect.
Except for eligible destinations, preserve every byte, including trailing spaces, blank lines, line breaks, final newline and the full license.txt. Leave routes absent from the map untouched.
Write audit.json as an array of [file,lineNumber,oldDestination,newDestination]. Include only eligible links whose path exists in the map. For a cycle use JSON null for newDestination. Count source lines from 1, use full destinations including suffixes, sort by filename then line number then left-to-right within the line.)";
    Json mapfile=obj();
    Tape values;
    for(int i=1;i<=16;i++)values.push_back(route_name(i));
    rng.mix(values);
    for(int i=0;i<5;i++)mapfile[values[i]]=values[i+1];
    mapfile[values[5]]="/new/terrace";
    mapfile[values[6]]=values[7];mapfile[values[7]]=values[8];mapfile[values[8]]=values[7];
    mapfile[values[9]]=values[9];mapfile[values[10]]=values[11];mapfile[values[11]]="/new/cabin";
    mapfile[values[12]]="/new/floor";
    x.input("redirects.json",mapfile);
    string original,migrated,rawBad,oneHop,allCycles;
    int row=0;
    Json audit=arr(),shortLog=arr();
    auto line=[&](string a,string b="",string c="",string d=""){
        ++row;
        original+=a+"\n";migrated+=(b.empty()?a:b)+"\n";rawBad+=(c.empty()?(b.empty()?a:b):c)+"\n";
        oneHop+=(d.empty()?(b.empty()?a:b):d)+"\n";
    };
    auto eligible=[&](string prefix,int index,string suffix,string end=""){
        auto src=values[index]+suffix;
        string target=(index<=5?"/new/terrace":index==12?"/new/floor":"/new/cabin")+suffix;
        const bool cycle=index>=6&&index<=9,change=index<=12;
        auto decorate=[&](string dest){return prefix+"[map]("+dest+")"+end;};
        line(decorate(src),decorate(cycle||!change?src:target),"",decorate(change?text(mapfile,values[index])+suffix:src));
        if(change){
            audit.push_back({"guide.md",row,src,cycle?Json(nullptr):Json(target)});
            if(!cycle)shortLog.push_back(audit.back());
        }
    };
    line("# Tour notes "+to_string(10+rng.below(80)));
    line("");
    eligible("East  ",0,"?ref=map#start","  ");
    string a=values[10]+"#view",b=values[7]+"?x=8",c=values[2]+"#A?B";
    auto format=[](string first,string second,string third){
        return "* [visit]("+first+") [print]("+second+") and [more]("+third+").";
    };
    line(format(a,b,c),format("/new/cabin#view",b,"/new/terrace#A?B"),"",format(values[11]+"#view",values[8]+"?x=8",values[3]+"#A?B"));
    for(auto& d:Json::array({Json::array({a,"/new/cabin#view"}),Json::array({b,nullptr}),Json::array({c,"/new/terrace#A?B"})})){
        audit.push_back({"guide.md",row,d[0],d[1]});
        if(!d[1].is_null())shortLog.push_back(audit.back());
    }
    eligible("Unlisted ",14,"");
    line("![stamp]("+values[12]+") `[map]("+values[0]+")`  ");
    line("```markdown");line("## Archived catalog");line("[map]("+values[1]+")");line("```");
    eligible("\t",6,"#box");
    line("## Archived catalog");
    line("[legacy]("+values[0]+")","","[legacy](/new/terrace)");
    line("### Older");
    line("[legacy]("+values[5]+")  ");
    line("## Current");
    for(auto i:{9,11,0,10,5,12,8,7}){
        auto prefix="`[copy]("+values[4]+")` [online](https://example.invalid"+values[i]+") ";
        eligible(prefix,i,rng.below(2)?"?lang=en":"#room","  ");
    }
    line("");
    line("[legacy](/EXHIBIT/01) [panel]("+values[5]+"/part)");
    line("---");
    // A second method verifies every recorded terminal path and unresolved chain.
    for(const auto& event:audit){
        auto url=str(event[2]);auto split=url.find_first_of("?#");
        string path=url.substr(0,split),suffix=split==string::npos?"":url.substr(split);
        set<string> visited;
        while(has(mapfile,path)&&visited.insert(path).second)path=text(mapfile,path);
        require(has(mapfile,path)?event[3].is_null():event[3]==path+suffix,"spindle-oracle-disagreement");
    }
    string index="# Index\r\n\r\n[map](/new/floor#entry)  \r\n![old]("+values[1]+")\r\nLast line";
    string license="Public demonstration  \r\n\r\n\tPreserve [reference]("+values[1]+") exactly.\r\n";
    x.outputs={{"guide.md","text"},{"index.md","text"},{"license.txt","text"},{"audit.json","json"}};
    x.initial={{"guide.md",original},{"index.md",index},{"license.txt",license}};
    x.solutions={Json{{"guide.md",migrated},{"index.md",index},{"license.txt",license},{"audit.json",audit.dump()}}};
    const auto j=from("audit.json"),g=from("guide.md");
    x.open={test("audit-shape","SELECT json_type("+j+")='array' AND json_array_length("+j+")>0 AND NOT EXISTS(SELECT 1 FROM json_each("+j+") WHERE type<>'array' OR json_array_length(value)<>4)"),
        test("changed-destinations","SELECT instr("+g+",'/new/terrace')>0 AND instr("+g+",'/new/cabin')>0 AND instr("+g+",'/new/floor')>0"),
        test("line-count","SELECT length("+g+")-length(replace("+g+",char(10),''))="+to_string(row))};
    x.audit={equal_to("guide-content","guide.md",migrated),equal_to("frozen-license","license.txt",license),
        equal_to("index-bytes","index.md",index),equal_to("route-log","audit.json",audit)};
    x.defect("guide.md",rawBad);x.defect("guide.md",oneHop);
    x.defect("guide.md",trim(migrated));x.defect("index.md",index+"\n");
    x.defect("license.txt",trim(license));x.document("audit.json",shortLog);
    auto reordered=audit;std::swap(reordered[1],reordered[2]);x.document("audit.json",reordered);
    x.scale={{"lines",row},{"auditedOccurrences",audit.size()},{"redirects",mapfile.size()},{"protectedFiles",2}};
    return x;
}
} // namespace transfer
