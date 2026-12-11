// Карта особняка: комнаты, проходы, тайные ходы, поиск пути (BFS).

#include "core/Mansion.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <queue>
#include <unordered_map>
#include <utility>

#include "core/Errors.h"

namespace maski {

Mansion Mansion::createDefault() {
    Mansion m;
    m.addRoom({"hall", "Холл", {}, {}, {}, true});
    m.addRoom({"living", "Гостиная", {}, {}, {}, true});
    m.addRoom({"kitchen", "Кухня", {}, {}, {}, true});
    m.addRoom({"garage", "Гараж", {}, {}, {}, true});
    m.addRoom({"garden", "Сад", {}, {}, {}, true});
    m.addRoom({"office", "Кабинет", {}, {}, {}, true});
    m.addRoom({"toilet", "Туалет", {}, {}, {}, true});
    m.addRoom({"basement", "Подвал", {}, {}, {}, true});
    m.addRoom({"corridor", "Коридор 2-го этажа", {}, {}, {}, true});
    m.addRoom({"bedroom", "Спальня", {}, {}, {}, true});
    m.addRoom({"billiard", "Бильярдная", {}, {}, {}, true});
    m.addRoom({"attic", "Чердак", {}, {}, {}, false});

    m.connect("hall", "living");
    m.connect("hall", "kitchen");
    m.connect("hall", "office");
    m.connect("hall", "toilet");
    m.connect("hall", "basement");
    m.connect("hall", "corridor");
    m.connect("kitchen", "garage");
    m.connect("garage", "garden");
    m.connect("garden", "living");
    m.connect("corridor", "bedroom");
    m.connect("corridor", "billiard");

    m.addSecretPassage("living", "Картина на стене висит криво — за ней что-то есть.",
                       "attic", "В полу люк — он ведёт за картину в гостиной.");
    m.addSecretPassage("toilet", "Зеркало над раковиной слегка отходит от стены.",
                       "kitchen", "Холодильник подозрительно легко отодвигается.");
    return m;
}

void Mansion::addRoom(Room room) {
    if (room.id.empty() || contains(room.id)) {
        throw ConfigError("Комната с пустым или повторяющимся id: " + room.id);
    }
    index_.emplace(room.id, rooms_.size());
    rooms_.push_back(std::move(room));
}

void Mansion::connect(const std::string& a, const std::string& b) {
    if (a == b) {
        throw ConfigError("Комната не может вести сама в себя: " + a);
    }
    Room& ra = mutableRoom(a);
    Room& rb = mutableRoom(b);
    if (adjacent(a, b)) {
        return;
    }
    ra.exits.push_back(b);
    rb.exits.push_back(a);
}

void Mansion::addSecretPassage(const std::string& a, std::string hintA, const std::string& b, std::string hintB) {
    Room& ra = mutableRoom(a);
    Room& rb = mutableRoom(b);
    ra.secretTo = b;
    ra.secretHint = std::move(hintA);
    rb.secretTo = a;
    rb.secretHint = std::move(hintB);
}

bool Mansion::contains(const std::string& id) const { return index_.count(id) > 0; }

const Room& Mansion::room(const std::string& id) const {
    const auto it = index_.find(id);
    if (it == index_.end()) {
        throw InvalidAction("Нет такой комнаты: " + id);
    }
    return rooms_[it->second];
}

Room& Mansion::mutableRoom(const std::string& id) {
    const auto it = index_.find(id);
    if (it == index_.end()) {
        throw ConfigError("Нет такой комнаты: " + id);
    }
    return rooms_[it->second];
}

int Mansion::numberOf(const std::string& id) const {
    const auto it = index_.find(id);
    return it == index_.end() ? 0 : static_cast<int>(it->second) + 1;
}

bool Mansion::adjacent(const std::string& a, const std::string& b) const {
    const auto& exits = room(a).exits;
    return std::any_of(exits.begin(), exits.end(), [&b](const std::string& e) { return e == b; });
}

bool Mansion::hasSecret(const std::string& id) const { return !room(id).secretTo.empty(); }

std::optional<std::string> Mansion::nextStepTowards(const std::string& from, const std::string& to) const {
    if (from == to || !contains(from) || !contains(to)) {
        return std::nullopt;
    }
    std::unordered_map<std::string, std::string> firstStep;
    std::queue<std::string> queue;
    for (const auto& exit : room(from).exits) {
        firstStep.emplace(exit, exit);
        queue.push(exit);
    }
    while (!queue.empty()) {
        const std::string current = queue.front();
        queue.pop();
        if (current == to) {
            return firstStep.at(current);
        }
        for (const auto& next : room(current).exits) {
            if (next != from && firstStep.count(next) == 0) {
                firstStep.emplace(next, firstStep.at(current));
                queue.push(next);
            }
        }
    }
    return std::nullopt;
}

std::optional<std::string> Mansion::resolveRoom(std::string_view token) const {
    std::string lower(token);
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (contains(lower)) {
        return lower;
    }
    int number = 0;
    const auto [ptr, ec] = std::from_chars(lower.data(), lower.data() + lower.size(), number);
    if (ec == std::errc{} && ptr == lower.data() + lower.size() && number >= 1 &&
        number <= static_cast<int>(rooms_.size())) {
        return rooms_[static_cast<std::size_t>(number - 1)].id;
    }
    return std::nullopt;
}

std::vector<std::string> Mansion::spawnRooms() const {
    std::vector<std::string> result;
    for (const auto& r : rooms_) {
        if (r.spawnable) {
            result.push_back(r.id);
        }
    }
    return result;
}

}
