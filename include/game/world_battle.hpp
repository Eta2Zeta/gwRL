#pragma once

#include <array>
#include <string_view>

namespace game::campaign::world::battle {
// These names belong to the world scenario. A regional save never contains
// them, and adding them to the neural input would invalidate trained models.
inline constexpr char borderClash[] = "border_clash";
inline constexpr char coastalPorts[] = "coastal_ports";
inline constexpr char diversions[] = "diversions";
inline constexpr char kamikaze[] = "kamikaze";
inline constexpr char landingScreen[] = "landing_screen";
inline constexpr char portCrews[] = "port_crews";
inline constexpr char resumeScreen[] = "resume_screen";
inline constexpr char screeningRoutes[] = "screening_routes";
inline constexpr char specialSailing[] = "special";
inline constexpr char warStop[] = "war_stop";
inline constexpr std::array<std::string_view,10> fields{
    borderClash, coastalPorts, diversions, kamikaze, landingScreen,
    portCrews, resumeScreen, screeningRoutes, specialSailing, warStop
};
inline constexpr char portEmpty[] = "port_empty";
inline constexpr char clashComplete[] = "clash_complete";
inline constexpr std::array<std::string_view,2> outcomes{portEmpty,clashComplete};
} // namespace game::campaign::world::battle
