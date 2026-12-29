#include "game/world.hpp"
#include "game/catalog.hpp"

#include <algorithm>

namespace game::campaign::world {
namespace {
bool includes(const V& values, const Id& id) {
    return std::any_of(values.asArray().begin(), values.asArray().end(),
                       [&](const V& v) { return v.asString() == id; });
}

Id group(const Catalog& cat, const Id& type) {
    const auto build = cat.buildType(type);
    if (build.isFacility()) {
        if (cat.knownFacilityTypes().shipyard(build.facility())) return "shipyard";
        if (type == "fortification" || type == "coastal_artillery" || type == "railroad")
            return "defence";
        return "factory";
    }
    const auto& classes = cat.unit(build.unit()).classes;
    const auto& c = cat.knownUnitClasses();
    if (classes.contains(c.naval)) return "naval";
    if (classes.contains(c.infantry_class)) return "infantry";
    if (classes.contains(c.vehicle_class)) return "vehicle";
    if (classes.contains(c.aircraft) || classes.contains(c.rocket)) return "air";
    return "artillery";
}
}

// The common prices, schedules and upgrades in the three existing charts
// remain in the training catalog. Expand the other sheets only for world play.
std::shared_ptr<const Catalog> catalog(const std::filesystem::path& directory, const V& sources) {
    const auto base = Catalog::load(directory / "../../catalog/gw36_v43");
    auto data = base->sourceData().asObject();
    const V charts = json::parseFile(directory / "charts.json");
    const auto& templates = data.at("build_charts").require("rows").asArray();
    std::map<Id, size_t> groups;
    for (const auto& name : charts.require("groups").asArray())
        groups.emplace(name.asString(), groups.size());
    A rows, sheets{O{{"id","rulebook"}}};
    for (const auto& [nation, pages] : charts.require("national_sheet_pages").asObject()) {
        auto source = sources.require(nation).asObject();
        source["id"] = nation;
        sheets.emplace_back(std::move(source));
        const bool minor = nation == "free_france" || nation == "vichy";
        const Id status = minor ? "minor" : "major";
        const Id prefix = nation + "_" + status + "_";
        constexpr size_t commonPrefix = std::string_view("japan_major_").size();
        const auto reference = [&](const Id& bucket) {
            return V(A{O{{"source_id",nation},{"pdf_page",pages.asArray().at(groups.at(bucket))},
                         {"section","Build Chart"}}});
        };
        for (const auto& item : templates) {
            if (item.require("nation").asString() != "japan") continue;
            const auto& type = item.require("type").asString();
            const bool upgrade = item.require("kind").asString() == "upgrade";
            if (minor && !item.require("requires_technology").asArray().empty()) continue;
            if (nation == "free_france" && includes(charts.require("free_france_excluded"), type))
                continue;
            auto row = item.asObject();
            row["id"] = prefix + item.require("id").asString().substr(commonPrefix);
            row["nation"] = nation;
            row["power_status"] = status;
            row["notes"] = "";
            if (!upgrade) row["source_refs"] = reference(group(*base,type));
            if (const auto* original = item.find("derived_from"))
                row["derived_from"] = prefix + original->asString().substr(commonPrefix);
            if (nation == "germany" && includes(charts.require("germany_available_1938_07"),type))
                row["available_from"] = "1938-07";
            if (nation == "vichy" && type == "tank_destroyer") {
                row["purchase_costs"] = A{num(5)};
                row["available_from"] = nullptr;
                row["cap_group"] = row["cap_per_turn"] = nullptr;
            }
            if (minor && type == "cavalry") row["available_through"] = nullptr;
            if (nation == "great_britain" && (type=="major_shipyard" || type=="major_dockyard" ||
                type=="major_factory" || type=="medium_factory")) {
                auto placement = row.at("placement").asArray();
                for (auto& flag : placement)
                    if (flag.asString() == "home_country") flag = "home_or_canada";
                row["placement"] = std::move(placement);
            }
            rows.emplace_back(std::move(row));
            if (item.require("upgrades_from").isString() &&
                item.require("upgrades_from").asString() == "infantry" &&
                includes(charts.require("extra_units").require("colonial_infantry").require("nations"), nation)) {
                auto colonial = rows.back().asObject();
                colonial["id"] = prefix + "colonial_infantry_to_motorized_infantry";
                colonial["upgrades_from"] = "colonial_infantry";
                colonial["derived_from"] = prefix + "colonial_infantry";
                colonial["source_refs"] = A{O{{"source_id","rulebook"},{"pdf_page",num(51)},{"section","8.4"}}};
                rows.emplace_back(std::move(colonial));
            }
        }
        for (const auto& [type, spec] : charts.require("extra_units").asObject()) {
            if (!includes(spec.require("nations"), nation)) continue;
            A costs, technology;
            for (int price : base->unit(type).purchaseCosts) costs.push_back(num(price));
            if (const auto* tech = spec.find("technology")) technology.push_back(*tech);
            const V* placement = spec.find("placement");
            rows.emplace_back(O{
                {"id",prefix+type},{"nation",nation},{"power_status",status},{"type",type},
                {"kind","purchase"},{"purchase_costs",costs},{"requires_technology",technology},
                {"available_from",nullptr},{"available_through",nullptr},{"forbids_technology",A{}},
                {"cap_group",type},{"cap_per_turn",num(2)},{"requires_flags",A{}},
                {"placement",placement ? *placement : V(A{"factory_supplied_capacity_held_since_turn_start","home_country"})},
                {"upgrades_from",nullptr},{"source_refs",reference(spec.require("group").asString())},
                {"notes",""}});
        }
    }
    data["world_charts"] = O{{"schema_version",num(1)},{"sources",std::move(sheets)},{"rows",std::move(rows)}};
    return Catalog::fromJson(V(std::move(data)));
}
} // namespace game::campaign::world
