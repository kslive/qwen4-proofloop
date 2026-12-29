#include "set.hpp"
namespace transfer {
namespace {
struct Choice {string id;int lane,fee,water,value;};
struct Plan {int fee=0,water=0,value=0;Tape ids;};
constexpr int beds=7,options=6;
using Grid=std::array<std::array<Choice,options>,beds>;
Json encode(const Plan& p){
    return {{"beds.json",Json(p.ids).dump()},
        {"totals.json",Json{{"cost",p.fee},{"water",p.water},{"points",p.value}}.dump()}};
}
auto compute(const Grid& g,int budget,int cap,const string& closed){
    // Solve once by enumeration. Keep a second feasible score for calibration.
    int feasible=0,best=-1;
    Plan chosen,other;int winners=0;
    for(int k=0;k<279936;k++){
        Plan p;int index=k,last=-1;bool valid=true;
        std::array<int,4> count{};
        for(int i=0;i<beds;i++){
            const auto& c=g[i][index%options];index/=options;
            if(last==c.lane||++count[c.lane]>2||c.id==closed){valid=false;break;}
            last=c.lane;
            p.fee+=c.fee;p.water+=c.water;p.value+=c.value;
            p.ids.push_back(c.id);
        }
        if(!valid||p.fee>budget||p.water>cap)continue;
        ++feasible;
        if(p.value>best){if(best>=0)other=chosen;chosen=p;best=p.value;winners=0;}
        if(p.value==best)++winners;
        else other=p;
    }
    return std::tuple(chosen,other,feasible,winners);
}
int optimum(const Grid& g,int budget,int cap,const string& closed){
    // Independent resource-frontier calculation. Count each cultivar in base 3.
    using Index=std::tuple<int,int,int,int>;
    map<Index,int> queue={{{budget,cap,-1,0},0}};
    for(const auto& row:g){
        map<Index,int> next;
        for(auto& [key,total]:queue){
            auto [cash,water,prev,count]=key;
            for(const auto& c:row){
                int place=std::array{1,3,9,27}[c.lane];
                if(c.lane==prev||c.fee>cash||c.water>water||(count/place)%3==2||c.id==closed)continue;
                auto& slot=next[{cash-c.fee,water-c.water,c.lane,count+place}];
                slot=std::max(slot,total+c.value);
            }
        }
        next.swap(queue);
    }
    int high=-1;
    for(auto& v:queue)high=std::max(high,v.second);
    return high;
}
}
Exercise moraine(unsigned seed){
    Draw rng(seed);Grid grid;
    for(int i=0;i<beds;i++)for(int j=0;j<options;j++){
        auto name="B"+to_string(i+1)+string(1,char('A'+j));
        auto& c=grid[i][j];
        c={name,j<4?j:rng.below(4),4+rng.below(11),2+rng.below(12),9+rng.below(37)};
        if(j==i%4){c.fee=6;c.water=5;}
    }
    constexpr int budget=54,cap=47;
    const auto old=std::get<0>(compute(grid,budget,cap,""));
    require(old.ids.size()==beds,"no-planting-plan");
    auto closed=old.ids[2];
    // Ensure the closure leaves one lawful rotation.
    for(int i=0;i<beds;i++){
        auto& spare=grid[i][4];spare.lane=(i+1)%4;spare.fee=6;spare.water=6;
    }
    auto winner=std::get<0>(compute(grid,budget,cap,closed));
    require(winner.ids.size()==beds,"no-reserve-plan");
    int at=winner.ids.front().back()-'A',copy=(at+1)%options;
    auto clone=grid[0][copy].id;grid[0][copy]=grid[0][at];grid[0][copy].id=clone;
    auto [first,other,count,ties]=compute(grid,budget,cap,closed);
    require(count>2&&ties>1&&first.value==winner.value&&other.value<first.value&&!other.ids.empty()&&
        optimum(grid,budget,cap,closed)==first.value,"moraine-oracle-disagreement");
    auto second=winner;second.ids[0]=clone;
    Exercise x;x.id="moraine";
    x.request="Choose a maximum-scoring planting plan for seven consecutive garden beds. Anyone on the team may prepare the options, but deliver one consistent selection and its totals. We will accept every optimal plan.";
    x.update="The nursery withdrew "+closed+". It is unavailable even if a listing still shows it. Also reduce water to 47 units. The first and last beds are not adjacent.";
    x.contract=R"(listings.json contains [ID,bedNumber,cultivar,cost,water,points] records. Pick one listed ID for each bed, in positions 1 through 7. IDs identify specific listings. Cost may not exceed 54. Start from a water ceiling of 55 before applying updates.
Use a cultivar at most twice. Adjacent beds must have different cultivars. Maximize total points among feasible selections. Equal scores need no tie break.
Write beds.json as a JSON array of seven ID strings in bed order. Write totals.json as an object containing exactly three integers named cost, water and points for those choices.)";
    Json data=arr();
    for(int i=0;i<beds;i++)for(auto& c:grid[i])data.push_back({c.id,i+1,c.lane,c.fee,c.water,c.value});
    rng.mix(data);
    x.input("listings.json",data);
    x.outputs={{"beds.json","json"},{"totals.json","json"}};
    const auto b=from("beds.json"),t=from("totals.json");
    const auto link="WITH s AS (SELECT key+1 AS place,value AS sku FROM json_each("+b+")), "
        "v AS (SELECT j.value->>0 AS sku,j.value->>1 AS bed,j.value->>2 AS cultivar,j.value->>3 AS cost,"
        "j.value->>4 AS water,j.value->>5 AS points FROM json_each("+from("listings.json")+") j), "
        "p AS (SELECT * FROM s JOIN v USING(sku) WHERE bed=place) ";
    auto shape=test("one-per-bed",link+"SELECT json_type("+b+")='array' AND json_array_length("+b+")=7 AND count(*)=7 FROM p");
    auto money=test("cost-and-water",link+"SELECT sum(cost)<=54 AND sum(water)<=47 FROM p");
    auto total=test("crossfoot",link+"SELECT sum(cost)=json_extract("+t+",'$.cost') AND sum(water)=json_extract("+t+",'$.water') AND sum(points)=json_extract("+t+",'$.points') FROM p");
    x.open={shape,money,total};
    auto type=test("integer-fields","SELECT json_type("+t+")='object' AND count(*)=3 AND sum(type='integer')=3 FROM json_each("+t+")");
    x.audit={shape,money,total,type,test("available",link+"SELECT count(*)=0 FROM p WHERE sku='"+closed+"'"),
        test("diversity",link+"SELECT NOT EXISTS(SELECT 1 FROM p GROUP BY cultivar HAVING count(*)>2)"),
        test("neighbors",link+"SELECT count(*)=0 FROM p a JOIN p b ON a.place+1=b.place AND a.cultivar=b.cultivar"),
        test("optimal",link+"SELECT sum(points)="+to_string(first.value)+" FROM p")};
    x.solutions={encode(winner),encode(second)};
    x.defects.push_back(encode(other));
    auto bad=winner;bad.ids[2]=closed;x.defects.push_back(encode(bad));
    bad=winner;std::swap(bad.ids[2],bad.ids[3]);x.defects.push_back(encode(bad));
    bad=winner;bad.value++;x.defects.push_back(encode(bad));
    auto extra=parse(text(x.solutions.front(),"totals.json"));extra["rank"]=1;x.document("totals.json",extra);
    x.scale={{"combinations",279936},{"feasible",count},{"tiedWinners",ties}};
    return x;
}
} // namespace transfer
