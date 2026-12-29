#include "game/world.hpp"
#include "game/campaign_audit.hpp"

namespace game::campaign {
std::shared_ptr<const Rules> worldRules() { return campaignRules(); }
}
