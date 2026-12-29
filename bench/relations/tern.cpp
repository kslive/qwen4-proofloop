#include "cases.hpp"
namespace relationships {
namespace {
// A capacity-constrained placement, checked by synchronous and asynchronous
// proposals. Every active candidate has a strict ordered list.
struct Roster {
    int id,rank;
    vector<int> wants;
    bool withdrawn;
};
struct School {
    int cap;
    vector<int> priority;
};
struct Season {
    vector<Roster> people;
    vector<School> courses;
    bool above(int j,int a,int b,int fault=0)const{
        auto& course=courses.at(j);
        auto rank=[&](int i){
            const auto& p=people.at(i);
            bool boosted=std::find(course.priority.begin(),course.priority.end(),i)!=course.priority.end();
            return std::tuple(fault==1?false:!boosted,-p.rank,fault==2?-p.id:p.id);
        };
        return rank(a)<rank(b);
    }
    vector<int> eligible(int i,int fault=0)const{
        const auto& p=people.at(i);
        if(p.withdrawn&&fault!=3)return {};
        vector<int> a;
        for(auto j:p.wants)if(courses[j].cap>0&&std::find(a.begin(),a.end(),j)==a.end())a.push_back(j);
        return a;
    }
    vector<int> assign(bool rounds,int fault=0)const{
        vector<int> cursor(people.size(),0),assigned(people.size(),-1);
        vector<vector<int>> seats(courses.size());
        if(rounds){
            for(;;){
                bool sent=false;
                for(size_t i=0;i<people.size();++i)if(assigned[i]<0){
                    auto list=eligible(int(i),fault);
                    if(cursor[i]==int(list.size()))continue;
                    seats[list[cursor[i]++]].push_back(int(i));sent=true;
                }
                if(!sent)break;
                for(size_t j=0;j<courses.size();++j){
                    auto& q=seats[j];
                    std::sort(q.begin(),q.end(),[&](int a,int b){return above(int(j),a,b,fault);});
                    if(fault==4)for(auto i:q)if(assigned[i]!=-1)cursor[i]=int(eligible(i,fault).size());
                    for(auto i:q)assigned[i]=-1;
                    if(int(q.size())>courses[j].cap)q.resize(courses[j].cap);
                    for(auto i:q)assigned[i]=int(j);
                }
            }
        }else{
            std::queue<int> pending;
            for(int i=int(people.size())-1;i>=0;--i)pending.push(i);
            while(!pending.empty()){
                auto i=pending.front();pending.pop();
                auto list=eligible(i);
                if(cursor[i]==int(list.size()))continue;
                int j=list[cursor[i]++];
                auto& q=seats[j];q.push_back(i);assigned[i]=j;
                if(int(q.size())>courses[j].cap){
                    auto last=std::max_element(q.begin(),q.end(),[&](int left,int right){return above(j,left,right);});
                    assigned[*last]=-1;pending.push(*last);q.erase(last);
                }
            }
            // No applicant must prefer an available place, or a place
            // where the course prefers this applicant to an incumbent.
            for(size_t i=0;i<people.size();++i)for(int j:eligible(int(i))){
                if(assigned[i]==j)break;
                require(int(seats[j].size())==courses[j].cap,"unfilled-preference");
                for(int k:seats[j])require(above(j,k,int(i)),"blocking-pair");
            }
        }
        return assigned;
    }
    Json render(const vector<int>& assignment,int fault=0)const{
        Json places=arr(),unplaced=arr(),rosters=arr();
        for(size_t i=0;i<people.size();++i){
            if(assignment[i]>=0){
                auto list=eligible(int(i),fault);
                auto pos=std::find(list.begin(),list.end(),assignment[i]);
                require(pos!=list.end(),"foreign-assignment");
                places.push_back(Json::array({people[i].id,assignment[i]+1,1+int(pos-list.begin())}));
            }else if(!people[i].withdrawn||fault==5)unplaced.push_back(people[i].id);
        }
        for(size_t j=0;j<courses.size();++j){
            vector<int> group;
            for(size_t i=0;i<people.size();++i)if(assignment[i]==int(j))group.push_back(int(i));
            if(fault!=6)std::sort(group.begin(),group.end(),[&](int a,int b){return above(int(j),a,b,fault);});
            for(int& i:group)i=people[i].id;
            rosters.push_back(Json::array({j+1,courses[j].cap-int(group.size()),group}));
        }
        return {{"placements.json",places.dump()},{"courses.json",rosters.dump()},{"waiting.json",unplaced.dump()}};
    }
};
}
Case tern(unsigned seed){
    Case t;t.id="tern";
    t.request="Rebuild the assignment of volunteers to limited-capacity workshops from the application and course exports. Create an assignment receipt, a roster for each workshop and one waiting list. Follow the applicant-proposing process to completion.";
    t.update="Remove withdrawn applicants entirely. Drop closed workshops (zero capacity) and later duplicate choices from a preference list before calculating the position of an assignment. A displaced applicant continues with the next untried choice.";
    t.contract=R"(Read people.json rows [person,score,withdrawn,choices] and workshops.json rows [workshop,capacity,priorityPeople]. Both exports are shuffled. All IDs are positive integers. A true withdrawn flag removes the person even if a workshop lists them as a priority. The order of choices is best first. Eligible applicants with no choices still belong on the waiting list.
Initially all workshops are empty. In each round each active person with no place applies to the next workshop on their cleaned list, at most once per workshop. Each workshop retains up to its capacity from its current roster and the new proposals combined, releasing everyone else. First prefer any member of its priorityPeople set to any nonmember, then larger score, then smaller numeric person ID. The order within priorityPeople has no significance. When no more proposals are possible, all tentative assignments become final.
Write placements.json as [person,workshop,position] rows by ascending person ID. Position is one-based in that person's cleaned list. Write courses.json as [workshop,freeSeats,people] rows by ascending workshop ID. Include all workshops, even closed and empty ones. The people array contains the final person IDs in workshop preference order. Write waiting.json as a strictly increasing array of active person IDs with no assignment.)";
    Draw r(seed^0xfbc11c02u);Season league;
    Json people=arr(),workshops=arr();
    constexpr int n=476, m=32;
    int withdrawn=0;
    for(int i=0;i<n;++i){
        Roster p{100+i*2,r.below(12),{},r.below(13)==0};
        withdrawn+=int(p.withdrawn);
        int size=i%67==0?0:4+r.below(10);
        vector<int> ids;
        for(int k=0;k<size;++k){
            int pref=k==1&&i%7==0?p.wants.front():k<3?r.below(10):r.below(m);
            ids.push_back(pref+1);p.wants.push_back(pref);
        }
        league.people.push_back(p);people.push_back(Json::array({p.id,p.rank,p.withdrawn,ids}));
    }
    int seats=0;
    for(int j=0;j<m;++j){
        School c{(j==3||j==20)?0:8+r.below(11),{}};
        vector<int> ids;
        for(int i=0;i<n;++i)if(r.below(8)==0)c.priority.push_back(i);
        r.mix(c.priority);
        for(int i:c.priority)ids.push_back(league.people.at(i).id);
        league.courses.push_back(c);seats+=c.cap;
        workshops.push_back(Json::array({j+1,c.cap,ids}));
    }
    r.mix(people);r.mix(workshops);
    t.input("people.json",people);t.input("workshops.json",workshops);
    auto result=league.assign(true);
    require(result==league.assign(false),"proposal-orders-disagree");
    auto truth=league.render(result);
    t.outputs={{"placements.json","json"},{"courses.json","json"},{"waiting.json","json"}};
    t.open=Json::array({test("one-roster-each","SELECT json_array_length("+from("courses.json")+")=32"),
        test("places","SELECT json_array_length("+from("placements.json")+")>0"),
        test("waiting","SELECT json_type("+from("waiting.json")+")='array'")});
    t.audit=Json::array({equal_to("winners","placements.json",parse(text(truth,"placements.json"))),
        equal_to("rosters","courses.json",parse(text(truth,"courses.json"))),
        equal_to("remaining","waiting.json",parse(text(truth,"waiting.json")))});
    t.solutions={truth};
    int f=0;
    for(const string name:{"ignore-priority","reverse-tie","miss-withdrawal","displaced-never-returns","put-withdrawn-on-waitlist","sort-by-id"}){
        ++f;auto bad=league.render(league.assign(true,f),f);
        if(!same(bad,truth))t.mutate(name,bad);
    }
    auto ranks=parse(text(truth,"placements.json"));ranks[0][2]=0;
    auto bad=truth;bad["placements.json"]=ranks.dump();t.mutate("zero-based-position",bad);
    t.scale={{"applicants",n},{"withdrawn",withdrawn},{"courses",m},{"seats",seats},
        {"assigned",parse(text(truth,"placements.json")).size()}};
    return t;
}
}
