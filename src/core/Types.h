#pragma once

// Базовые типы предметной области: роли, команды, действия.
// Ничего не знает ни про консоль, ни про файлы.

#include <optional>
#include <random>
#include <string>
#include <string_view>

namespace maski {

using Rng = std::mt19937;

enum class Team { Innocents, Killers };

enum class RoleKind { Innocent, Murderer, Sheriff, Doctor, Detective, Maniac, Ghost };

enum class ActionType { Wait, Move, Secret, Melee, Throw, Shoot, Shield, Reveal, Signal };

enum class LifeState { Alive, Dead, Removed };

enum class Difficulty { Easy, Normal };

enum class Outcome { None, InnocentsWin, KillersWin };

std::string roleName(RoleKind kind);
std::string roleKey(RoleKind kind);
std::optional<RoleKind> roleFromKey(std::string_view key);
Team teamOf(RoleKind kind);
std::string teamName(Team team);
std::string actionVerb(ActionType type);

bool chance(Rng& rng, double probability);
int randomInt(Rng& rng, int lo, int hi);

}
