// Игрок: смена роли и знания о других игроках.

#include "core/Player.h"

#include <stdexcept>
#include <utility>

namespace maski {

Player::Player(int id, std::string name, bool human, std::unique_ptr<Role> role, std::string room)
    : id_(id),
      name_(std::move(name)),
      human_(human),
      role_(std::move(role)),
      originalRole_(role_ ? role_->kind() : RoleKind::Innocent),
      room_(std::move(room)) {
    if (!role_) {
        throw std::invalid_argument("Player: роль не может быть пустой");
    }
}

void Player::setRole(std::unique_ptr<Role> role) {
    if (!role) {
        throw std::invalid_argument("Player::setRole: роль не может быть пустой");
    }
    role_ = std::move(role);
}

bool Player::learnHostile(int playerId) {
    if (playerId == id_) {
        return false;
    }
    return knownHostiles_.insert(playerId).second;
}

std::optional<std::string> Player::lastSeenRoom(int playerId) const {
    const auto it = lastSeen_.find(playerId);
    if (it == lastSeen_.end()) {
        return std::nullopt;
    }
    return it->second;
}

}
