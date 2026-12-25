#pragma once

#include "game/campaign.hpp"

namespace game::campaign {

inline constexpr char trainingActionSchema[] = "campaign-orders-v3";

// A versioned action interface for self-play. The ordinary campaignRules()
// retain the editable tabletop interface; completed game orders remain shared.
// It clears finished battles itself instead of offering their clearing clicks,
// and it takes an attack in Combat Movement as one order in parts: the zone,
// then how many of each group of identical units go (zone_orders.hpp).
std::shared_ptr<const Rules> trainingCampaignRules();

// Restored interface metadata is complete observable source state. Reject
// unknown versions or malformed records before committing a restored engine.
void validateTrainingActionState(const State&);

}  // namespace game::campaign
