#pragma once

// RingBuffer<T> — собственный ШАБЛОННЫЙ КЛАСС (требование "Class templates").
// Кольцевой буфер фиксированной ёмкости: хранит последние N элементов.
// Используется как журнал событий партии (команда log).
//
// Класс сам владеет динамическим массивом, поэтому для него явно
// реализовано ПРАВИЛО ПЯТИ: деструктор, копирующие конструктор/присваивание,
// перемещающие конструктор/присваивание. Память держит std::unique_ptr<T[]>,
// так что ручного new/delete нет, а утечка невозможна даже при исключении.

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <utility>

namespace maski {

template <typename T>
class RingBuffer {
public:
    explicit RingBuffer(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) {
            throw std::invalid_argument("RingBuffer: ёмкость должна быть больше нуля");
        }
        data_ = std::make_unique<T[]>(capacity_);
    }

    ~RingBuffer() = default;

    RingBuffer(const RingBuffer& other)
        : capacity_(other.capacity_),
          head_(other.head_),
          size_(other.size_),
          data_(other.capacity_ > 0 ? std::make_unique<T[]>(other.capacity_) : nullptr) {
        std::copy(other.data_.get(), other.data_.get() + other.capacity_, data_.get());
    }

    RingBuffer& operator=(const RingBuffer& other) {
        if (this != &other) {
            RingBuffer copy(other);
            swap(copy);
        }
        return *this;
    }

    RingBuffer(RingBuffer&& other) noexcept
        : capacity_(std::exchange(other.capacity_, 0)),
          head_(std::exchange(other.head_, 0)),
          size_(std::exchange(other.size_, 0)),
          data_(std::move(other.data_)) {}

    RingBuffer& operator=(RingBuffer&& other) noexcept {
        if (this != &other) {
            RingBuffer moved(std::move(other));
            swap(moved);
        }
        return *this;
    }

    void swap(RingBuffer& other) noexcept {
        using std::swap;
        swap(capacity_, other.capacity_);
        swap(head_, other.head_);
        swap(size_, other.size_);
        swap(data_, other.data_);
    }

    template <typename U>
    void push(U&& value) {
        if (capacity_ == 0) {
            throw std::logic_error("RingBuffer: объект был перемещён и пуст");
        }
        const std::size_t pos = (head_ + size_) % capacity_;
        data_[pos] = std::forward<U>(value);
        if (size_ < capacity_) {
            ++size_;
        } else {
            head_ = (head_ + 1) % capacity_;
        }
    }

    const T& operator[](std::size_t index) const { return data_[(head_ + index) % capacity_]; }

    const T& at(std::size_t index) const {
        if (index >= size_) {
            throw std::out_of_range("RingBuffer: индекс вне диапазона");
        }
        return (*this)[index];
    }

    template <typename Func>
    void forEach(Func&& func) const {
        for (std::size_t i = 0; i < size_; ++i) {
            func((*this)[i]);
        }
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }
    bool empty() const noexcept { return size_ == 0; }
    void clear() noexcept {
        head_ = 0;
        size_ = 0;
    }

private:
    std::size_t capacity_ = 0;
    std::size_t head_ = 0;
    std::size_t size_ = 0;
    std::unique_ptr<T[]> data_;
};

}
