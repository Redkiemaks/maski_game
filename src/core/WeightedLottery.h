#pragma once

// WeightedLottery<T> — второй собственный ШАБЛОННЫЙ КЛАСС.
// Лотерея "с билетами": чем больше вес, тем выше шанс выпасть.
// Как в Roblox-версии: шанс получить редкую роль можно "бустануть".
// Класс спроектирован под rule of zero: всем владеет std::vector.

#include <cstddef>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace maski {

template <typename T>
class WeightedLottery {
public:
    void add(T item, double weight) {
        if (!(weight > 0.0)) {
            throw std::invalid_argument("WeightedLottery: вес должен быть положительным");
        }
        entries_.push_back(Entry{std::move(item), weight});
    }

    bool empty() const noexcept { return entries_.empty(); }
    std::size_t size() const noexcept { return entries_.size(); }

    template <typename URBG>
    T extract(URBG& rng) {
        const std::size_t index = pickIndex(rng);
        T result = std::move(entries_[index].item);
        entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(index));
        return result;
    }

    template <typename URBG>
    const T& peek(URBG& rng) const {
        return entries_[pickIndex(rng)].item;
    }

private:
    struct Entry {
        T item;
        double weight;
    };

    double totalWeight() const {
        return std::accumulate(entries_.begin(), entries_.end(), 0.0,
                               [](double sum, const Entry& e) { return sum + e.weight; });
    }

    template <typename URBG>
    std::size_t pickIndex(URBG& rng) const {
        if (entries_.empty()) {
            throw std::logic_error("WeightedLottery: лотерея пуста");
        }
        std::uniform_real_distribution<double> dist(0.0, totalWeight());
        double ticket = dist(rng);
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            if (ticket < entries_[i].weight) {
                return i;
            }
            ticket -= entries_[i].weight;
        }
        return entries_.size() - 1;
    }

    std::vector<Entry> entries_;
};

}
