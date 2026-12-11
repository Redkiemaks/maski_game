#pragma once

// Конкретные роли. Все помечены final (от них никто не наследуется),
// все переопределяемые методы помечены override.

#include "core/Role.h"

namespace maski {

class InnocentRole final : public Role {
public:
    RoleKind kind() const noexcept override { return RoleKind::Innocent; }
    std::string description() const override;
};

class MurdererRole final : public Role {
public:
    static constexpr double kThrowAccuracy = 0.6;

    RoleKind kind() const noexcept override { return RoleKind::Murderer; }
    std::string description() const override;
    std::vector<ActionType> abilities() const override { return {ActionType::Melee, ActionType::Throw}; }
    std::string status() const override { return "нож при себе"; }
    void use(ActionType action, Player& self, Player* target, IWorld& world) override;

private:
    void melee(Player& self, Player* target, IWorld& world);
    void throwKnife(Player& self, Player* target, IWorld& world);
};

class SheriffRole final : public Role {
public:
    static constexpr int kMaxAmmo = 3;

    RoleKind kind() const noexcept override { return RoleKind::Sheriff; }
    std::string description() const override;
    std::vector<ActionType> abilities() const override { return {ActionType::Shoot}; }
    bool isReady(ActionType action) const override { return canUse(action) && ammo_ > 0; }
    std::string status() const override;
    void use(ActionType action, Player& self, Player* target, IWorld& world) override;
    void saveState(std::ostream& out) const override;
    void loadState(std::istream& in) override;

    int ammo() const noexcept { return ammo_; }

private:
    int ammo_ = kMaxAmmo;
};

class DoctorRole final : public Role {
public:
    static constexpr int kMaxShields = 2;

    RoleKind kind() const noexcept override { return RoleKind::Doctor; }
    std::string description() const override;
    std::vector<ActionType> abilities() const override { return {ActionType::Shield}; }
    bool isReady(ActionType action) const override { return canUse(action) && shields_ > 0; }
    std::string status() const override;
    void use(ActionType action, Player& self, Player* target, IWorld& world) override;
    void saveState(std::ostream& out) const override;
    void loadState(std::istream& in) override;

private:
    int shields_ = kMaxShields;
};

class DetectiveRole final : public Role {
public:
    static constexpr int kCooldown = 3;

    RoleKind kind() const noexcept override { return RoleKind::Detective; }
    std::string description() const override;
    std::vector<ActionType> abilities() const override { return {ActionType::Reveal}; }
    bool isReady(ActionType action) const override { return canUse(action) && cooldown_ == 0; }
    std::string status() const override;
    void use(ActionType action, Player& self, Player* target, IWorld& world) override;
    void onTurnEnd() override;
    void saveState(std::ostream& out) const override;
    void loadState(std::istream& in) override;

private:
    int cooldown_ = 0;
};

class ManiacRole final : public Role {
public:
    RoleKind kind() const noexcept override { return RoleKind::Maniac; }
    std::string description() const override;
    std::vector<ActionType> abilities() const override { return {ActionType::Melee}; }
    std::string status() const override { return "топор при себе"; }
    void use(ActionType action, Player& self, Player* target, IWorld& world) override;
};

class GhostRole final : public Role {
public:
    static constexpr int kCooldown = 3;

    RoleKind kind() const noexcept override { return RoleKind::Ghost; }
    std::string description() const override;
    std::vector<ActionType> abilities() const override { return {ActionType::Signal}; }
    bool isReady(ActionType action) const override { return canUse(action) && cooldown_ == 0; }
    bool canFly() const noexcept override { return true; }
    std::string status() const override;
    void use(ActionType action, Player& self, Player* target, IWorld& world) override;
    void onTurnEnd() override;
    void saveState(std::ostream& out) const override;
    void loadState(std::istream& in) override;

private:
    int cooldown_ = 0;
};

}
