// Названия и ключи ролей, команды, случайные числа.

#include "core/Types.h"

#include <algorithm>
#include <array>
#include <stdexcept>

namespace maski {
namespace {

struct RoleInfo {
    RoleKind kind;
    const char* key;
    const char* name;
};

constexpr std::array<RoleInfo, 7> kRoles{{
    {RoleKind::Innocent, "innocent", "Невиновный"},
    {RoleKind::Murderer, "murderer", "Убийца"},
    {RoleKind::Sheriff, "sheriff", "Шериф"},
    {RoleKind::Doctor, "doctor", "Доктор"},
    {RoleKind::Detective, "detective", "Детектив"},
    {RoleKind::Maniac, "maniac", "Маньяк"},
    {RoleKind::Ghost, "ghost", "Призрак"},
}};

const RoleInfo& infoOf(RoleKind kind) {
    const auto it = std::find_if(kRoles.begin(), kRoles.end(),
                                 [kind](const RoleInfo& info) { return info.kind == kind; });
    if (it == kRoles.end()) {
        throw std::logic_error("Неизвестная роль");
    }
    return *it;
}

}

std::string roleName(RoleKind kind) { return infoOf(kind).name; }

std::string roleKey(RoleKind kind) { return infoOf(kind).key; }

std::optional<RoleKind> roleFromKey(std::string_view key) {
    const auto it = std::find_if(kRoles.begin(), kRoles.end(),
                                 [key](const RoleInfo& info) { return key == info.key; });
    if (it == kRoles.end()) {
        return std::nullopt;
    }
    return it->kind;
}

Team teamOf(RoleKind kind) {
    return (kind == RoleKind::Murderer || kind == RoleKind::Maniac) ? Team::Killers : Team::Innocents;
}

std::string teamName(Team team) { return team == Team::Killers ? "Убийцы" : "Невиновные"; }

std::string actionVerb(ActionType type) {
    switch (type) {
        case ActionType::Wait: return "wait";
        case ActionType::Move: return "go";
        case ActionType::Secret: return "secret";
        case ActionType::Melee: return "kill";
        case ActionType::Throw: return "throw";
        case ActionType::Shoot: return "shoot";
        case ActionType::Shield: return "shield";
        case ActionType::Reveal: return "reveal";
        case ActionType::Signal: return "signal";
    }
    return "?";
}

bool chance(Rng& rng, double probability) {
    if (probability <= 0.0) return false;
    if (probability >= 1.0) return true;
    std::bernoulli_distribution dist(probability);
    return dist(rng);
}

int randomInt(Rng& rng, int lo, int hi) {
    if (lo > hi) {
        throw std::invalid_argument("randomInt: lo > hi");
    }
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(rng);
}

}
