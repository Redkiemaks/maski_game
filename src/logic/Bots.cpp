// Две стратегии ботов: RandomBrain (случайные действия) и SmartBrain (поведение по роли).

#include "logic/Bots.h"

#include <algorithm>
#include <vector>

#include "core/Algorithms.h"
#include "core/Mansion.h"
#include "core/Player.h"
#include "core/World.h"

namespace maski {
namespace {

std::vector<const Player*> othersInRoom(const Player& self, const IGameView& game) {
    return collectIf(game.alivePlayersIn(self.room()), [&self](const Player* p) { return p->id() != self.id(); });
}

bool isPrey(const Player& hunter, const Player& other) {
    if (hunter.role().kind() == RoleKind::Maniac) {
        return other.role().kind() != RoleKind::Murderer && other.role().kind() != RoleKind::Maniac;
    }
    return other.role().team() == Team::Innocents;
}

Action wander(const Player& self, const IGameView& game, Rng& rng, double stayChance = 0.25) {
    if (chance(rng, stayChance)) {
        return Action::wait();
    }
    const auto& room = game.mansion().room(self.room());
    if (!room.secretTo.empty() && chance(rng, 0.15)) {
        return Action::secret();
    }
    if (room.exits.empty()) {
        return room.secretTo.empty() ? Action::wait() : Action::secret();
    }
    return Action::moveTo(pickRandom(room.exits, rng));
}

std::optional<Action> stepTowards(const Player& self, const IGameView& game, const std::string& target) {
    if (auto step = game.mansion().nextStepTowards(self.room(), target)) {
        return Action::moveTo(*step);
    }
    return std::nullopt;
}

std::optional<Action> fleeIfThreatened(const Player& self, const IGameView& game, Rng& rng) {
    const auto others = othersInRoom(self, game);
    const bool threatened =
        std::any_of(others.begin(), others.end(), [&self](const Player* p) { return self.knowsHostile(p->id()); });
    if (!threatened) {
        return std::nullopt;
    }
    const auto safeExits = collectIf(game.mansion().room(self.room()).exits, [&](const std::string& room) {
        const auto there = game.alivePlayersIn(room);
        return std::none_of(there.begin(), there.end(), [&self](const Player* p) { return self.knowsHostile(p->id()); });
    });
    if (safeExits.empty()) {
        return std::nullopt;
    }
    return Action::moveTo(pickRandom(safeExits, rng));
}

}

Action RandomBrain::decide(const Player& self, const IGameView& game, Rng& rng) {
    std::vector<Action> options{Action::wait()};
    const Role& role = self.role();
    const auto& room = game.mansion().room(self.room());

    if (role.canFly()) {
        for (const auto& r : game.mansion().rooms()) {
            if (r.id != self.room()) options.push_back(Action::moveTo(r.id));
        }
    } else {
        for (const auto& exit : room.exits) options.push_back(Action::moveTo(exit));
        if (!room.secretTo.empty()) options.push_back(Action::secret());
    }

    const auto others = othersInRoom(self, game);
    for (ActionType ability : role.abilities()) {
        if (!role.isReady(ability)) continue;
        const bool aggressive =
            ability == ActionType::Melee || ability == ActionType::Throw || ability == ActionType::Shoot;
        if (aggressive && !game.attacksAllowed()) continue;

        if (ability == ActionType::Signal) {
            options.push_back(Action::ability(ability));
        } else if (ability == ActionType::Throw) {
            for (const auto& exit : room.exits) {
                for (const Player* p : game.alivePlayersIn(exit)) options.push_back(Action::ability(ability, p->id()));
            }
        } else {
            for (const Player* p : others) options.push_back(Action::ability(ability, p->id()));
            if (ability == ActionType::Shield) options.push_back(Action::ability(ability, self.id()));
        }
    }
    return pickRandom(options, rng);
}

Action SmartBrain::decide(const Player& self, const IGameView& game, Rng& rng) {
    if (!self.isAlive()) {
        return decideGhost(self, game, rng);
    }
    switch (self.role().kind()) {
        case RoleKind::Murderer:
        case RoleKind::Maniac: return decideKiller(self, game, rng);
        case RoleKind::Sheriff: return decideSheriff(self, game, rng);
        default: return decideSupport(self, game, rng);
    }
}

Action SmartBrain::decideKiller(const Player& self, const IGameView& game, Rng& rng) const {
    const auto others = othersInRoom(self, game);
    const auto prey = collectIf(others, [&self](const Player* p) { return isPrey(self, *p); });
    const auto& room = game.mansion().room(self.room());

    if (game.attacksAllowed()) {
        if (prey.size() == 1 && others.size() == 1) {
            return Action::ability(ActionType::Melee, prey.front()->id());
        }
        if (!prey.empty() && chance(rng, 0.3)) {
            return Action::ability(ActionType::Melee, pickRandom(prey, rng)->id());
        }
        if (self.role().canUse(ActionType::Throw)) {
            for (const auto& exit : room.exits) {
                const auto there = game.alivePlayersIn(exit);
                if (there.size() == 1 && isPrey(self, *there.front()) && chance(rng, 0.5)) {
                    return Action::ability(ActionType::Throw, there.front()->id());
                }
            }
        }
    }

    auto huntingGrounds = collectIf(room.exits, [&](const std::string& exit) {
        const auto there = game.alivePlayersIn(exit);
        return std::any_of(there.begin(), there.end(), [&self](const Player* p) { return isPrey(self, *p); });
    });
    std::sort(huntingGrounds.begin(), huntingGrounds.end(), [&game](const std::string& a, const std::string& b) {
        return game.alivePlayersIn(a).size() < game.alivePlayersIn(b).size();
    });
    if (!huntingGrounds.empty() && chance(rng, 0.7)) {
        return Action::moveTo(huntingGrounds.front());
    }
    return wander(self, game, rng, 0.2);
}

Action SmartBrain::decideSheriff(const Player& self, const IGameView& game, Rng& rng) const {
    const auto others = othersInRoom(self, game);
    const auto targets = collectIf(others, [&self](const Player* p) { return self.knowsHostile(p->id()); });
    if (!targets.empty() && game.attacksAllowed() && self.role().isReady(ActionType::Shoot)) {
        return Action::ability(ActionType::Shoot, targets.front()->id());
    }
    for (int hostileId : self.knownHostiles()) {
        if (!game.playerById(hostileId).isAlive()) continue;
        if (const auto seen = self.lastSeenRoom(hostileId)) {
            if (auto step = stepTowards(self, game, *seen)) return *step;
        }
    }
    if (const auto signal = game.lastSignalRoom(); signal && chance(rng, 0.6)) {
        if (auto step = stepTowards(self, game, *signal)) return *step;
    }
    return wander(self, game, rng);
}

Action SmartBrain::decideSupport(const Player& self, const IGameView& game, Rng& rng) const {
    if (auto flee = fleeIfThreatened(self, game, rng)) {
        return *flee;
    }
    const auto others = othersInRoom(self, game);
    const Role& role = self.role();

    if (role.isReady(ActionType::Reveal) && !others.empty()) {
        const auto unknown = collectIf(others, [&self](const Player* p) { return !self.knowsHostile(p->id()); });
        if (!unknown.empty()) {
            return Action::ability(ActionType::Reveal, pickRandom(unknown, rng)->id());
        }
    }
    if (role.isReady(ActionType::Shield) && chance(rng, 0.4)) {
        auto candidates = collectIf(others, [&self](const Player* p) {
            return !p->isShielded() && !self.knowsHostile(p->id());
        });
        if (!self.isShielded()) candidates.push_back(&self);
        if (!candidates.empty()) {
            return Action::ability(ActionType::Shield, pickRandom(candidates, rng)->id());
        }
    }
    return wander(self, game, rng, 0.35);
}

Action SmartBrain::decideGhost(const Player& self, const IGameView& game, Rng& rng) const {
    if (self.role().isReady(ActionType::Signal)) {
        return Action::ability(ActionType::Signal);
    }
    const auto& rooms = game.mansion().rooms();
    const auto choices = collectIf(rooms, [&self](const Room& r) { return r.id != self.room(); });
    return Action::moveTo(pickRandom(choices, rng).id);
}

std::unique_ptr<IBotBrain> makeBrain(Difficulty difficulty) {
    if (difficulty == Difficulty::Easy) {
        return std::make_unique<RandomBrain>();
    }
    return std::make_unique<SmartBrain>();
}

}
