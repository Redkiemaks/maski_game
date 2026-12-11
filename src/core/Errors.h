#pragma once

// Иерархия исключений игры. Все ошибки, которые может увидеть пользователь,
// наследуются от GameError — UI ловит их в одном месте.

#include <stdexcept>
#include <string>

namespace maski {

class GameError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class InvalidAction final : public GameError {
public:
    using GameError::GameError;
};

class ParseError final : public GameError {
public:
    using GameError::GameError;
};

class PersistenceError final : public GameError {
public:
    using GameError::GameError;
};

class ConfigError final : public GameError {
public:
    using GameError::GameError;
};

}
