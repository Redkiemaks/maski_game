#pragma once

// Обобщённые ШАБЛОННЫЕ ФУНКЦИИ (требование "Function templates", нужно минимум 2).
// Используются в прикладной логике: движок, боты, UI.

#include <algorithm>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace maski {

template <typename T, typename URBG>
const T& pickRandom(const std::vector<T>& items, URBG& rng) {
    if (items.empty()) {
        throw std::invalid_argument("pickRandom: пустая коллекция");
    }
    std::uniform_int_distribution<std::size_t> dist(0, items.size() - 1);
    return items[dist(rng)];
}

template <typename Container, typename Predicate>
auto collectIf(const Container& items, Predicate pred) {
    std::vector<typename Container::value_type> result;
    std::copy_if(std::begin(items), std::end(items), std::back_inserter(result), pred);
    return result;
}

template <typename Container, typename Projection>
std::string joinMapped(const Container& items, std::string_view separator, Projection proj) {
    std::string result;
    bool first = true;
    for (const auto& item : items) {
        if (!first) {
            result += separator;
        }
        result += proj(item);
        first = false;
    }
    return result;
}

}
