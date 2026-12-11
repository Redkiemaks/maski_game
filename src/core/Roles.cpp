// Умения всех ролей. Сначала проверки (InvalidAction), потом изменение состояния.

#include "core/Roles.h"

#include <algorithm>
#include <istream>
#include <ostream>

#include "core/Errors.h"
#include "core/Mansion.h"
#include "core/Player.h"
#include "core/World.h"

namespace maski {
namespace {

void requireTarget(const Player* target) {
    if (target == nullptr) {
        throw InvalidAction("Укажите цель — номер игрока, например: shoot 3");
    }
}

void requireLivingTarget(const Player& self, const Player* target) {
    requireTarget(target);
    if (target->id() == self.id()) {
        throw InvalidAction("Нельзя выбрать целью себя");
    }
    if (!target->isAlive()) {
        throw InvalidAction(target->name() + " уже выбыл(а) из игры");
    }
}

void requireSameRoom(const Player& self, const Player* target) {
    requireLivingTarget(self, target);
    if (target->room() != self.room()) {
        throw InvalidAction(target->name() + " не в вашей комнате");
    }
}

void requireAttacksAllowed(const IWorld& world) {
    if (!world.attacksAllowed()) {
        throw InvalidAction("Идёт льготный период — нападать пока нельзя");
    }
}

void requireNotAlly(const Player& self, const Player& target) {
    if (target.role().team() == self.role().team() && self.role().team() == Team::Killers) {
        throw InvalidAction(target.name() + " — ваш союзник");
    }
}

int readBounded(std::istream& in, int lo, int hi, const char* what) {
    int value = 0;
    if (!(in >> value) || value < lo || value > hi) {
        throw PersistenceError(std::string("Повреждённое сохранение: ") + what);
    }
    return value;
}

}

bool Role::canUse(ActionType action) const {
    const auto list = abilities();
    return std::find(list.begin(), list.end(), action) != list.end();
}

void Role::use(ActionType action, Player& /*self*/, Player* /*target*/, IWorld& /*world*/) {
    throw InvalidAction("Роль «" + name() + "» не умеет: " + actionVerb(action));
}

std::unique_ptr<Role> makeRole(RoleKind kind) {
    switch (kind) {
        case RoleKind::Innocent: return std::make_unique<InnocentRole>();
        case RoleKind::Murderer: return std::make_unique<MurdererRole>();
        case RoleKind::Sheriff: return std::make_unique<SheriffRole>();
        case RoleKind::Doctor: return std::make_unique<DoctorRole>();
        case RoleKind::Detective: return std::make_unique<DetectiveRole>();
        case RoleKind::Maniac: return std::make_unique<ManiacRole>();
        case RoleKind::Ghost: return std::make_unique<GhostRole>();
    }
    throw std::logic_error("makeRole: неизвестная роль");
}

std::string InnocentRole::description() const {
    return "Особых умений нет. Выживите до конца раунда и не попадитесь Убийце.";
}

std::string MurdererRole::description() const {
    return "Устраните всех невиновных. kill <№> — удар ножом в своей комнате, "
           "throw <№> — бросок ножа в соседнюю комнату (60% попадания). Нож всегда возвращается.";
}

void MurdererRole::use(ActionType action, Player& self, Player* target, IWorld& world) {
    switch (action) {
        case ActionType::Melee: melee(self, target, world); return;
        case ActionType::Throw: throwKnife(self, target, world); return;
        default: Role::use(action, self, target, world);
    }
}

void MurdererRole::melee(Player& self, Player* target, IWorld& world) {
    requireAttacksAllowed(world);
    requireSameRoom(self, target);
    requireNotAlly(self, *target);
    world.attack(self, *target, "нож");
}

void MurdererRole::throwKnife(Player& self, Player* target, IWorld& world) {
    requireAttacksAllowed(world);
    requireLivingTarget(self, target);
    requireNotAlly(self, *target);
    if (target->room() == self.room()) {
        throw InvalidAction("Цель рядом — бейте ножом: kill " + std::to_string(target->id()));
    }
    if (!world.mansion().adjacent(self.room(), target->room())) {
        throw InvalidAction("Нож долетит только до соседней комнаты");
    }
    if (chance(world.rng(), kThrowAccuracy)) {
        world.attack(self, *target, "брошенный нож");
    } else {
        world.emit(GameEvent::only(self.id(), "Промах! Нож пролетел мимо " + target->name() + " и вернулся к вам."));
        world.emitToRoom(target->room(), "Мимо со свистом пролетел нож — из комнаты «" +
                                              world.mansion().room(self.room()).name + "»!");
    }
}

std::string SheriffRole::description() const {
    return "Найдите и застрелите убийц. shoot <№> — выстрел в своей комнате. "
           "Патронов 3. Застрелите невиновного — погибнете сами!";
}

std::string SheriffRole::status() const {
    return "патроны: " + std::to_string(ammo_) + "/" + std::to_string(kMaxAmmo);
}

void SheriffRole::use(ActionType action, Player& self, Player* target, IWorld& world) {
    if (action != ActionType::Shoot) {
        Role::use(action, self, target, world);
        return;
    }
    requireAttacksAllowed(world);
    requireSameRoom(self, target);
    if (ammo_ == 0) {
        throw InvalidAction("Патроны закончились");
    }
    --ammo_;
    const bool targetWasInnocent = target->role().team() == Team::Innocents;
    const bool killed = world.attack(self, *target, "револьвер");
    if (killed && targetWasInnocent) {
        world.eliminate(self, "застрелил(а) невиновного и не пережил(а) этого.");
    }
}

void SheriffRole::saveState(std::ostream& out) const { out << ammo_; }

void SheriffRole::loadState(std::istream& in) { ammo_ = readBounded(in, 0, kMaxAmmo, "патроны шерифа"); }

std::string DoctorRole::description() const {
    return "Защищайте невиновных. shield <№> — поставить щит на игрока в своей комнате "
           "(можно на себя). Щит отражает одну атаку. Щитов 2.";
}

std::string DoctorRole::status() const {
    return "щиты: " + std::to_string(shields_) + "/" + std::to_string(kMaxShields);
}

void DoctorRole::use(ActionType action, Player& self, Player* target, IWorld& world) {
    if (action != ActionType::Shield) {
        Role::use(action, self, target, world);
        return;
    }
    requireTarget(target);
    if (!target->isAlive()) {
        throw InvalidAction(target->name() + " уже выбыл(а) из игры");
    }
    if (target->room() != self.room()) {
        throw InvalidAction(target->name() + " не в вашей комнате");
    }
    if (target->isShielded()) {
        throw InvalidAction("На " + target->name() + " уже стоит щит");
    }
    if (shields_ == 0) {
        throw InvalidAction("Щиты закончились");
    }
    --shields_;
    target->setShielded(true);
    world.emit(GameEvent::only(self.id(), "Вы поставили щит на: " + target->name() + "."));
    if (target->id() != self.id()) {
        world.emit(GameEvent::only(target->id(), "Доктор " + self.name() + " поставил(а) на вас щит."));
    }
}

void DoctorRole::saveState(std::ostream& out) const { out << shields_; }

void DoctorRole::loadState(std::istream& in) { shields_ = readBounded(in, 0, kMaxShields, "щиты доктора"); }

std::string DetectiveRole::description() const {
    return "Узнавайте роли. reveal <№> — тайно узнать роль игрока в своей комнате. "
           "Перезарядка 3 хода. Узнанное можно 'нашептать' союзникам, оказавшись с ними в одной комнате.";
}

std::string DetectiveRole::status() const {
    return cooldown_ == 0 ? "проверка готова" : "перезарядка: " + std::to_string(cooldown_);
}

void DetectiveRole::use(ActionType action, Player& self, Player* target, IWorld& world) {
    if (action != ActionType::Reveal) {
        Role::use(action, self, target, world);
        return;
    }
    requireSameRoom(self, target);
    if (cooldown_ > 0) {
        throw InvalidAction("Проверка перезаряжается: ещё " + std::to_string(cooldown_) + " ход(а)");
    }
    cooldown_ = kCooldown;
    world.emit(GameEvent::only(self.id(), "Проверка: " + target->name() + " — " + target->role().name() + "."));
    if (target->role().team() == Team::Killers) {
        self.learnHostile(target->id());
    }
}

void DetectiveRole::onTurnEnd() {
    if (cooldown_ > 0) --cooldown_;
}

void DetectiveRole::saveState(std::ostream& out) const { out << cooldown_; }

void DetectiveRole::loadState(std::istream& in) {
    cooldown_ = readBounded(in, 0, kCooldown, "перезарядка детектива");
}

std::string ManiacRole::description() const {
    return "Убивайте всех подряд топором: kill <№>. Особые правила: убьёте Шерифа — Убийца "
           "сразу побеждает; убьёте самого Убийцу — вас изгонят в лобби.";
}

void ManiacRole::use(ActionType action, Player& self, Player* target, IWorld& world) {
    if (action != ActionType::Melee) {
        Role::use(action, self, target, world);
        return;
    }
    requireAttacksAllowed(world);
    requireSameRoom(self, target);
    world.attack(self, *target, "топор");
}

std::string GhostRole::description() const {
    return "Вы погибли, но стали Призраком. Летайте сквозь стены (go <любая комната>) и "
           "подавайте знак: signal — в комнате, где сейчас убийца, замигает свет. Перезарядка 3 хода.";
}

std::string GhostRole::status() const {
    return cooldown_ == 0 ? "знак готов" : "перезарядка: " + std::to_string(cooldown_);
}

void GhostRole::use(ActionType action, Player& self, Player* target, IWorld& world) {
    if (action != ActionType::Signal) {
        Role::use(action, self, target, world);
        return;
    }
    if (cooldown_ > 0) {
        throw InvalidAction("Силы ещё не восстановились: " + std::to_string(cooldown_) + " ход(а)");
    }
    const Player* killer = world.randomAliveKiller();
    if (killer == nullptr) {
        throw InvalidAction("Убийц в особняке не осталось");
    }
    cooldown_ = kCooldown;
    const std::string room = killer->room();
    world.setSignalRoom(room);
    world.emit(GameEvent::everyone("[!] В комнате «" + world.mansion().room(room).name +
                                   "» замигал свет и хлопнула дверь... Призрак подаёт знак."));
    world.emit(GameEvent::only(self.id(), "Вы указали на комнату, где прячется " + killer->name() + "."));
}

void GhostRole::onTurnEnd() {
    if (cooldown_ > 0) --cooldown_;
}

void GhostRole::saveState(std::ostream& out) const { out << cooldown_; }

void GhostRole::loadState(std::istream& in) { cooldown_ = readBounded(in, 0, kCooldown, "перезарядка призрака"); }

}
