#pragma once

// Player — участник раунда (человек или бот).
// Владеет своей ролью через std::unique_ptr<Role> (единоличное владение).
// Rule of zero: копирование запрещено автоматически (из-за unique_ptr),
// перемещение разрешено и генерируется компилятором.

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>

#include "core/Role.h"
#include "core/Types.h"

namespace maski {

class Player final {
public:
    Player(int id, std::string name, bool human, std::unique_ptr<Role> role, std::string room);

    int id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    bool isHuman() const noexcept { return human_; }

    Role& role() noexcept { return *role_; }
    const Role& role() const noexcept { return *role_; }
    void setRole(std::unique_ptr<Role> role);

    RoleKind originalRole() const noexcept { return originalRole_; }
    void setOriginalRole(RoleKind kind) noexcept { originalRole_ = kind; }

    LifeState state() const noexcept { return state_; }
    void setState(LifeState state) noexcept { state_ = state; }
    bool isAlive() const noexcept { return state_ == LifeState::Alive; }

    const std::string& room() const noexcept { return room_; }
    void moveTo(std::string room) { room_ = std::move(room); }

    bool isShielded() const noexcept { return shielded_; }
    void setShielded(bool value) noexcept { shielded_ = value; }

    bool knowsHostile(int playerId) const { return knownHostiles_.count(playerId) > 0; }
    bool learnHostile(int playerId);
    const std::set<int>& knownHostiles() const noexcept { return knownHostiles_; }

    void see(int playerId, const std::string& room) { lastSeen_[playerId] = room; }
    std::optional<std::string> lastSeenRoom(int playerId) const;
    const std::map<int, std::string>& sightings() const noexcept { return lastSeen_; }

private:
    int id_;
    std::string name_;
    bool human_;
    std::unique_ptr<Role> role_;
    RoleKind originalRole_;
    LifeState state_ = LifeState::Alive;
    std::string room_;
    bool shielded_ = false;
    std::set<int> knownHostiles_;
    std::map<int, std::string> lastSeen_;
};

}
