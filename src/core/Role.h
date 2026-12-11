#pragma once

// Role — абстрактная роль игрока (ПОЛИМОРФИЗМ).
// Каждая конкретная роль (Шериф, Доктор...) — отдельный final-класс,
// который переопределяет (override) свои умения. Движку не нужно знать,
// какая именно роль у игрока: он просто вызывает role.use(...).
//
// Роль — полиморфный базовый класс, поэтому копирование и перемещение
// запрещены (иначе возможна "срезка" объекта). Владеют ролями через
// std::unique_ptr<Role>. Это тоже правило пяти: все 5 функций объявлены явно.

#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

#include "core/Types.h"

namespace maski {

class Player;
class IWorld;

class Role {
public:
    virtual ~Role() = default;
    Role(const Role&) = delete;
    Role& operator=(const Role&) = delete;
    Role(Role&&) = delete;
    Role& operator=(Role&&) = delete;

    virtual RoleKind kind() const noexcept = 0;
    virtual std::string description() const = 0;

    Team team() const noexcept { return teamOf(kind()); }
    std::string name() const { return roleName(kind()); }

    virtual std::vector<ActionType> abilities() const { return {}; }
    bool canUse(ActionType action) const;

    virtual bool isReady(ActionType action) const { return canUse(action); }

    virtual bool canFly() const noexcept { return false; }
    virtual std::string status() const { return {}; }

    virtual void use(ActionType action, Player& self, Player* target, IWorld& world);

    virtual void onTurnEnd() {}

    virtual void saveState(std::ostream& /*out*/) const {}
    virtual void loadState(std::istream& /*in*/) {}

protected:
    Role() = default;
};

std::unique_ptr<Role> makeRole(RoleKind kind);

}
