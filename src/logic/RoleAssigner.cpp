// Раздача ролей: состав зависит от числа игроков, роли разыгрываются в WeightedLottery.

#include "logic/RoleAssigner.h"

#include <algorithm>

#include "core/Errors.h"
#include "core/WeightedLottery.h"

namespace maski {
namespace {

bool isRare(RoleKind kind) { return kind == RoleKind::Detective || kind == RoleKind::Maniac; }

}

std::vector<RoleKind> RoleAssigner::composition(int playerCount) {
    if (playerCount < 4) {
        throw ConfigError("Слишком мало игроков для раздачи ролей");
    }
    std::vector<RoleKind> roles;
    const int murderers = playerCount >= 10 ? 2 : 1;
    roles.insert(roles.end(), static_cast<std::size_t>(murderers), RoleKind::Murderer);
    roles.push_back(RoleKind::Sheriff);
    if (playerCount >= 5) roles.push_back(RoleKind::Doctor);
    if (playerCount >= 6) roles.push_back(RoleKind::Detective);
    if (playerCount >= 8) roles.push_back(RoleKind::Maniac);
    roles.resize(static_cast<std::size_t>(playerCount), RoleKind::Innocent);
    return roles;
}

std::vector<RoleKind> RoleAssigner::assign(int playerCount, Rng& rng, std::optional<RoleKind> forcedForHuman,
                                           double humanRareWeight) const {
    std::vector<RoleKind> special;
    const auto all = composition(playerCount);
    std::copy_if(all.begin(), all.end(), std::back_inserter(special),
                 [](RoleKind k) { return k != RoleKind::Innocent; });

    std::vector<RoleKind> result(static_cast<std::size_t>(playerCount), RoleKind::Innocent);
    std::vector<int> candidates;
    for (int i = 0; i < playerCount; ++i) candidates.push_back(i);

    if (forcedForHuman) {
        result[0] = *forcedForHuman;
        candidates.erase(candidates.begin());
        const auto it = std::find(special.begin(), special.end(), *forcedForHuman);
        if (it != special.end()) {
            special.erase(it);
        }
    }

    for (RoleKind role : special) {
        WeightedLottery<int> lottery;
        for (int id : candidates) {
            const double weight = (id == 0 && isRare(role)) ? humanRareWeight : 1.0;
            lottery.add(id, weight);
        }
        const int winner = lottery.extract(rng);
        result[static_cast<std::size_t>(winner)] = role;
        candidates.erase(std::remove(candidates.begin(), candidates.end(), winner), candidates.end());
    }
    return result;
}

}
