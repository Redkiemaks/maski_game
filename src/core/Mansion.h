#pragma once

// Mansion — карта особняка: комнаты, обычные проходы и тайные ходы.
// Это граф: вершины — комнаты, рёбра — двери/лестницы.
// Класс спроектирован под rule of zero (всем владеют стандартные контейнеры).

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace maski {

struct Room {
    std::string id;
    std::string name;
    std::vector<std::string> exits;
    std::string secretTo;
    std::string secretHint;
    bool spawnable = true;
};

class Mansion final {
public:
    static Mansion createDefault();

    void addRoom(Room room);
    void connect(const std::string& a, const std::string& b);
    void addSecretPassage(const std::string& a, std::string hintA, const std::string& b, std::string hintB);

    bool contains(const std::string& id) const;
    const Room& room(const std::string& id) const;
    const std::vector<Room>& rooms() const noexcept { return rooms_; }
    int numberOf(const std::string& id) const;

    bool adjacent(const std::string& a, const std::string& b) const;
    bool hasSecret(const std::string& id) const;

    std::optional<std::string> nextStepTowards(const std::string& from, const std::string& to) const;

    std::optional<std::string> resolveRoom(std::string_view token) const;

    std::vector<std::string> spawnRooms() const;

private:
    Room& mutableRoom(const std::string& id);

    std::vector<Room> rooms_;
    std::unordered_map<std::string, std::size_t> index_;
};

}
