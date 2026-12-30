#include "game/campaign.hpp"
#include "game/world_battle.hpp"
#include "game/campaign_actions.hpp"
#include "game/catalog.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <deque>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>
#if __ARM_NEON
#include <arm_neon.h>
#endif

namespace game::campaign {
namespace {
using V = json::Value;
using O = V::Object;
using A = V::Array;
// Builds the message only on failure; most messages are literals.
template <class Message> void require(bool ok, const Message &message) { if (!ok) throw std::runtime_error(message); }
V number(int v) { return V(static_cast<double>(v)); }
V optionalId(const std::optional<Id>& v) { return v ? V(*v) : V(nullptr); }
V optionalInt(const std::optional<int>& v) { return v ? number(*v) : V(nullptr); }
std::optional<Id> readOptionalId(const V& v) { return v.isNull() ? std::nullopt : std::optional<Id>(v.asString()); }
std::optional<int> readOptionalInt(const V& v) { return v.isNull() ? std::nullopt : std::optional<int>(v.asInt()); }
template<class C> V strings(const C& values) { A a; for (const auto& v : values) a.emplace_back(v); return V(std::move(a)); }
std::vector<Id> readStrings(const V& v) { std::vector<Id> a; for (const auto& x : v.asArray()) a.push_back(x.asString()); return a; }
V ints(const std::vector<int>& values) { A a; for (int v : values) a.push_back(number(v)); return V(std::move(a)); }
// Builds an object by moving its values; an initializer list would copy each one.
struct Field { const char* key; V value; };
template<std::size_t N> O fields(Field (&&list)[N]) { O o; for(auto& field:list)o.emplace(field.key,std::move(field.value)); return o; }
std::vector<int> readInts(const V& v) { std::vector<int> a; for (const auto& x : v.asArray()) a.push_back(x.asInt()); return a; }
V intMap(const std::map<Id, int>& values) { O o; for (const auto& [k,v] : values) o.emplace(k,number(v)); return V(std::move(o)); }
std::map<Id,int> readIntMap(const V& v) { std::map<Id,int> o; for (const auto& [k,x] : v.asObject()) o.emplace(k,x.asInt()); return o; }
// Marks are written by name and read back to numbers (marks.hpp); a name the
// mark table lacks is refused.
V intMap(const Marks& values) { O o; for (const auto& [k,v] : values) o.emplace(k.name(),number(v)); return V(std::move(o)); }
V strings(const MarkSet& values) { A a; for (const auto key : values) a.emplace_back(key.name()); return V(std::move(a)); }
Marks readMarks(const V& v) { Marks marks; for (const auto& [k,x] : v.asObject()) marks[parseMark(k)]=x.asInt(); return marks; }
MarkSet readMarkSet(const V& v) { MarkSet set; for (const auto& x : v.asArray()) require(set.insert(parseMark(x.asString())), "Duplicate set value"); return set; }
std::uint64_t readCounter(const V& v) {
    const auto& text=v.asString(); std::uint64_t n=0;
    require(!text.empty() && (text.size()==1 || text.front()!='0'), "Invalid decimal counter");
    const auto [end, ec]=std::from_chars(text.data(),text.data()+text.size(),n);
    require(ec==std::errc{} && end==text.data()+text.size(), "Invalid decimal counter"); return n;
}
// Appends text with JSON's escapes, without quotes.
// The length of the text's longest start needing no escape: no byte below 32,
// no quote, no backslash. NEON checks sixteen bytes at a time; every planning
// key escapes the whole position's text, so this scan is a hot loop.
std::size_t plainPrefix(std::string_view text) {
    std::size_t at=0;
#if __ARM_NEON
    const auto space=vdupq_n_u8(32),quote=vdupq_n_u8('"'),backslash=vdupq_n_u8('\\');
    for (;at+16<=text.size();at+=16) {
        const auto bytes=vld1q_u8(reinterpret_cast<const std::uint8_t*>(text.data()+at));
        const auto special=vorrq_u8(vcltq_u8(bytes,space),vorrq_u8(vceqq_u8(bytes,quote),vceqq_u8(bytes,backslash)));
        if (vmaxvq_u8(special)!=0) break;
    }
#endif
    for (;at<text.size();++at) {
        const unsigned char c=text[at];
        if (c<32 || c=='"' || c=='\\') break;
    }
    return at;
}
// Almost all text holds nothing to escape, so it is appended in whole runs.
void appendEscaped(std::string& out,std::string_view text) {
    static constexpr char hex[]="0123456789abcdef";
    while (true) {
        const auto plain=plainPrefix(text);
        out.append(text.data(),plain);
        if (plain==text.size()) return;
        const unsigned char c=text[plain];
        if (c<32) { out+="\\u00"; out+=hex[c>>4]; out+=hex[c&15]; }
        else { out+='\\'; out+=static_cast<char>(c); }
        text.remove_prefix(plain+1);
    }
}
void writeString(std::string& out,std::string_view text) { out+='"'; appendEscaped(out,text); out+='"'; }
// A mark by its name: base, then separator and argument.
void writeString(std::string& out,const MarkKey& key) {
    out+='"'; appendEscaped(out,markName(key.base()));
    if(key.hasArgument()) { out+=markSeparator(key.base()); appendEscaped(out,key.argument()); }
    out+='"';
}
void writeJson(std::string& out,const V& v) {
    if (v.isNull()) out+="null";
    else if (v.isBool()) out+=v.asBool()?"true":"false";
    else if (v.isNumber()) {
        const double d=v.asNumber(); require(std::isfinite(d),"JSON numbers must be finite");
        if (d==0) { out+='0'; return; }
        char buffer[64]; const auto [end,ec]=std::to_chars(buffer,buffer+sizeof(buffer),d,std::chars_format::general,std::numeric_limits<double>::max_digits10);
        require(ec==std::errc{},"Cannot format JSON number"); out.append(buffer,end);
    } else if (v.isString()) writeString(out,v.asString());
    else if (v.isArray()) { out+='['; bool first=true; for (const auto& x:v.asArray()) { if (!first) out+=','; first=false; writeJson(out,x); } out+=']'; }
    else { out+='{'; bool first=true; for (const auto& [k,x]:v.asObject()) { if (!first) out+=','; first=false; writeString(out,k); out+=':'; writeJson(out,x); } out+='}'; }
}
void validateJsonNumbers(const V& value) {
    if(value.isNumber()) {require(std::isfinite(value.asNumber()),"JSON numbers must be finite");return;}
    if(value.isNull() || value.isBool() || value.isString())return;
    if(value.isArray()) {for(const auto& item:value.asArray())validateJsonNumbers(item);return;}
    for(const auto& [key,item]:value.asObject())validateJsonNumbers(item);
}
V definitionJson(const Definition& d) {
    O factions; for (const auto& [k,f]:d.factions) factions.emplace(k,V(O{{"id",V(f.id)},{"display_name",V(f.displayName)},{"home_country",strings(f.homeCountry)},{"home_country_known",V(f.homeCountryKnown)},{"dormant",V(f.dormant)}}));
    return V(O{{"scenario_id",V(d.scenarioId)},{"geography",d.geography},{"rules",d.rules},{"factions",V(std::move(factions))},{"turn_order",strings(d.turnOrder)},{"players",strings(d.players)},{"start_year",number(d.startYear)},{"start_month",number(d.startMonth)},{"calendar_rounds",number(d.calendarRounds)}});
}
std::shared_ptr<const IndexedGeography> indexGeography(const V::Object& nodes,const NameTable<ZoneKind>& zones) {
    auto index=std::make_shared<IndexedGeography>();
    // The node object lists zones by name, which is zone number order.
    index->land.reserve(nodes.size());
    index->nodes.reserve(nodes.size());
    for(const auto& [id,node]:nodes) {
        const auto* type=node.find("type");
        const bool land=type && type->isString() && type->asString()=="land";
        index->land.push_back(land);
        if(land)index->landZones.push_back(ZoneId::fromIndex(index->nodes.size()));
        index->nodes.push_back(node);
    }
    index->neighbors.resize(nodes.size());
    index->edges.resize(nodes.size());
    for(std::size_t at=0;at<index->nodes.size();++at) {
        // Some catalog-free state fixtures deliberately omit physical edges.
        // Preserve their validation/late-error behavior rather than inventing
        // an empty map or imposing an additional definition requirement.
        const auto* neighbors=index->nodes[at].find("neighbors");
        if(!neighbors || !neighbors->isArray()) return nullptr;
        auto& adjacent=index->neighbors[at];
        auto& firstEdges=index->edges[at];
        adjacent.reserve(neighbors->asArray().size());
        for(const auto& edge:neighbors->asArray()) {
            if(!edge.isObject()) return nullptr;
            const auto* neighbor=edge.find("neighbor_id");
            if(!neighbor || !neighbor->isString()) return nullptr;
            const auto found=zones.find(neighbor->asString());
            if(!found) return nullptr;
            adjacent.push_back(*found);
            if(std::none_of(firstEdges.begin(),firstEdges.end(),[&](const auto& known){return known.first==*found;}))
                firstEdges.emplace_back(*found,&edge);
        }
    }
    index->hopDistances.assign(nodes.size(),std::vector<int>(nodes.size(),-1));
    for(std::size_t origin=0;origin<nodes.size();++origin) {
        auto& distances=index->hopDistances[origin];
        distances[origin]=0;
        std::deque<std::size_t> pending{origin};
        while(!pending.empty()) {
            const auto from=pending.front(); pending.pop_front();
            for(const auto to:index->neighbors[from]) if(distances[to.index()]<0) {
                distances[to.index()]=distances[from]+1;
                pending.push_back(to.index());
            }
        }
    }
    return index;
}
// A list of nations as their names, in number order, which is name order.
template<class C> V nationNames(const NameTable<NationKind>& nations,const C& values) { A a; for(const auto nation:values)a.emplace_back(nations.name(nation)); return V(std::move(a)); }
V politicsJson(const Names& names,const PoliticalState& p) {
    const auto& zones=names.zones; const auto& nations=names.nations;
    O attacks, pending, capitals;
    for(const auto& [id,capital]:p.capitals)capitals.emplace(nations.name(id),V(zones.name(capital)));
    for(const auto& [id,actors]:p.attackedWarlords)attacks.emplace(nations.name(id),nationNames(nations,actors));
    for(const auto& [id,value]:p.pending)pending.emplace(id,value);
    return V(fields({{"chinese_truce",V(p.chineseTruce)}, {"truce_permanently_ended",V(p.trucePermanentlyEnded)},
        {"foreign_china_war_pending",V(p.foreignChinaWarPending)}, {"truce_offer_pending",V(p.truceOfferPending)},
        {"china_invader",p.chinaInvader?V(nations.name(*p.chinaInvader)):V(nullptr)}, {"attacked_warlords",V(std::move(attacks))},
        {"alignment_queue",nationNames(nations,p.alignmentQueue)}, {"capitals",V(std::move(capitals))},
        {"surrendered",nationNames(nations,p.surrendered)}, {"evolution_awarded",nationNames(nations,p.evolutionAwarded)},
        {"pending",V(std::move(pending))}}));
}
// Nations read by name: one, an optional one, and a set that may not repeat one.
NationId readNation(const NameTable<NationKind>& nations,const V& v) { return nations.number(v.asString()); }
std::optional<NationId> readOptionalNation(const NameTable<NationKind>& nations,const V& v) { return v.isNull()?std::nullopt:std::optional<NationId>(nations.number(v.asString())); }
NumberSet<NationId> readNationSet(const NameTable<NationKind>& nations,const V& v) {
    NumberSet<NationId> out; for(const auto& x:v.asArray())require(out.insert(nations.number(x.asString())).second,"Duplicate set value"); return out;
}
PoliticalState readPolitics(const Names& names,const V& v) {
    const auto& zones=names.zones; const auto& nations=names.nations;
    PoliticalState p;
    p.chineseTruce=v.require("chinese_truce").asBool();p.trucePermanentlyEnded=v.require("truce_permanently_ended").asBool();
    p.foreignChinaWarPending=v.require("foreign_china_war_pending").asBool();p.truceOfferPending=v.require("truce_offer_pending").asBool();
    p.chinaInvader=readOptionalNation(nations,v.require("china_invader"));
    for(const auto& [id,actors]:v.require("attacked_warlords").asObject())p.attackedWarlords.emplace(nations.number(id),readNationSet(nations,actors));
    for(const auto& x:v.require("alignment_queue").asArray())p.alignmentQueue.push_back(readNation(nations,x));
    for(const auto& [id,x]:v.require("capitals").asObject())p.capitals.emplace(nations.number(id),zones.number(x.asString()));
    p.surrendered=readNationSet(nations,v.require("surrendered"));p.evolutionAwarded=readNationSet(nations,v.require("evolution_awarded"));
    p.pending=v.require("pending").asObject();return p;
}
V decisionJson(const Decision& d) { A options; for (const auto& a:d.options) options.push_back(actionJson(a)); return V(fields({{"id",V(d.id)},{"kind",V(d.kind)},{"nation",V(d.nation)},{"reaction",V(d.reaction)},{"continuation",V(d.continuation)},{"options",V(std::move(options))}})); }
Decision readDecision(const V& v) { Decision d; d.id=v.require("id").asString(); d.kind=v.require("kind").asString(); d.nation=v.require("nation").asString(); d.reaction=v.require("reaction").asBool(); d.continuation=v.require("continuation").asString(); for(const auto& a:v.require("options").asArray())d.options.push_back(actionFromJson(a)); return d; }
V chanceJson(const ChanceRequest& c) { A dice; for(const auto& d:c.dice) { std::vector<int> faces(d.rerollFaces.begin(),d.rerollFaces.end()); dice.emplace_back(fields({{"sides",number(d.sides)},{"modifier",number(d.modifier)},{"reroll_faces",ints(faces)},{"max_rerolls",number(d.maxRerolls)}})); } return V(fields({{"id",V(c.id)},{"purpose",V(c.purpose)},{"nation",V(c.nation)},{"continuation",V(c.continuation)},{"dice",V(std::move(dice))}})); }
ChanceRequest readChance(const V& v) { ChanceRequest c; c.id=v.require("id").asString(); c.purpose=v.require("purpose").asString(); c.nation=v.require("nation").asString(); c.continuation=v.require("continuation").asString(); for(const auto& x:v.require("dice").asArray()) { DieSpec d; d.sides=x.require("sides").asInt(); d.modifier=x.require("modifier").asInt(); d.maxRerolls=x.require("max_rerolls").asInt(); auto faces=readInts(x.require("reroll_faces")); d.rerollFaces={faces.begin(),faces.end()}; require(d.rerollFaces.size()==faces.size(),"Duplicate reroll face"); c.dice.push_back(std::move(d)); } return c; }

// The canonical text of State::toJson without building the JSON tree first.
// Objects list their keys in the sorted order canonicalJson gives a JSON
// object; integers print as canonicalJson prints them as numbers.
//
// The same walk also writes the position in a compact binary form, which
// State::planningKey digests (KeyWriter below): every helper here has a text
// version, on std::string, and a binary one, so both forms always cover the
// same fields.
// An object's first key opens it; each later key follows a comma.
template<std::size_t N> void writeKey(std::string& out,const char (&key)[N],bool first=false) { out+=first?'{':','; out+='"'; out.append(key,N-1); out.append("\":",2); }
void writeInt(std::string& out,int value) { char buffer[16]; const auto end=std::to_chars(buffer,buffer+sizeof(buffer),value).ptr; out.append(buffer,end); }
void writeBool(std::string& out,bool value) { out+=value?"true":"false"; }
// Names of numbered kinds, by name in the text.
void writeZone(std::string& out,const NameTable<ZoneKind>& zones,ZoneId zone) { writeString(out,zones.name(zone)); }
void writeNation(std::string& out,const NameTable<NationKind>& nations,NationId nation) { writeString(out,nations.name(nation)); }
void writeUnitType(std::string& out,const State& s,UnitTypeId type) { writeString(out,unitTypeName(s,type)); }
void writeFacilityType(std::string& out,const State& s,FacilityTypeId type) { writeString(out,facilityTypeName(s,type)); }
void writeBuildType(std::string& out,const State& s,BuildType type) { writeString(out,buildTypeName(s,type)); }
void writeTechnology(std::string& out,const State& s,TechnologyId technology) { writeString(out,technologyName(s,technology)); }

// The binary form, which the planning key digests. Every value starts with a tag byte, text carries its
// length, and containers are closed, so two positions give the same bytes
// exactly when they give the same text. It leaves out what the text spells
// for a reader: field names, which the walk writes in a fixed order, quotes
// and escapes, and the names of zones, nations, unit types, facility types and
// technologies, which it writes as their numbers.
struct KeyWriter {
    std::vector<unsigned char> buffer;  // Keeps its size between keys; size counts what is written.
    std::size_t size {0};
    void clear() { size=0; }
    std::string_view written() const { return {reinterpret_cast<const char*>(buffer.data()),size}; }
    // Room for n more bytes, as a pointer to write them through. Every token
    // asks for room, so the common case must inline: growing is out of line.
    unsigned char* room(std::size_t n) {
        if(size+n>buffer.size()) [[unlikely]] grow(n);
        return buffer.data()+size;
    }
    [[gnu::noinline]] void grow(std::size_t n) { buffer.resize(std::max(2*buffer.size(),size+n+(1<<16))); }
    void byte(unsigned char c) { *room(1)=c; ++size; }
    // An unsigned number in seven-bit groups, low first, each but the last
    // flagged: small numbers take one byte, and no number is a start of another.
    void count(std::uint64_t value) {
        auto* at=room(10); const auto* begin=at;
        while(value>=0x80) { *at++=static_cast<unsigned char>(value|0x80); value>>=7; }
        *at++=static_cast<unsigned char>(value);
        size+=static_cast<std::size_t>(at-begin);
    }
    // A signed number, zigzagged first so that small negative numbers stay short.
    void integer(std::int64_t value) { count((static_cast<std::uint64_t>(value)<<1)^static_cast<std::uint64_t>(value>>63)); }
    void text(std::string_view value) { count(value.size()); std::memcpy(room(value.size()),value.data(),value.size()); size+=value.size(); }
    KeyWriter& operator+=(char c) { byte(static_cast<unsigned char>(c)); return *this; }
    KeyWriter& operator+=(const char* text) { const auto n=std::strlen(text); std::memcpy(room(n),text,n); size+=n; return *this; }
};
template<std::size_t N> void writeKey(KeyWriter& out,const char (&)[N],bool first=false) { if(first)out+='{'; }
void writeInt(KeyWriter& out,int value) { out+='I'; out.integer(value); }
void writeBool(KeyWriter& out,bool value) { out+=value?'T':'F'; }
void writeString(KeyWriter& out,std::string_view text) { out+='S'; out.text(text); }
void writeString(KeyWriter& out,const MarkKey& key) {
    out+='K'; out.count(key.base().index());
    if(key.hasArgument()) { out+='A'; out.text(key.argument()); } else out+='-';
}
void writeJson(KeyWriter& out,const V& v) {
    if (v.isNull()) out+='n';
    else if (v.isBool()) out+=v.asBool()?'t':'f';
    else if (v.isNumber()) {
        // The text prints 0 for both zeros and every other number exactly.
        const double d=v.asNumber(); require(std::isfinite(d),"JSON numbers must be finite");
        const double canonical=d==0?0.0:d; unsigned char bits[sizeof canonical]; std::memcpy(bits,&canonical,sizeof canonical);
        out+='d'; std::memcpy(out.room(sizeof bits),bits,sizeof bits); out.size+=sizeof bits;
    } else if (v.isString()) { out+='s'; out.text(v.asString()); }
    else if (v.isArray()) { out+='a'; for (const auto& x:v.asArray()) writeJson(out,x); out+=']'; }
    else { out+='o'; for (const auto& [k,x]:v.asObject()) { out.text(k); writeJson(out,x); } out+='}'; }
}
void writeZone(KeyWriter& out,const NameTable<ZoneKind>&,ZoneId zone) { out+='Z'; out.count(zone.index()); }
void writeNation(KeyWriter& out,const NameTable<NationKind>&,NationId nation) { out+='N'; out.count(nation.index()); }
void writeUnitType(KeyWriter& out,const State&,UnitTypeId type) { out+='U'; out.count(type.index()); }
void writeFacilityType(KeyWriter& out,const State&,FacilityTypeId type) { out+='F'; out.count(type.index()); }
void writeBuildType(KeyWriter& out,const State&,BuildType type) {
    out+=type.isUnit()?'U':'F'; out.count(type.isUnit()?type.unit().index():type.facility().index());
}
void writeTechnology(KeyWriter& out,const State&,TechnologyId technology) { out+='H'; out.count(technology.index()); }

// Helpers built from those, for either form.
template<class Out> void writeOptionalId(Out& out,const std::optional<Id>& value) { if(value)writeString(out,*value); else out+="null"; }
template<class Out> void writeOptionalInt(Out& out,const std::optional<int>& value) { if(value)writeInt(out,*value); else out+="null"; }
template<class Out,class C> void writeStrings(Out& out,const C& values) { out+='['; bool first=true; for(const auto& v:values) { if(!first)out+=','; first=false; writeString(out,v); } out+=']'; }
template<class Out> void writeInts(Out& out,const std::vector<int>& values) { out+='['; bool first=true; for(int v:values) { if(!first)out+=','; first=false; writeInt(out,v); } out+=']'; }
template<class Out> void writeIntMap(Out& out,const std::map<Id,int>& values) { out+='{'; bool first=true; for(const auto& [k,v]:values) { if(!first)out+=','; first=false; writeString(out,k); out+=':'; writeInt(out,v); } out+='}'; }
template<class Out> void writeTechnologyStages(Out& out,const State& s,const NumberMap<TechnologyId,int>& values) { out+='{'; bool first=true; for(const auto& [k,v]:values) { if(!first)out+=','; first=false; writeTechnology(out,s,k); out+=':'; writeInt(out,v); } out+='}'; }
// Marks list themselves in the order of their names, as the object needs.
template<class Out> void writeIntMap(Out& out,const Marks& values) { out+='{'; bool first=true; for(const auto& [k,v]:values) { if(!first)out+=','; first=false; writeString(out,k); out+=':'; writeInt(out,v); } out+='}'; }
template<class Out,class M,class F> void writeEntries(Out& out,const M& entries,F&& write) { out+='{'; bool first=true; for(const auto& [k,v]:entries) { if(!first)out+=','; first=false; writeString(out,k); out+=':'; write(v); } out+='}'; }
// Zone-keyed entries are written in zone number order, which is name order.
template<class Out,class M,class F> void writeZoneEntries(Out& out,const NameTable<ZoneKind>& zones,const M& entries,F&& write) { out+='{'; bool first=true; for(const auto& [k,v]:entries) { if(!first)out+=','; first=false; writeZone(out,zones,k); out+=':'; write(v); } out+='}'; }
template<class Out> void writeZones(Out& out,const NameTable<ZoneKind>& zones,const std::vector<ZoneId>& values) { out+='['; bool first=true; for(const auto zone:values) { if(!first)out+=','; first=false; writeZone(out,zones,zone); } out+=']'; }
// Nation-keyed entries and nation sets are written in nation number order, which is name order.
template<class Out,class M,class F> void writeNationEntries(Out& out,const NameTable<NationKind>& nations,const M& entries,F&& write) { out+='{'; bool first=true; for(const auto& [k,v]:entries) { if(!first)out+=','; first=false; writeNation(out,nations,k); out+=':'; write(v); } out+='}'; }
template<class Out,class C> void writeNations(Out& out,const NameTable<NationKind>& nations,const C& values) { out+='['; bool first=true; for(const auto nation:values) { if(!first)out+=','; first=false; writeNation(out,nations,nation); } out+=']'; }
template<class Out> void writeOptionalNation(Out& out,const NameTable<NationKind>& nations,const std::optional<NationId>& value) { if(value)writeNation(out,nations,*value); else out+="null"; }
template<class Out> void writeState(Out& out,const State& s,bool includeHistory) {
    require(s.definition!=nullptr,"State has no definition");
    const auto& zones=names(s).zones; const auto& nations=names(s).nations;
    const bool interface=!s.actionInterface.asObject().empty();
    if(interface) { writeKey(out,"action_interface",true); writeJson(out,s.actionInterface); }
    writeKey(out,"battle_order",!interface); writeStrings(out,s.battleOrder);
    writeKey(out,"battles"); writeEntries(out,s.battles,[&](const BattleState& x) {
        writeKey(out,"attacker",true); writeNation(out,nations,x.attacker); writeKey(out,"attackers"); writeStrings(out,x.attackers);
        writeKey(out,"data"); writeJson(out,x.data); writeKey(out,"defender"); writeNation(out,nations,x.defender);
        writeKey(out,"defenders"); writeStrings(out,x.defenders); writeKey(out,"flags"); writeIntMap(out,x.flags);
        writeKey(out,"id"); writeString(out,x.id); writeKey(out,"pending_hits"); writeIntMap(out,x.pendingHits);
        writeKey(out,"stage"); writeString(out,x.stage); writeKey(out,"zone"); writeZone(out,zones,x.zone); out+='}'; });
    writeKey(out,"chance"); if(s.chance)writeJson(out,chanceJson(*s.chance)); else out+="null";
    writeKey(out,"clock"); writeKey(out,"completed_rounds",true); writeInt(out,s.clock.completedRounds);
    writeKey(out,"income_collected"); writeBool(out,s.clock.incomeCollected); writeKey(out,"nation_index"); writeInt(out,s.clock.nationIndex);
    writeKey(out,"phase"); writeString(out,toString(s.clock.phase)); writeKey(out,"player_turn_serial"); writeString(out,std::to_string(s.clock.playerTurnSerial));
    writeKey(out,"round_index"); writeInt(out,s.clock.roundIndex); out+='}';
    writeKey(out,"completed_turns"); writeNationEntries(out,nations,s.completedTurns,[&](int turns) { writeInt(out,turns); });
    writeKey(out,"construction"); writeEntries(out,s.construction,[&](const BuildProject& x) {
        writeKey(out,"flags",true); writeIntMap(out,x.flags); writeKey(out,"id"); writeString(out,x.id); writeKey(out,"owner"); writeNation(out,nations,x.owner);
        writeKey(out,"paid_ipp"); writeInt(out,x.paidIpp); writeKey(out,"queue_position"); writeInt(out,x.queuePosition);
        writeKey(out,"remaining_payments"); writeInts(out,x.remainingPayments); writeKey(out,"site"); writeOptionalId(out,x.site);
        writeKey(out,"type"); writeBuildType(out,s,x.type); out+='}'; });
    writeKey(out,"decisions"); out+='['; for(std::size_t i=0;i<s.decisions.size();++i) { if(i)out+=','; writeJson(out,decisionJson(s.decisions[i])); } out+=']';
    writeKey(out,"definition_fingerprint"); writeString(out,s.definition->fingerprint);
    writeKey(out,"facilities"); writeEntries(out,s.facilities,[&](const FacilityState& x) {
        writeKey(out,"damage",true); writeInt(out,x.damage); writeKey(out,"flags"); writeIntMap(out,x.flags); writeKey(out,"id"); writeString(out,x.id);
        writeKey(out,"type"); writeFacilityType(out,s,x.type); writeKey(out,"zone"); writeZone(out,zones,x.zone); out+='}'; });
    writeKey(out,"flags"); writeIntMap(out,s.flags);
    if(includeHistory) {
        writeKey(out,"history"); out+='['; bool first=true;
        for(const auto& e:s.history) {
            if(!first)out+=','; first=false;
            writeKey(out,"after_state_key",true); writeString(out,e.afterStateKey); writeKey(out,"kind"); writeString(out,e.kind);
            writeKey(out,"payload"); writeJson(out,e.payload); out+='}';
        }
        out+=']';
    }
    writeKey(out,"nations"); writeNationEntries(out,nations,s.nations,[&](const NationState& x) {
        writeKey(out,"alliance",true); writeOptionalId(out,x.alliance); writeKey(out,"allies"); writeNations(out,nations,x.allies);
        writeKey(out,"at_war_with"); writeNations(out,nations,x.atWarWith); writeKey(out,"controller_nation"); writeOptionalNation(out,nations,x.controllerNation);
        writeKey(out,"game_flags"); writeIntMap(out,x.gameFlags); writeKey(out,"income_components"); writeIntMap(out,x.incomeComponents);
        writeKey(out,"income_known"); writeBool(out,x.incomeKnown); writeKey(out,"player"); writeOptionalId(out,x.player);
        writeKey(out,"power_status"); writeString(out,x.powerStatus); writeKey(out,"technology_stages"); writeTechnologyStages(out,s,x.technologyStages);
        writeKey(out,"treasury"); writeOptionalInt(out,x.treasury); writeKey(out,"turn_flags"); writeIntMap(out,x.turnFlags); out+='}'; });
    writeKey(out,"politics"); writeJson(out,politicsJson(names(s),s.politics));
    writeKey(out,"rails"); writeEntries(out,s.rails,[&](const RailState& x) {
        writeKey(out,"damage_by_endpoint",true); writeZoneEntries(out,zones,x.damageByEndpoint,[&](int damage) { writeInt(out,damage); });
        writeKey(out,"endpoint_a"); writeZone(out,zones,x.endpointA);
        writeKey(out,"endpoint_b"); writeZone(out,zones,x.endpointB); writeKey(out,"id"); writeString(out,x.id); out+='}'; });
    writeKey(out,"repairs"); writeEntries(out,s.repairs,[&](const RepairJob& x) {
        writeKey(out,"endpoint",true); if(x.endpoint)writeZone(out,zones,*x.endpoint); else out+="null";
        writeKey(out,"id"); writeString(out,x.id); writeKey(out,"owner"); writeNation(out,nations,x.owner);
        writeKey(out,"remaining_cost"); writeInt(out,x.remainingCost); writeKey(out,"remaining_damage"); writeInt(out,x.remainingDamage);
        writeKey(out,"restricts_action"); writeBool(out,x.restrictsAction); writeKey(out,"target"); writeString(out,x.target); out+='}'; });
    writeKey(out,"schema_version"); out+='1';
    writeKey(out,"terminal"); writeBool(out,s.terminal);
    writeKey(out,"territories"); writeZoneEntries(out,zones,s.territories,[&](const TerritoryState& x) {
        writeKey(out,"flags",true); writeIntMap(out,x.flags); writeKey(out,"possessor"); writeOptionalNation(out,nations,x.possessor); out+='}'; });
    writeKey(out,"turn_start"); writeKey(out,"possessions",true);
    writeZoneEntries(out,zones,s.turnStart.possessions,[&](const std::optional<NationId>& owner) { writeOptionalNation(out,nations,owner); });
    writeKey(out,"units"); writeEntries(out,s.turnStart.units,[&](const std::pair<NationId,ZoneId>& entry) {
        out+='['; writeNation(out,nations,entry.first); out+=','; writeZone(out,zones,entry.second); out+=']'; });
    out+='}';
    writeKey(out,"units"); writeEntries(out,s.units,[&](const UnitState& x) {
        writeKey(out,"cargo",true); writeStrings(out,x.cargo); writeKey(out,"carried_by"); writeOptionalId(out,x.carriedBy);
        writeKey(out,"commitments"); writeStrings(out,x.commitments); writeKey(out,"damage"); writeInt(out,x.damage);
        writeKey(out,"game_flags"); writeIntMap(out,x.gameFlags); writeKey(out,"id"); writeString(out,x.id);
        writeKey(out,"movement_allowance"); writeOptionalInt(out,x.movementAllowance); writeKey(out,"movement_remaining"); writeOptionalInt(out,x.movementRemaining);
        writeKey(out,"owner"); writeNation(out,nations,x.owner); writeKey(out,"route"); writeZones(out,zones,x.route);
        writeKey(out,"turn_flags"); writeIntMap(out,x.turnFlags); writeKey(out,"turn_origin"); writeZone(out,zones,x.turnOrigin);
        writeKey(out,"type"); writeUnitType(out,s,x.type); writeKey(out,"zone"); writeZone(out,zones,x.zone); out+='}'; });
    if (!s.world.empty()) { writeKey(out,"world"); writeJson(out,V(s.world)); }
    out+='}';
}
}

std::string toString(Phase phase) { switch(phase) { case Phase::Production:return "production"; case Phase::CombatMovement:return "combat_movement"; case Phase::Combat:return "combat"; case Phase::NonCombatMovement:return "non_combat_movement"; case Phase::PlaceUnits:return "place_units"; } throw std::runtime_error("Invalid campaign phase"); }
Phase parsePhase(const std::string& text) { for(auto phase:{Phase::Production,Phase::CombatMovement,Phase::Combat,Phase::NonCombatMovement,Phase::PlaceUnits}) if(toString(phase)==text)return phase; throw std::runtime_error("Unknown campaign phase: "+text); }
std::string canonicalJson(const V& value) { std::string result; writeJson(result,value); return result; }

namespace {
using DigestWords=std::array<std::uint32_t,8>;
constexpr std::array<std::uint32_t,64> digestRounds={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
void compressPortable(DigestWords& h,const unsigned char* block) {
    const auto rotr=[](std::uint32_t x,int n){return (x>>n)|(x<<(32-n));};
    std::array<std::uint32_t,64>w; for(int i=0;i<16;++i)w[i]=(std::uint32_t(block[4*i])<<24)|(std::uint32_t(block[4*i+1])<<16)|(std::uint32_t(block[4*i+2])<<8)|block[4*i+3];
    for(int i=16;i<64;++i) { auto s0=rotr(w[i-15],7)^rotr(w[i-15],18)^(w[i-15]>>3); auto s1=rotr(w[i-2],17)^rotr(w[i-2],19)^(w[i-2]>>10); w[i]=w[i-16]+s0+w[i-7]+s1; }
    auto [a,b,c,d,e,f,g,z]=h; for(int i=0;i<64;++i) { auto s1=rotr(e,6)^rotr(e,11)^rotr(e,25); auto t1=z+s1+((e&f)^((~e)&g))+digestRounds[i]+w[i]; auto s0=rotr(a,2)^rotr(a,13)^rotr(a,22); auto t2=s0+((a&b)^(a&c)^(b&c)); z=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2; }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=z;
}
#if __ARM_FEATURE_SHA2
// Each pass is four rounds; the four vectors hold the next sixteen schedule words.
void compressHardware(DigestWords& h,const unsigned char* block) {
    const auto load=[&](int offset){return vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(block+offset)));};
    auto abcd=vld1q_u32(h.data()),efgh=vld1q_u32(h.data()+4);
    const auto startAbcd=abcd,startEfgh=efgh;
    auto m0=load(0),m1=load(16),m2=load(32),m3=load(48);
    for(int i=0;i<64;i+=4) {
        const auto scheduled=vaddq_u32(m0,vld1q_u32(digestRounds.data()+i)),previous=abcd;
        abcd=vsha256hq_u32(abcd,efgh,scheduled);efgh=vsha256h2q_u32(efgh,previous,scheduled);
        const auto next=vsha256su1q_u32(vsha256su0q_u32(m0,m1),m2,m3);
        m0=m1;m1=m2;m2=m3;m3=next;
    }
    vst1q_u32(h.data(),vaddq_u32(abcd,startAbcd));vst1q_u32(h.data()+4,vaddq_u32(efgh,startEfgh));
}
#endif
template<void (*compress)(DigestWords&,const unsigned char*)> std::string digestWith(std::string_view value) {
    DigestWords h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    // Whole blocks straight from the input, then the padded tail: the last
    // bytes, 0x80, zeros and the big-endian bit length in one or two blocks.
    const auto* bytes=reinterpret_cast<const unsigned char*>(value.data());
    const std::size_t whole=value.size()/64*64, rest=value.size()-whole;
    for(std::size_t offset=0;offset<whole;offset+=64)compress(h,bytes+offset);
    std::array<unsigned char,128> tail{}; std::copy(bytes+whole,bytes+value.size(),tail.begin()); tail[rest]=0x80;
    const std::size_t tailSize=rest<56?64:128; const auto bits=static_cast<std::uint64_t>(value.size())*8;
    for(int i=0;i<8;++i)tail[tailSize-1-i]=static_cast<unsigned char>(bits>>(8*i));
    for(std::size_t offset=0;offset<tailSize;offset+=64)compress(h,tail.data()+offset);
    static constexpr char digits[]="0123456789abcdef"; std::string out(64,'0');
    for(int i=0;i<8;++i)for(int j=0;j<8;++j)out[8*i+j]=digits[(h[i]>>(28-4*j))&0xf];
    return out;
}
}

// SHA-256 over exact canonical bytes; no platform hash or external dependency.
std::string contentDigest(std::string_view value) {
#if __ARM_FEATURE_SHA2
    return digestWith<compressHardware>(value);
#else
    return digestWith<compressPortable>(value);
#endif
}
std::string portableContentDigest(std::string_view value) { return digestWith<compressPortable>(value); }

std::shared_ptr<const Definition> freezeDefinition(Definition d) {
    require(!d.scenarioId.empty(),"Missing scenario identity"); require(d.geography.isObject() && d.rules.isObject(),"Definition geography/rules must be objects");
    const auto& nodes=d.geography.require("nodes").asObject(); require(!nodes.empty(),"Definition has no map nodes");
    for(const auto& [id,node]:nodes) { require(node.require("id").asString()==id,"Map key/ID mismatch"); const auto& type=node.require("type").asString(); require(type=="land"||type=="sea","Unknown map node type"); }
    require(!d.factions.empty()&&!d.players.empty()&&!d.turnOrder.empty(),"Definition requires factions, players and turn order");
    for(const auto& [id,f]:d.factions) { require(!id.empty()&&f.id==id&&!f.displayName.empty(),"Invalid faction identity"); for(const auto& zone:f.homeCountry) require(nodes.contains(zone)&&nodes.at(zone).require("type").asString()=="land","Home-country reference is not retained land"); }
    std::set<Id> turns; for(const auto& id:d.turnOrder) require(d.factions.contains(id)&&turns.insert(id).second,"Invalid/duplicate national turn order"); for(const auto& id:d.players)require(!id.empty(),"Empty player identity");
    require(d.startYear>0&&(d.startMonth==1||d.startMonth==7)&&d.calendarRounds>0,"Invalid half-year calendar");
    // Always rebuild: callers can copy a definition and edit its source map.
    std::vector<std::string> zoneList; zoneList.reserve(nodes.size());
    for(const auto& [id,node]:nodes)zoneList.push_back(id);
    auto names=std::make_shared<Names>();
    names->zones=NameTable<ZoneKind>(std::move(zoneList));
    for(auto& [id,f]:d.factions) { f.homeZones.clear(); for(const auto& zone:f.homeCountry)f.homeZones.insert(names->zones.number(zone)); }
    std::vector<std::string> nationList; nationList.reserve(d.factions.size());
    for(const auto& [id,f]:d.factions)nationList.push_back(id);
    names->nations=NameTable<NationKind>(std::move(nationList));
    for(auto [known,name]:{std::pair{&names->known.japan,"japan"},{&names->known.kmt,"kmt"},{&names->known.ccp,"ccp"},
                           {&names->known.dadao,"dadao"},{&names->known.ussr,"ussr"},{&names->known.mongolia,"mongolia"}})
        *known=names->nations.find(name);
    d.turnNations.clear(); for(const auto& id:d.turnOrder)d.turnNations.push_back(names->nations.number(id));
    // In name order, which is number order, after their home zones are numbered.
    d.nationFactions.clear(); for(const auto& [id,f]:d.factions)d.nationFactions.push_back(f);
    d.indexedGeography=indexGeography(nodes,names->zones);
    d.names=std::move(names);
    auto encoded=definitionJson(d).asObject();
    if(d.catalog) { d.catalog->requireComplete(); encoded.emplace("catalog_fingerprint",V(d.catalog->fingerprint())); }
    d.fingerprint=contentDigest(canonicalJson(V(std::move(encoded)))); return std::make_shared<const Definition>(std::move(d));
}

NumberSet<ZoneId> IndexedGeography::withinHops(ZoneId origin,int range) const {
    const auto& distances=hopDistances.at(origin.index());
    NumberSet<ZoneId> zones;
    // The original search always included its origin, even with negative fuel.
    const int bound=std::max(range,0);
    for(std::size_t to=0;to<distances.size();++to)
        if(distances[to]>=0 && distances[to]<=bound)
            zones.insert(ZoneId::fromIndex(to));
    return zones;
}

const Names& names(const State& s) {
    if(!s.definition || !s.definition->names) throw std::runtime_error("State has no frozen definition");
    return *s.definition->names;
}
ZoneId zoneNumber(const State& s,std::string_view name) { return names(s).zones.number(name); }
std::optional<ZoneId> findZone(const State& s,std::string_view name) { return names(s).zones.find(name); }
bool isZone(const State& s,ZoneId zone) { return zone.valid() && zone.index()<names(s).zones.size(); }
const std::string& zoneName(const State& s,ZoneId zone) { return names(s).zones.name(zone); }
std::vector<ZoneId> zoneNumbers(const State& s,const std::vector<Id>& list) {
    const auto& zones=names(s).zones; std::vector<ZoneId> out; out.reserve(list.size());
    for(const auto& name:list)out.push_back(zones.number(name));
    return out;
}
std::vector<Id> zoneNames(const State& s,const std::vector<ZoneId>& list) {
    const auto& zones=names(s).zones; std::vector<Id> out; out.reserve(list.size());
    for(const auto zone:list)out.push_back(zones.name(zone));
    return out;
}
Id railroadId(const State& s,ZoneId a,ZoneId b) { return railroadId(zoneName(s,a),zoneName(s,b)); }
NationId nationNumber(const State& s,std::string_view name) { return names(s).nations.number(name); }
std::optional<NationId> findNation(const State& s,std::string_view name) { return names(s).nations.find(name); }
const std::string& nationName(const State& s,NationId nation) { return names(s).nations.name(nation); }
const FactionDefinition& nationFaction(const State& s,NationId nation) {
    const auto& factions=s.definition->nationFactions;
    if(!nation.valid()||nation.index()>=factions.size())throw std::runtime_error("A nation number names no nation");
    return factions[nation.index()];
}
const KnownNations& knownNations(const State& s) { return names(s).known; }
namespace {
bool validBuildType(const Catalog& catalog,BuildType type) {
    return type.isUnit()?type.unit().index()<catalog.unitTypes().size():type.isFacility()&&type.facility().index()<catalog.facilityTypes().size();
}
const Catalog& catalogOf(const State& s) {
    if(!s.definition||!s.definition->catalog)throw std::runtime_error("Unit types, facility types and technologies need a catalog");
    return *s.definition->catalog;
}
}
UnitTypeId unitTypeNumber(const State& s,std::string_view name) { return catalogOf(s).unitTypes().number(name); }
const std::string& unitTypeName(const State& s,UnitTypeId type) { return catalogOf(s).unitTypes().name(type); }
const KnownUnitTypes& knownUnitTypes(const State& s) { return catalogOf(s).knownUnitTypes(); }
const KnownUnitClasses& knownUnitClasses(const State& s) { return catalogOf(s).knownUnitClasses(); }
FacilityTypeId facilityTypeNumber(const State& s,std::string_view name) { return catalogOf(s).facilityTypes().number(name); }
const std::string& facilityTypeName(const State& s,FacilityTypeId type) { return catalogOf(s).facilityTypes().name(type); }
const KnownFacilityTypes& knownFacilityTypes(const State& s) { return catalogOf(s).knownFacilityTypes(); }
TechnologyId technologyNumber(const State& s,std::string_view name) { return catalogOf(s).technologies().number(name); }
const std::string& technologyName(const State& s,TechnologyId technology) { return catalogOf(s).technologies().name(technology); }
const KnownTechnologies& knownTechnologies(const State& s) { return catalogOf(s).knownTechnologies(); }
BuildType buildTypeNumber(const State& s,std::string_view name) { return catalogOf(s).buildType(name); }
const std::string& buildTypeName(const State& s,BuildType type) { return catalogOf(s).buildTypeName(type); }
bool hasTechnology(const State& s,NationId nation,TechnologyId technology) {
    const auto& stages=s.nations.at(nation).technologyStages;
    const auto i=stages.find(technology);
    return i!=stages.end()&&i->second==4;
}
NumberSet<TechnologyId> completedTechnologies(const State& s,NationId nation) {
    NumberSet<TechnologyId> out;
    for(const auto& [technology,stage]:s.nations.at(nation).technologyStages)if(stage==4)out.insert(technology);
    return out;
}
bool isNation(const State& s,NationId nation,std::string_view name) { return nation.valid()&&names(s).nations.name(nation)==name; }
bool isNation(const State& s,const std::optional<NationId>& nation,std::string_view name) { return nation&&isNation(s,*nation,name); }
bool hasNation(const State& s,std::string_view name) { const auto nation=findNation(s,name); return nation&&s.nations.contains(*nation); }

namespace {
const IndexedGeography* geographyIndex(const State& s) { return s.definition->indexedGeography.get(); }
const V& sourceNode(const State& s,ZoneId zone) { return s.definition->geography.require("nodes").require(zoneName(s,zone)); }
}

const V& mapNode(const State& s,ZoneId zone) {
    const auto* index=geographyIndex(s);
    if(index && zone.valid() && zone.index()<index->nodes.size()) return index->nodes[zone.index()];
    return sourceNode(s,zone);
}
const V* mapEdge(const State& s,ZoneId from,ZoneId to) {
    const auto* index=geographyIndex(s);
    if(index && from.valid() && from.index()<index->edges.size()) {
        for(const auto& [neighbor,edge]:index->edges[from.index()]) if(neighbor==to) return edge;
        return nullptr;
    }
    const auto& target=zoneName(s,to);
    for(const auto& edge:sourceNode(s,from).require("neighbors").asArray())
        if(edge.require("neighbor_id").asString()==target) return &edge;
    return nullptr;
}
Neighbors mapNeighbors(const State& s,ZoneId zone) {
    const auto* index=geographyIndex(s);
    if(index && zone.valid() && zone.index()<index->neighbors.size()) return Neighbors::borrow(index->neighbors[zone.index()]);
    std::vector<ZoneId> zones;
    for(const auto& edge:sourceNode(s,zone).require("neighbors").asArray())
        zones.push_back(zoneNumber(s,edge.require("neighbor_id").asString()));
    return Neighbors::own(std::move(zones));
}

V actionJson(const Action& a) { return V(fields({{"id",V(a.id)},{"kind",V(a.kind)},{"player",V(a.player)},{"nation",V(a.nation)},{"decision",optionalId(a.decision)},{"parameters",a.parameters}})); }
Action actionFromJson(const V& v) { Action a; a.id=v.require("id").asString();a.kind=v.require("kind").asString();a.player=v.require("player").asString();a.nation=v.require("nation").asString();a.decision=readOptionalId(v.require("decision"));a.parameters=v.require("parameters"); return a; }
V outcomeJson(const ChanceOutcome& o) { A a; for(const auto& faces:o.faces)a.push_back(ints(faces)); return V(O{{"faces",V(std::move(a))}}); }
ChanceOutcome outcomeFromJson(const V& v) { ChanceOutcome o; for(const auto& faces:v.require("faces").asArray())o.faces.push_back(readInts(faces)); return o; }
V chanceRequestJson(const ChanceRequest& request) { return chanceJson(request); }
State State::clone() const { return *this; }
NationId State::currentNation() const {
    if (!world.empty() && world.contains("account")) return nationNumber(*this,world.at("account").asString());
    require(definition!=nullptr,"State has no definition"); require(clock.nationIndex>=0&&static_cast<std::size_t>(clock.nationIndex)<definition->turnNations.size(),"Invalid national turn cursor");return definition->turnNations[clock.nationIndex]; }
const Id& State::currentNationName() const {
    if (!world.empty() && world.contains("account")) return world.at("account").asString();
    require(definition!=nullptr,"State has no definition"); require(clock.nationIndex>=0&&static_cast<std::size_t>(clock.nationIndex)<definition->turnOrder.size(),"Invalid national turn cursor");return definition->turnOrder[clock.nationIndex]; }
std::optional<Id> State::decisionPlayer() const {
    if(terminal||chance)return std::nullopt;
    const auto nation=decisions.empty()?std::optional<NationId>(currentNation()):findNation(*this,decisions.back().nation);
    require(nation&&nations.contains(*nation),"Decision nation is unknown");return politicalPlayer(*this,*nation);
}
std::pair<int,int> State::calendarDate() const { require(definition!=nullptr,"State has no definition");const auto months=definition->startMonth-1+6*clock.roundIndex;return {definition->startYear+months/12,months%12+1}; }
void State::captureTurnStart() { turnStart={};for(const auto& [id,t]:territories)turnStart.possessions.emplace(id,t.possessor);for(const auto& [id,u]:units)turnStart.units.emplace(id,std::pair{u.owner,u.zone}); }

V State::toJson(bool includeHistory) const {
    require(definition!=nullptr,"State has no definition"); O n,t,u,f,r,b,j,bs; A ds,events; O snapshotUnits,snapshotPossessions;
    const auto& zones=names(*this).zones; const auto& nationTable=names(*this).nations;
    const auto zoneValue=[&](ZoneId zone){return V(zones.name(zone));};
    const auto nationValue=[&](NationId nation){return V(nationTable.name(nation));};
    const auto optionalNation=[&](const std::optional<NationId>& nation){return nation?nationValue(*nation):V(nullptr);};
    const auto technologyStages=[&](const NumberMap<TechnologyId,int>& stages){O o;for(const auto& [k,v]:stages)o.emplace(technologyName(*this,k),number(v));return V(std::move(o));};
    for(const auto& [id,x]:nations)n.emplace(nationTable.name(id),V(fields({{"controller_nation",optionalNation(x.controllerNation)},{"player",optionalId(x.player)},{"alliance",optionalId(x.alliance)},{"power_status",V(x.powerStatus)},{"treasury",optionalInt(x.treasury)},{"income_components",intMap(x.incomeComponents)},{"income_known",V(x.incomeKnown)},{"technology_stages",technologyStages(x.technologyStages)},{"at_war_with",nationNames(nationTable,x.atWarWith)},{"allies",nationNames(nationTable,x.allies)},{"turn_flags",intMap(x.turnFlags)},{"game_flags",intMap(x.gameFlags)}})));
    for(const auto& [id,x]:territories)t.emplace(zones.name(id),V(fields({{"possessor",optionalNation(x.possessor)},{"flags",intMap(x.flags)}})));
    for(const auto& [id,x]:units)u.emplace(id,V(fields({{"id",V(x.id)},{"type",V(unitTypeName(*this,x.type))},{"owner",nationValue(x.owner)},{"zone",zoneValue(x.zone)},{"movement_remaining",optionalInt(x.movementRemaining)},{"movement_allowance",optionalInt(x.movementAllowance)},{"turn_origin",zoneValue(x.turnOrigin)},{"route",strings(zoneNames(*this,x.route))},{"carried_by",optionalId(x.carriedBy)},{"cargo",strings(x.cargo)},{"damage",number(x.damage)},{"commitments",strings(x.commitments)},{"turn_flags",intMap(x.turnFlags)},{"game_flags",intMap(x.gameFlags)}})));
    for(const auto& [id,x]:facilities)f.emplace(id,V(fields({{"id",V(x.id)},{"type",V(facilityTypeName(*this,x.type))},{"zone",zoneValue(x.zone)},{"damage",number(x.damage)},{"flags",intMap(x.flags)}})));
    for(const auto& [id,x]:rails) { O damage; for(const auto& [endpoint,value]:x.damageByEndpoint)damage.emplace(zones.name(endpoint),number(value));
        r.emplace(id,V(fields({{"id",V(x.id)},{"endpoint_a",zoneValue(x.endpointA)},{"endpoint_b",zoneValue(x.endpointB)},{"damage_by_endpoint",V(std::move(damage))}}))); }
    for(const auto& [id,x]:construction)b.emplace(id,V(fields({{"id",V(x.id)},{"owner",nationValue(x.owner)},{"type",V(buildTypeName(*this,x.type))},{"site",optionalId(x.site)},{"queue_position",number(x.queuePosition)},{"paid_ipp",number(x.paidIpp)},{"remaining_payments",ints(x.remainingPayments)},{"flags",intMap(x.flags)}})));
    for(const auto& [id,x]:repairs)j.emplace(id,V(fields({{"id",V(x.id)},{"owner",nationValue(x.owner)},{"target",V(x.target)},{"remaining_damage",number(x.remainingDamage)},{"remaining_cost",number(x.remainingCost)},{"restricts_action",V(x.restrictsAction)},{"endpoint",x.endpoint?zoneValue(*x.endpoint):V(nullptr)}})));
    for(const auto& [id,x]:battles)bs.emplace(id,V(fields({{"id",V(x.id)},{"zone",zoneValue(x.zone)},{"attacker",nationValue(x.attacker)},{"defender",nationValue(x.defender)},{"stage",V(x.stage)},{"attackers",strings(x.attackers)},{"defenders",strings(x.defenders)},{"pending_hits",intMap(x.pendingHits)},{"flags",intMap(x.flags)},{"data",x.data}})));
    for(const auto& d:decisions)ds.push_back(decisionJson(d));
    for(const auto& [id,pair]:turnStart.units)snapshotUnits.emplace(id,V(A{nationValue(pair.first),zoneValue(pair.second)}));
    for(const auto& [zone,owner]:turnStart.possessions)snapshotPossessions.emplace(zones.name(zone),optionalNation(owner));
    O turns; for(const auto& [id,count]:completedTurns)turns.emplace(nationTable.name(id),number(count));
    O result=fields({{"schema_version",number(1)},{"definition_fingerprint",V(definition->fingerprint)},{"nations",V(std::move(n))},{"territories",V(std::move(t))},{"units",V(std::move(u))},{"facilities",V(std::move(f))},{"rails",V(std::move(r))},{"construction",V(std::move(b))},{"repairs",V(std::move(j))},{"clock",V(fields({{"round_index",number(clock.roundIndex)},{"nation_index",number(clock.nationIndex)},{"phase",V(toString(clock.phase))},{"completed_rounds",number(clock.completedRounds)},{"player_turn_serial",V(std::to_string(clock.playerTurnSerial))},{"income_collected",V(clock.incomeCollected)}}))},{"turn_start",V(fields({{"possessions",V(std::move(snapshotPossessions))},{"units",V(std::move(snapshotUnits))}}))},{"politics",politicsJson(names(*this),politics)},{"completed_turns",V(std::move(turns))},{"decisions",V(std::move(ds))},{"battles",V(std::move(bs))},{"battle_order",strings(battleOrder)},{"chance",chance?chanceJson(*chance):V(nullptr)},{"flags",intMap(flags)},{"terminal",V(terminal)}});
    if(!actionInterface.asObject().empty()) result.emplace("action_interface",actionInterface);
    if(!world.empty()) result.emplace("world",world);
    if(includeHistory) { for(const auto& e:history)events.emplace_back(O{{"kind",V(e.kind)},{"payload",e.payload},{"after_state_key",V(e.afterStateKey)}});result.emplace("history",V(std::move(events))); }
    return V(std::move(result));
}

State State::fromJson(std::shared_ptr<const Definition> definition,const V& v) {
    require(definition!=nullptr,"Restore requires a definition");require(v.require("schema_version").asInt()==1,"Unsupported state schema");require(v.require("definition_fingerprint").asString()==definition->fingerprint,"State definition fingerprint mismatch");State s;s.definition=std::move(definition);
    const auto& zones=names(s).zones; const auto& nationTable=names(s).nations;
    const auto zoneOf=[&](const V& x){return zones.number(x.asString());};
    const auto nationOf=[&](const V& x){return readNation(nationTable,x);};
    for(const auto& [id,x]:v.require("nations").asObject()) { NationState n;n.controllerNation=readOptionalNation(nationTable,x.require("controller_nation"));n.player=readOptionalId(x.require("player"));n.alliance=readOptionalId(x.require("alliance"));n.powerStatus=x.require("power_status").asString();n.treasury=readOptionalInt(x.require("treasury"));n.incomeComponents=readIntMap(x.require("income_components"));n.incomeKnown=x.require("income_known").asBool();for(const auto& [tech,stage]:x.require("technology_stages").asObject())n.technologyStages.emplace(technologyNumber(s,tech),stage.asInt());n.atWarWith=readNationSet(nationTable,x.require("at_war_with"));n.allies=readNationSet(nationTable,x.require("allies"));n.turnFlags=readMarks(x.require("turn_flags"));n.gameFlags=readMarks(x.require("game_flags"));s.nations.emplace(nationTable.number(id),std::move(n)); }
    for(const auto& [id,x]:v.require("territories").asObject())s.territories.emplace(zones.number(id),TerritoryState{readOptionalNation(nationTable,x.require("possessor")),readMarks(x.require("flags"))});
    for(const auto& [id,x]:v.require("units").asObject()) { UnitState u;u.id=x.require("id").asString();u.type=unitTypeNumber(s, x.require("type").asString());u.owner=nationOf(x.require("owner"));u.zone=zoneOf(x.require("zone"));u.movementRemaining=readOptionalInt(x.require("movement_remaining"));u.movementAllowance=readOptionalInt(x.require("movement_allowance"));u.turnOrigin=zoneOf(x.require("turn_origin"));u.route=zoneNumbers(s,readStrings(x.require("route")));u.carriedBy=readOptionalId(x.require("carried_by"));u.cargo=readStrings(x.require("cargo"));u.damage=x.require("damage").asInt();u.commitments=readMarkSet(x.require("commitments"));u.turnFlags=readMarks(x.require("turn_flags"));u.gameFlags=readMarks(x.require("game_flags"));s.units.emplace(id,std::move(u)); }
    for(const auto& [id,x]:v.require("facilities").asObject())s.facilities.emplace(id,FacilityState{x.require("id").asString(),facilityTypeNumber(s,x.require("type").asString()),zoneOf(x.require("zone")),x.require("damage").asInt(),readMarks(x.require("flags"))});
    for(const auto& [id,x]:v.require("rails").asObject()) { std::map<ZoneId,int> damage; for(const auto& [endpoint,value]:x.require("damage_by_endpoint").asObject())damage.emplace(zones.number(endpoint),value.asInt());
        s.rails.emplace(id,RailState{x.require("id").asString(),zoneOf(x.require("endpoint_a")),zoneOf(x.require("endpoint_b")),std::move(damage)}); }
    for(const auto& [id,x]:v.require("construction").asObject())s.construction.emplace(id,BuildProject{x.require("id").asString(),nationOf(x.require("owner")),buildTypeNumber(s,x.require("type").asString()),readOptionalId(x.require("site")),x.require("queue_position").asInt(),x.require("paid_ipp").asInt(),readInts(x.require("remaining_payments")),readMarks(x.require("flags"))});
    for(const auto& [id,x]:v.require("repairs").asObject())s.repairs.emplace(id,RepairJob{x.require("id").asString(),nationOf(x.require("owner")),x.require("target").asString(),x.require("remaining_damage").asInt(),x.require("remaining_cost").asInt(),x.require("restricts_action").asBool(),x.find("endpoint")&&!x.require("endpoint").isNull()?std::optional<ZoneId>(zoneOf(x.require("endpoint"))):std::nullopt});
    const auto& c=v.require("clock");s.clock={c.require("round_index").asInt(),c.require("nation_index").asInt(),parsePhase(c.require("phase").asString()),c.require("completed_rounds").asInt(),readCounter(c.require("player_turn_serial")),c.require("income_collected").asBool()};
    const auto& snapshot=v.require("turn_start");for(const auto& [id,x]:snapshot.require("possessions").asObject())s.turnStart.possessions.emplace(zones.number(id),readOptionalNation(nationTable,x));
    for(const auto& [id,x]:snapshot.require("units").asObject()) { const auto& a=x.asArray();require(a.size()==2,"Snapshot unit needs owner and zone");s.turnStart.units.emplace(id,std::pair{nationOf(a[0]),zoneOf(a[1])}); }
    if(const auto* p=v.find("politics"))s.politics=readPolitics(names(s),*p);
    if(const auto* p=v.find("action_interface"))s.actionInterface=*p;
    if(const auto* p=v.find("world"))s.world=p->asObject();
    for(const auto& [id,x]:v.require("completed_turns").asObject())s.completedTurns.emplace(nationTable.number(id),x.asInt());for(const auto& x:v.require("decisions").asArray())s.decisions.push_back(readDecision(x));
    for(const auto& [id,x]:v.require("battles").asObject())s.battles.emplace(id,BattleState{x.require("id").asString(),zoneOf(x.require("zone")),nationOf(x.require("attacker")),nationOf(x.require("defender")),x.require("stage").asString(),readStrings(x.require("attackers")),readStrings(x.require("defenders")),readIntMap(x.require("pending_hits")),readMarks(x.require("flags")),x.find("data")?x.require("data"):V(O{})});
    s.battleOrder=readStrings(v.require("battle_order"));if(!v.require("chance").isNull())s.chance=readChance(v.require("chance"));s.flags=readMarks(v.require("flags"));s.terminal=v.require("terminal").asBool();
    if(const auto* events=v.find("history"))for(const auto& x:events->asArray())s.history.push_back(Event{x.require("kind").asString(),x.require("payload"),x.require("after_state_key").asString()});
    s.validate();
    if (!s.isWorld()) for (const auto& [id,b]:s.battles) {
        const auto& data=b.data.asObject();
        for (const auto key:world::battle::fields)
            require(!data.contains(Id(key)), "World battle field in a regional save");
        if (const auto* result=b.data.find("result");result && result->isString())
            for (const auto outcome:world::battle::outcomes)
                require(result->asString()!=outcome, "World battle result in a regional save");
    }
    return s;
}
std::string State::serialize() const { validate();std::string out;out.reserve(1<<17);writeState(out,*this,true);return out; }
// Each key is the digest of its form of the position, written into a buffer
// per thread that keeps its size, so no key allocates.
std::string State::planningKey() const {
    thread_local KeyWriter key;
    key.clear();
    writeState(key,*this,false);
    return contentDigest(key.written());
}
std::string State::canonicalKey() const {
    thread_local std::string text;
    text.clear();
    writeState(text,*this,false);
    return contentDigest(text);
}
V State::observation() const { auto object=toJson(false).asObject();object.erase("definition_fingerprint");return V(std::move(object)); }

void State::validate(std::size_t historyFrom) const {
    require(definition!=nullptr&&!definition->fingerprint.empty(),"State requires a frozen definition");
    require(actionInterface.isObject(),"Action-interface state must be an object");
    validateTrainingActionState(*this);
    if (isWorld() || !world.empty()) {
        require(isWorld() && !world.empty(), "World state disagrees with scenario");
        require(clock.nationIndex >= 0 && size_t(clock.nationIndex) < definition->turnOrder.size(),
                "Invalid world cursor");
        require(!world.contains("account") && !world.contains("med_factory_probe") && !world.contains("release_shipment"),
                "Transient world access cannot persist between actions");
        for (const auto& [key, value] : world) validateJsonNumbers(value);
    }
    const auto& nodes=definition->geography.require("nodes").asObject();
    // This runs after every move, so it reads zones from the frozen map index
    // when there is one, which gives the same answers as the map's JSON, and
    // builds an error message only for a check that fails.
    const auto* mapIndex=definition->indexedGeography.get();
    const auto& zones=names(*this).zones;
    const auto zone=[&](ZoneId id){if(!id.valid()||id.index()>=zones.size())throw std::runtime_error("A zone number names no zone");};
    const auto land=[&](ZoneId id) {
        zone(id);
        if(mapIndex) { if(!mapIndex->land[id.index()])throw std::runtime_error("Expected land zone: "+zones.name(id)); return; }
        if(nodes.at(zones.name(id)).require("type").asString()!="land")throw std::runtime_error("Expected land zone: "+zones.name(id));
    };
    const auto& nationTable=names(*this).nations;
    const auto nation=[&](NationId id){
        if(!id.valid()||id.index()>=nationTable.size())throw std::runtime_error("A nation number names no nation");
        if(!nations.contains(id))throw std::runtime_error("Unknown nation: "+nationTable.name(id));
    };
    // Decisions and dice requests name their nation, as moves do.
    const auto namedNation=[&](const Id& name){const auto id=nationTable.find(name);if(!id||!nations.contains(*id))throw std::runtime_error("Unknown nation: "+name);return *id;};
    const auto unique=[](const auto& ids,const std::string& message){
        using Item=typename std::decay_t<decltype(ids)>::value_type;
        require(ids.size()<2||std::set<Item>(ids.begin(),ids.end()).size()==ids.size(),message);
    };
    for(const auto& [id,f]:definition->factions)require(f.dormant||nations.contains(nationTable.number(id)),"State faction inventory differs from definition");
    for(const auto& [id,n]:nations) { if(!id.valid()||id.index()>=nationTable.size())throw std::runtime_error("Undefined national identity");if(n.controllerNation)nation(*n.controllerNation);if(n.player)require(definition->players.contains(*n.player),"Unknown controlling player");if(n.alliance)require(!n.alliance->empty(),"Empty alliance identity");require(!n.powerStatus.empty(),"Missing power status");if(n.treasury)require(*n.treasury>=0,"Negative treasury");for(const auto& [tech,stage]:n.technologyStages)require(definition->catalog&&tech.index()<definition->catalog->technologies().size()&&stage>=0&&stage<=4,"Unknown catalog technology/stage");for(const auto& other:n.atWarWith){nation(other);require(other!=id,"Nation cannot be at war with itself");}for(const auto& other:n.allies){nation(other);require(other!=id,"Nation cannot ally with itself");} }
    if(mapIndex) { for(const auto id:mapIndex->landZones)if(!territories.contains(id))throw std::runtime_error("Missing retained territory: "+zones.name(id)); }
    else for(const auto& [id,node]:nodes)if(node.require("type").asString()=="land"&&!territories.contains(zones.number(id)))throw std::runtime_error("Missing retained territory: "+id);
    for(const auto& [id,t]:territories){land(id);if(t.possessor)nation(*t.possessor);}
    // A unit's type is a number in the catalog's table, so a unit needs a catalog.
    const auto* unitTypes=definition->catalog?&definition->catalog->unitTypes():nullptr;
    for(const auto& [id,u]:units) {
        require(!id.empty()&&id==u.id&&unitTypes&&u.type.valid()&&u.type.index()<unitTypes->size(),"Invalid unit identity/type");nation(u.owner);zone(u.zone);zone(u.turnOrigin);for(const auto routeZone:u.route)zone(routeZone);require(u.damage>=0,"Negative unit damage");
        if(definition->catalog) {
            const auto& type=definition->catalog->unit(u.type);
            require(type.states.contains(u.damage),"Unknown surviving unit damage state");
            require(u.movementAllowance.has_value()&&u.movementRemaining.has_value(),"Catalog unit has unresolved movement");
        }
        if(u.movementRemaining)require(*u.movementRemaining>=0,"Negative remaining movement");if(u.movementAllowance)require(*u.movementAllowance>=0,"Negative movement allowance");if(u.movementRemaining&&u.movementAllowance)require(*u.movementRemaining<=*u.movementAllowance,"Remaining movement exceeds allowance");
        unique(u.cargo,"Duplicate cargo reference");for(const auto& child:u.cargo){require(child!=id&&units.contains(child),"Unknown/self cargo reference");const auto& item=units.at(child);require(item.carriedBy&&*item.carriedBy==id,"Cargo links are not reciprocal");require(item.zone==u.zone,"Cargo and carrier locations differ");}
        if(u.carriedBy){require(units.contains(*u.carriedBy),"Unknown carrier");const auto& carrier=units.at(*u.carriedBy);require(std::count(carrier.cargo.begin(),carrier.cargo.end(),id)==1,"Carrier omits cargo");require(carrier.zone==u.zone,"Cargo and carrier locations differ");}
        if(u.carriedBy){std::set<Id> chain{id};auto parent=u.carriedBy;while(parent){require(chain.insert(*parent).second,"Cargo cycle");require(units.contains(*parent),"Unknown carrier");parent=units.at(*parent).carriedBy;}}
    }
    // A facility's type, and a project's, are numbers in the catalog's tables, so they need a catalog too.
    for(const auto& [id,f]:facilities){require(!id.empty()&&id==f.id&&definition->catalog&&f.type.valid()&&f.type.index()<definition->catalog->facilityTypes().size(),"Invalid facility identity/type");land(f.zone);require(f.damage>=0,"Negative facility damage");require(!units.contains(id),"Unit/facility identity collision");if(definition->catalog){const auto& type=definition->catalog->facility(f.type);const auto captured=f.flags.find(mark::captured_max_damage);const int maximum=captured==f.flags.end()?type.maxDamage.value_or(f.damage):captured->second;require(maximum>=0&&f.damage<=maximum,"Facility damage exceeds maximum");}}
    for(const auto& [id,r]:rails){require(!id.empty()&&id==r.id&&r.endpointA<r.endpointB,"Invalid railway identity/endpoints");land(r.endpointA);land(r.endpointB);require(id==railroadId(*this,r.endpointA,r.endpointB),"A railroad is named by its border (one railroad per border)");require(!units.contains(id)&&!facilities.contains(id),"Ambiguous repair target identity");for(const auto& [endpoint,damage]:r.damageByEndpoint)require((endpoint==r.endpointA||endpoint==r.endpointB)&&damage>=0,"Invalid railway damage endpoint");}
    for(const auto& [id,b]:construction){require(!id.empty()&&id==b.id&&definition->catalog&&validBuildType(*definition->catalog,b.type),"Invalid construction identity/type");nation(b.owner);if(b.site)require(zones.contains(*b.site)||facilities.contains(*b.site),"Unknown construction site");require(b.queuePosition>=1&&b.paidIpp>=0,"Invalid build stage/payment");for(auto payment:b.remainingPayments)require(payment>=0,"Negative remaining build payment");}
    for(const auto& [id,r]:repairs){require(!id.empty()&&id==r.id,"Invalid repair identity");nation(r.owner);const auto targetZone=zones.find(r.target);require(units.contains(r.target)||facilities.contains(r.target)||rails.contains(r.target)||(targetZone&&territories.contains(*targetZone))||construction.contains(r.target),"Unknown repair target");require(r.remainingDamage>=0&&r.remainingCost>=0,"Negative repair work/cost");require(!rails.contains(r.target)||r.endpoint,"Railroad repair names its side");if(r.endpoint){require(rails.contains(r.target),"Only railroad repair has an endpoint");const auto& rail=rails.at(r.target);require(*r.endpoint==rail.endpointA||*r.endpoint==rail.endpointB,"Repair endpoint not on border");}}
    require(clock.roundIndex>=0&&clock.roundIndex<definition->calendarRounds,"Invalid calendar round");require(clock.completedRounds>=0&&clock.completedRounds<=definition->calendarRounds,"Invalid completed-round count");(void)currentNation();(void)toString(clock.phase);
    const bool finishedWorld = isWorld() && terminal;
    if (isWorld()) require(world.contains("winner")==terminal, "World result and terminal status disagree");
    const bool wholeRound = terminal && clock.nationIndex+1 == int(definition->turnOrder.size());
    require(clock.completedRounds == clock.roundIndex + (wholeRound ? 1 : 0),
            "Completed rounds disagree with calendar cursor");
    require(!clock.incomeCollected || clock.phase == Phase::PlaceUnits,
            "Income collection is only valid during placement/end-of-turn accounting");
    require(completedTurns.size() == definition->turnOrder.size(),
            "Completed-turn inventory differs from national turn order");
    for (std::size_t index = 0; index < definition->turnNations.size(); ++index) {
        const auto id = definition->turnNations[index];
        const int expected = terminal && !finishedWorld ? definition->calendarRounds
            : clock.roundIndex + int(index < static_cast<std::size_t>(clock.nationIndex+int(finishedWorld)));
        const auto completed = completedTurns.find(id);
        if (completed == completedTurns.end() || completed->second != expected)
            throw std::runtime_error("Completed national turns disagree with calendar cursor: " + nationTable.name(id));
    }
    for(const auto& [id,owner]:turnStart.possessions){land(id);if(owner)nation(*owner);}for(const auto& [id,pair]:turnStart.units){require(!id.empty(),"Empty snapshot unit identity");nation(pair.first);zone(pair.second);}
    require(!(politics.chineseTruce&&politics.trucePermanentlyEnded),"Terminated Chinese Truce is active");
    if(politics.chinaInvader)nation(*politics.chinaInvader);
    for(const auto& [id,actors]:politics.attackedWarlords){nation(id);for(const auto& actor:actors)nation(actor);}
    unique(politics.alignmentQueue,"Duplicate political alignment queue entry");for(const auto& id:politics.alignmentQueue)nation(id);
    for(const auto& [id,capital]:politics.capitals){nation(id);land(capital);}
    for(const auto& id:politics.surrendered)nation(id);for(const auto& id:politics.evolutionAwarded)nation(id);
    for(const auto& [id,payload]:politics.pending){require(!id.empty(),"Empty political continuation");validateJsonNumbers(payload);}
    require(!knownNations(*this).ccp||!politics.surrendered.contains(*knownNations(*this).ccp),"CCP cannot surrender");
    const auto politicalKind=[](const Id& kind) {
        return kind.rfind("politics_",0)==0||kind.rfind("warlord_",0)==0||kind.rfind("truce_",0)==0
            ||kind.rfind("influence_",0)==0||kind.rfind("recruitment_",0)==0;
    };
    for(const auto& d:decisions)if(politicalKind(d.kind))require(politics.pending.contains(d.continuation),"Missing political decision continuation");
    if(chance&&politicalKind(chance->purpose))require(politics.pending.contains(chance->continuation),"Missing political chance continuation");
    std::set<Id> decisionIds;for(const auto& d:decisions){require(!d.id.empty()&&decisionIds.insert(d.id).second&&!d.kind.empty(),"Invalid/duplicate pending decision");const auto controller=politicalPlayer(*this,namedNation(d.nation));require(definition->players.contains(controller),"Decision nation has no controlling player");std::set<Id> optionIds;for(const auto& a:d.options){require(!a.id.empty()&&optionIds.insert(a.id).second&&!a.kind.empty(),"Invalid/duplicate decision option");require(a.nation==d.nation&&a.player==controller&&a.decision&&*a.decision==d.id,"Decision option entitlement mismatch");require(a.parameters.isObject(),"Action parameters must be an object");}}
    for(const auto& [id,b]:battles){require(!id.empty()&&id==b.id&&!b.stage.empty(),"Invalid battle identity/stage");require(b.data.isObject(),"Battle continuation data must be an object");zone(b.zone);nation(b.attacker);nation(b.defender);const bool movementPlan=b.flags.contains(mark::naval_movement_plan)&&b.flags.at(mark::naval_movement_plan)==1&&b.defenders.empty()&&(b.stage=="naval_force_selection"||b.stage=="naval_screen_selection"||b.stage=="naval_moving");require(b.attacker!=b.defender||movementPlan||(b.defenders.empty()&&territories.contains(b.zone)&&(!territories.at(b.zone).possessor||(b.flags.contains(mark::uncontested)&&b.flags.at(mark::uncontested)==1))),"Battle opponents must differ except uncontested land or an explicit movement plan");unique(b.attackers,"Duplicate attacking unit");unique(b.defenders,"Duplicate defending unit");std::set<Id> participants;for(const auto* side:{&b.attackers,&b.defenders})for(const auto& unit:*side)require(units.contains(unit)&&participants.insert(unit).second,"Unknown/duplicate battle participant");for(const auto& [target,hits]:b.pendingHits)require(!target.empty()&&hits>=0,"Invalid pending hits");}
    unique(battleOrder,"Duplicate battle order entry");for(const auto& id:battleOrder)require(battles.contains(id),"Unknown battle order reference");
    if(chance){require(!chance->id.empty()&&!chance->purpose.empty()&&!chance->dice.empty(),"Incomplete chance request");namedNation(chance->nation);for(const auto& die:chance->dice){require(die.sides>=2&&die.maxRerolls>=0,"Invalid die specification");for(int face:die.rerollFaces)require(face>=1&&face<=die.sides,"Invalid reroll face");}}
    if(finishedWorld) {
        require(decisions.empty() && !chance && battles.empty() && battleOrder.empty() &&
                clock.incomeCollected && clock.phase==Phase::PlaceUnits &&
                definition->players.contains(world.at("winner").asString()),"Invalid end of world game");
    } else if(terminal) {
        require(decisions.empty()&&!chance&&battles.empty()&&battleOrder.empty()&&clock.incomeCollected&&clock.completedRounds==definition->calendarRounds,"Terminal state has unfinished work/accounting");
        require(clock.roundIndex==definition->calendarRounds-1&&clock.nationIndex==static_cast<int>(definition->turnOrder.size())-1&&clock.phase==Phase::PlaceUnits,"Terminal state is not at the final national turn");
        for(const auto id:definition->turnNations) require(completedTurns.contains(id)&&completedTurns.at(id)==definition->calendarRounds,"Terminal state has incomplete national turns");
    }
    // Every typed numeric member above is an int, optional<int>, integer
    // container or a decimal-string execution counter. Only these free-form
    // payloads can contain nonfinite doubles. Inspect them in place instead of
    // copying/formatting the entire state and history just for validation.
    // Political continuations were checked at their existing position above.
    validateJsonNumbers(actionInterface);
    for(const auto& decision:decisions)for(const auto& action:decision.options)validateJsonNumbers(action.parameters);
    for(const auto& [id,battle]:battles)validateJsonNumbers(battle.data);
    for(std::size_t index=historyFrom;index<history.size();++index)validateJsonNumbers(history[index].payload);
}
} // namespace game::campaign
