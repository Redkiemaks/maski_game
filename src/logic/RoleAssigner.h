#pragma once

// Раздача ролей. Отдельный класс — одна ответственность (буква S в SOLID).
// Порт RoleAssigner.lua из Roblox-версии: количество убийц зависит от
// числа игроков, редкие роли разыгрываются в лотерее с весами.

#include <optional>
#include <vector>

#include "core/Types.h"

namespace maski {

class RoleAssigner final {
public:
    static std::vector<RoleKind> composition(int playerCount);

    std::vector<RoleKind> assign(int playerCount, Rng& rng, std::optional<RoleKind> forcedForHuman,
                                 double humanRareWeight) const;
};

}
