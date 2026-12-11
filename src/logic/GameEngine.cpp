// Правила раунда: ходы, нападения, свидетели, победа, сохранение и загрузка.

#include "logic/GameEngine.h"

#include <algorithm>
#include <istream>
#include <limits>
#include <map>
#include <ostream>
#include <sstream>
#include <utility>

#include "core/Algorithms.h"
#include "core/Errors.h"
#include "logic/RoleAssigner.h"

namespace maski {
namespace {

const std::vector<std::string> kBotNames{"Ника",  "Олег", "Соня", "Тимур", "Варя", "Глеб",
                                         "Ксюша", "Марк", "Лиза", "Артём", "Даша"};
constexpr std::size_t kHistorySize = 80;
constexpr std::size_t kMaxListInSave = 64;

void expectToken(std::istream& in, const std::string& expected) {
    std::string token;
    if (!(in >> token) || token != expected) {
        throw PersistenceError("Повреждённое сохранение: ожидалось «" + expected + "»");
    }
}

void requireGood(const std::istream& in, const std::string& what) {
    if (!in) {
        throw PersistenceError("Повреждённое сохранение: " + what);
    }
}

std::string trim(const std::string& s) {
    const auto begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return {};
    const auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

}

GameEngine::GameEngine(GameConfig config, Mansion mansion)
    : config_(std::move(config)), mansion_(std::move(mansion)), history_(kHistorySize) {
    config_.validate();
    if (config_.seed == 0) {
        config_.seed = std::random_device{}();
        if (config_.seed == 0) config_.seed = 1;
    }
    rng_.seed(config_.seed);
}

void GameEngine::start() {
    if (started_) {
        throw GameError("Раунд уже начат");
    }
    const auto roles = RoleAssigner{}.assign(config_.playerCount, rng_, config_.forcedHumanRole,
                                             config_.rareRoleWeight);
    const auto spawns = mansion_.spawnRooms();
    players_.reserve(static_cast<std::size_t>(config_.playerCount));
    for (int i = 0; i < config_.playerCount; ++i) {
        std::string name = (i == kHumanId) ? config_.humanName : kBotNames.at(static_cast<std::size_t>(i - 1));
        players_.push_back(std::make_unique<Player>(i, std::move(name), i == kHumanId,
                                                    makeRole(roles[static_cast<std::size_t>(i)]),
                                                    pickRandom(spawns, rng_)));
    }
    createBrains();
    started_ = true;

    emit(GameEvent::everyone("Раунд начался! Особняк, игроков: " + std::to_string(config_.playerCount) +
                             ", ходов: " + std::to_string(config_.roundTurns) + "."));
    if (config_.graceTurns > 0) {
        emit(GameEvent::everyone("Первые " + std::to_string(config_.graceTurns) +
                                 " хода — льготный период: нападать нельзя. Разбегайтесь!"));
    }
    const auto everyone = allPlayers();
    for (const Player* p : everyone) {
        emit(GameEvent::only(p->id(), "Ваша роль: " + p->role().name() + ". " + p->role().description()));
        if (p->role().team() == Team::Killers) {
            const auto allies = collectIf(everyone, [p](const Player* o) {
                return o->id() != p->id() && o->role().team() == Team::Killers;
            });
            if (!allies.empty()) {
                emit(GameEvent::only(p->id(), "Ваши союзники: " + joinMapped(allies, ", ", [](const Player* o) {
                                                  return o->name() + " (" + o->role().name() + ")";
                                              })));
            }
        }
    }
}

void GameEngine::createBrains() {
    brains_.clear();
    for (const auto& p : players_) {
        if (!p->isHuman()) {
            brains_.emplace(p->id(), makeBrain(config_.difficulty));
        }
    }
}

void GameEngine::playTurn(const Action& humanAction) {
    if (!started_) throw GameError("Раунд ещё не начат");
    if (finished()) throw InvalidAction("Раунд уже закончен");
    apply(mutablePlayer(kHumanId), humanAction);
    updateOutcome();
    if (!finished()) runBots();
    if (!finished()) endTurn();
}

void GameEngine::playTurnAsSpectator() {
    if (!started_ || finished()) return;
    runBots();
    if (!finished()) endTurn();
}

bool GameEngine::canAct(const Player& player) const {
    return player.isAlive() || (player.state() == LifeState::Dead && player.role().kind() == RoleKind::Ghost);
}

void GameEngine::apply(Player& actor, const Action& action) {
    if (!canAct(actor)) {
        throw InvalidAction("Вы выбыли из игры и не можете действовать");
    }
    switch (action.type) {
        case ActionType::Wait:
            emit(GameEvent::only(actor.id(), "Вы затаились и ждёте."));
            return;

        case ActionType::Move: {
            if (!mansion_.contains(action.room)) {
                throw InvalidAction("Нет такой комнаты");
            }
            if (action.room == actor.room()) {
                throw InvalidAction("Вы уже здесь");
            }
            if (!actor.role().canFly() && !mansion_.adjacent(actor.room(), action.room)) {
                throw InvalidAction("Отсюда в «" + roomName(action.room) + "» не пройти. Посмотрите выходы (look)");
            }
            actor.moveTo(action.room);
            emit(GameEvent::only(actor.id(), "Вы переходите: " + roomName(action.room) + "."));
            return;
        }

        case ActionType::Secret: {
            if (!mansion_.hasSecret(actor.room())) {
                throw InvalidAction("Здесь нет тайного хода");
            }
            const std::string to = mansion_.room(actor.room()).secretTo;
            actor.moveTo(to);
            emit(GameEvent::only(actor.id(), "Вы проскальзываете тайным ходом и оказываетесь: " + roomName(to) + "."));
            return;
        }

        default: {
            Player* target = action.target >= 0 ? &mutablePlayer(action.target) : nullptr;
            if (!actor.role().canUse(action.type)) {
                throw InvalidAction("Роль «" + actor.role().name() + "» так не умеет. Список команд: help");
            }
            actor.role().use(action.type, actor, target, *this);
            return;
        }
    }
}

void GameEngine::runBots() {
    std::vector<int> order;
    for (const auto& p : players_) {
        if (!p->isHuman()) order.push_back(p->id());
    }
    std::shuffle(order.begin(), order.end(), rng_);

    for (int id : order) {
        if (finished()) break;
        Player& bot = mutablePlayer(id);
        if (!canAct(bot)) continue;
        const Action action = brains_.at(id)->decide(bot, *this, rng_);
        try {
            apply(bot, action);
        } catch (const InvalidAction&) {
        }
        updateOutcome();
    }
}

void GameEngine::endTurn() {
    std::for_each(players_.begin(), players_.end(), [](const std::unique_ptr<Player>& p) { p->role().onTurnEnd(); });
    updateSightings();
    shareRumours();
    ++turn_;
    if (config_.graceTurns > 0 && turn_ == config_.graceTurns + 1) {
        emit(GameEvent::everyone("Льготный период окончен — теперь нападать можно. Будьте осторожны!"));
    }
    if (outcome_ == Outcome::None && turn_ > config_.roundTurns) {
        outcome_ = Outcome::InnocentsWin;
        emit(GameEvent::everyone("Время вышло! Невиновные продержались до конца раунда."));
    }
}

void GameEngine::updateSightings() {
    for (auto& p : players_) {
        if (!p->isAlive()) continue;
        for (const Player* other : alivePlayersIn(p->room())) {
            if (other->id() != p->id()) p->see(other->id(), p->room());
        }
    }
}

void GameEngine::shareRumours() {
    std::map<std::string, std::vector<Player*>> byRoom;
    for (auto& p : players_) {
        if (p->isAlive() && p->role().team() == Team::Innocents) byRoom[p->room()].push_back(p.get());
    }
    for (auto& [room, group] : byRoom) {
        if (group.size() < 2) continue;
        for (Player* teller : group) {
            const std::vector<int> known(teller->knownHostiles().begin(), teller->knownHostiles().end());
            for (int hostileId : known) {
                const Player& hostile = playerById(hostileId);
                if (!hostile.isAlive()) continue;
                for (Player* listener : group) {
                    if (listener != teller && listener->learnHostile(hostileId)) {
                        emit(GameEvent::only(listener->id(), teller->name() + " шепчет вам: «" + hostile.name() +
                                                                 " — убийца, я точно знаю!»"));
                    }
                }
            }
        }
    }
}

void GameEngine::updateOutcome() {
    if (outcome_ != Outcome::None) return;
    const auto aliveOf = [this](Team team) {
        return std::count_if(players_.begin(), players_.end(), [team](const std::unique_ptr<Player>& p) {
            return p->isAlive() && p->role().team() == team;
        });
    };
    if (aliveOf(Team::Killers) == 0) {
        outcome_ = Outcome::InnocentsWin;
        emit(GameEvent::everyone("Все убийцы обезврежены! Победа невиновных."));
    } else if (aliveOf(Team::Innocents) == 0) {
        outcome_ = Outcome::KillersWin;
        emit(GameEvent::everyone("Невиновных не осталось. Победа убийц!"));
    }
}

bool GameEngine::attack(Player& attacker, Player& victim, const std::string& weapon) {
    if (!attacksAllowed()) {
        throw InvalidAction("Идёт льготный период — нападать пока нельзя");
    }
    if (!victim.isAlive()) {
        throw InvalidAction(victim.name() + " уже выбыл(а)");
    }
    const bool hostileAttack = attacker.role().team() == Team::Killers;
    const auto witnesses = idsInRoom(attacker.room(), {attacker.id(), victim.id()});
    if (hostileAttack) {
        std::for_each(witnesses.begin(), witnesses.end(), [&](int id) { mutablePlayer(id).learnHostile(attacker.id()); });
    }

    if (victim.isShielded()) {
        victim.setShielded(false);
        auto audience = witnesses;
        audience.push_back(victim.id());
        audience.push_back(attacker.id());
        emit(GameEvent::group(std::move(audience), "Щит Доктора спас " + victim.name() + " от удара (" + weapon +
                                                        ") — нападал(а) " + attacker.name() + "!"));
        if (hostileAttack) victim.learnHostile(attacker.id());
        return false;
    }

    if (attacker.room() != victim.room()) {
        emitToRoom(victim.room(), "Из комнаты «" + roomName(attacker.room()) + "» прилетел " + weapon + "!");
    }
    kill(victim, &attacker, weapon, witnesses);
    return true;
}

void GameEngine::kill(Player& victim, Player* killer, const std::string& how, const std::vector<int>& witnesses) {
    const RoleKind victimRole = victim.role().kind();
    victim.setState(LifeState::Dead);
    victim.setShielded(false);

    if (killer != nullptr) {
        emit(GameEvent::group(witnesses, "На ваших глазах " + killer->name() + " убивает " + victim.name() + " (" +
                                             how + ")!"));
        emit(GameEvent::only(killer->id(), "Вы устранили: " + victim.name() + " (" + how + ")."));
        emit(GameEvent::only(victim.id(), "Вас убил(а) " + killer->name() + " (" + how + ")."));
    }
    emit(GameEvent::everyone("Погиб(ла) " + victim.name() + ". Тело найдено: " + roomName(victim.room()) + "."));

    if (killer != nullptr && killer->role().kind() == RoleKind::Maniac) {
        if (victimRole == RoleKind::Sheriff) {
            outcome_ = Outcome::KillersWin;
            emit(GameEvent::everyone("Маньяк убил Шерифа! По правилам Убийца побеждает досрочно."));
        } else if (victimRole == RoleKind::Murderer) {
            killer->setState(LifeState::Removed);
            emit(GameEvent::everyone("Маньяк поднял руку на Убийцу и изгнан из особняка в лобби!"));
        }
    }
    maybeBecomeGhost(victim);
}

void GameEngine::maybeBecomeGhost(Player& victim) {
    if (teamOf(victim.originalRole()) != Team::Innocents || !chance(rng_, config_.ghostChance)) {
        return;
    }
    victim.setRole(makeRole(RoleKind::Ghost));
    emit(GameEvent::only(victim.id(), "Вы стали Призраком! " + victim.role().description()));
}

void GameEngine::eliminate(Player& victim, const std::string& reason) {
    if (!victim.isAlive()) return;
    victim.setState(LifeState::Dead);
    victim.setShielded(false);
    emit(GameEvent::everyone(victim.name() + " " + reason));
}

void GameEngine::emit(GameEvent event) {
    if (event.visibleTo(kHumanId)) {
        history_.push("[ход " + std::to_string(turn_) + "] " + event.text);
    }
    if (listener_ != nullptr) {
        listener_->onEvent(event);
    }
}

void GameEngine::emitToRoom(const std::string& room, std::string text) {
    auto ids = idsInRoom(room, {});
    if (!ids.empty()) {
        emit(GameEvent::group(std::move(ids), std::move(text)));
    }
}

Player* GameEngine::randomAliveKiller() {
    std::vector<Player*> killers;
    for (auto& p : players_) {
        if (p->isAlive() && p->role().team() == Team::Killers) killers.push_back(p.get());
    }
    return killers.empty() ? nullptr : pickRandom(killers, rng_);
}

const Player& GameEngine::playerById(int id) const {
    const auto it = std::find_if(players_.begin(), players_.end(),
                                 [id](const std::unique_ptr<Player>& p) { return p->id() == id; });
    if (it == players_.end()) {
        throw InvalidAction("Нет игрока с номером " + std::to_string(id) + " (список: players)");
    }
    return **it;
}

Player& GameEngine::mutablePlayer(int id) { return const_cast<Player&>(std::as_const(*this).playerById(id)); }

std::vector<const Player*> GameEngine::allPlayers() const {
    std::vector<const Player*> result;
    result.reserve(players_.size());
    std::transform(players_.begin(), players_.end(), std::back_inserter(result),
                   [](const std::unique_ptr<Player>& p) { return p.get(); });
    return result;
}

std::vector<const Player*> GameEngine::alivePlayersIn(const std::string& room) const {
    return collectIf(allPlayers(), [&room](const Player* p) { return p->isAlive() && p->room() == room; });
}

std::vector<int> GameEngine::idsInRoom(const std::string& room, const std::vector<int>& exclude) const {
    std::vector<int> ids;
    for (const Player* p : alivePlayersIn(room)) {
        if (std::find(exclude.begin(), exclude.end(), p->id()) == exclude.end()) ids.push_back(p->id());
    }
    return ids;
}

void GameEngine::save(std::ostream& out) const {
    out << "MASKI_SAVE " << kSaveVersion << '\n';
    out << "config " << config_.playerCount << ' ' << config_.roundTurns << ' ' << config_.graceTurns << ' '
        << static_cast<int>(config_.difficulty) << ' ' << config_.ghostChance << ' ' << config_.seed << '\n';
    out << "turn " << turn_ << '\n';
    out << "outcome " << static_cast<int>(outcome_) << '\n';
    out << "signal " << (signalRoom_ ? *signalRoom_ : "-") << '\n';
    out << "rng " << rng_ << '\n';
    out << "players " << players_.size() << '\n';
    for (const auto& p : players_) {
        out << "player " << p->id() << ' ' << (p->isHuman() ? 1 : 0) << ' ' << static_cast<int>(p->state()) << ' '
            << p->room() << ' ' << (p->isShielded() ? 1 : 0) << ' ' << roleKey(p->originalRole()) << ' '
            << roleKey(p->role().kind()) << '\n';
        out << p->name() << '\n';
        out << "state ";
        p->role().saveState(out);
        out << '\n';
        out << "known " << p->knownHostiles().size();
        for (int id : p->knownHostiles()) out << ' ' << id;
        out << '\n';
        out << "seen " << p->sightings().size();
        for (const auto& [id, room] : p->sightings()) out << ' ' << id << ' ' << room;
        out << '\n';
    }
    out << "history " << history_.size() << '\n';
    history_.forEach([&out](const std::string& line) { out << line << '\n'; });
    if (!out) {
        throw PersistenceError("Не удалось записать сохранение");
    }
}

std::unique_ptr<Player> GameEngine::readPlayer(std::istream& in, const Mansion& mansion, int expectedId) {
    expectToken(in, "player");
    int id = -1, human = 0, state = 0, shielded = 0;
    std::string room, originalKey, currentKey;
    in >> id >> human >> state >> room >> shielded >> originalKey >> currentKey;
    requireGood(in, "данные игрока");
    if (id != expectedId || state < 0 || state > 2 || !mansion.contains(room)) {
        throw PersistenceError("Повреждённое сохранение: некорректный игрок");
    }
    const auto original = roleFromKey(originalKey);
    const auto current = roleFromKey(currentKey);
    if (!original || !current) {
        throw PersistenceError("Повреждённое сохранение: неизвестная роль");
    }
    std::string name;
    in >> std::ws;
    std::getline(in, name);
    name = trim(name);
    if (name.empty()) {
        throw PersistenceError("Повреждённое сохранение: пустое имя игрока");
    }

    auto player = std::make_unique<Player>(id, std::move(name), human == 1, makeRole(*current), room);
    player->setOriginalRole(*original);
    player->setState(static_cast<LifeState>(state));
    player->setShielded(shielded != 0);

    expectToken(in, "state");
    player->role().loadState(in);

    expectToken(in, "known");
    std::size_t knownCount = 0;
    in >> knownCount;
    requireGood(in, "список подозреваемых");
    if (knownCount > kMaxListInSave) throw PersistenceError("Повреждённое сохранение: слишком длинный список");
    for (std::size_t i = 0; i < knownCount; ++i) {
        int hostile = -1;
        in >> hostile;
        player->learnHostile(hostile);
    }

    expectToken(in, "seen");
    std::size_t seenCount = 0;
    in >> seenCount;
    requireGood(in, "наблюдения");
    if (seenCount > kMaxListInSave) throw PersistenceError("Повреждённое сохранение: слишком длинный список");
    for (std::size_t i = 0; i < seenCount; ++i) {
        int other = -1;
        std::string where;
        in >> other >> where;
        if (!mansion.contains(where)) throw PersistenceError("Повреждённое сохранение: неизвестная комната");
        player->see(other, where);
    }
    requireGood(in, "данные игрока");
    return player;
}

std::unique_ptr<GameEngine> GameEngine::load(std::istream& in) {
    std::string magic;
    int version = 0;
    if (!(in >> magic >> version) || magic != "MASKI_SAVE") {
        throw PersistenceError("Это не файл сохранения Maski");
    }
    if (version != kSaveVersion) {
        throw PersistenceError("Неподдерживаемая версия сохранения: " + std::to_string(version));
    }

    GameConfig cfg;
    int difficulty = -1;
    expectToken(in, "config");
    in >> cfg.playerCount >> cfg.roundTurns >> cfg.graceTurns >> difficulty >> cfg.ghostChance >> cfg.seed;
    requireGood(in, "настройки");
    if (difficulty < 0 || difficulty > 1) throw PersistenceError("Повреждённое сохранение: сложность");
    cfg.difficulty = static_cast<Difficulty>(difficulty);

    std::unique_ptr<GameEngine> engine;
    try {
        engine = std::make_unique<GameEngine>(std::move(cfg), Mansion::createDefault());
    } catch (const ConfigError& e) {
        throw PersistenceError(std::string("Повреждённое сохранение: ") + e.what());
    }

    expectToken(in, "turn");
    in >> engine->turn_;
    expectToken(in, "outcome");
    int outcome = -1;
    in >> outcome;
    requireGood(in, "ход и итог");
    if (engine->turn_ < 1 || engine->turn_ > engine->config_.roundTurns + 1 || outcome < 0 || outcome > 2) {
        throw PersistenceError("Повреждённое сохранение: номер хода или итог");
    }
    engine->outcome_ = static_cast<Outcome>(outcome);

    expectToken(in, "signal");
    std::string signal;
    in >> signal;
    if (signal != "-") {
        if (!engine->mansion_.contains(signal)) throw PersistenceError("Повреждённое сохранение: комната знака");
        engine->signalRoom_ = signal;
    }

    expectToken(in, "rng");
    std::string rngLine;
    std::getline(in, rngLine);
    rngLine = trim(rngLine);
    if (rngLine != "-") {
        std::istringstream rngStream(rngLine);
        rngStream >> engine->rng_;
        if (!rngStream) throw PersistenceError("Повреждённое сохранение: состояние генератора");
    }

    expectToken(in, "players");
    std::size_t count = 0;
    in >> count;
    requireGood(in, "число игроков");
    if (count != static_cast<std::size_t>(engine->config_.playerCount)) {
        throw PersistenceError("Повреждённое сохранение: число игроков не совпадает с настройками");
    }
    for (std::size_t i = 0; i < count; ++i) {
        engine->players_.push_back(readPlayer(in, engine->mansion_, static_cast<int>(i)));
    }
    const auto humans = std::count_if(engine->players_.begin(), engine->players_.end(),
                                      [](const std::unique_ptr<Player>& p) { return p->isHuman(); });
    if (humans != 1 || !engine->players_.front()->isHuman()) {
        throw PersistenceError("Повреждённое сохранение: должен быть ровно один человек под номером 0");
    }

    expectToken(in, "history");
    std::size_t historyCount = 0;
    in >> historyCount;
    requireGood(in, "журнал");
    in.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    for (std::size_t i = 0; i < historyCount && i < kHistorySize; ++i) {
        std::string line;
        if (!std::getline(in, line)) throw PersistenceError("Повреждённое сохранение: журнал обрывается");
        engine->history_.push(std::move(line));
    }

    engine->started_ = true;
    engine->createBrains();
    return engine;
}

}
