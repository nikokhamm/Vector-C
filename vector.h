#pragma once

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace ct {

template <typename T>
class Vector {
  static_assert(
      (std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T> &&
       std::is_nothrow_swappable_v<T>) ||
      (std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>)
  );

public:
  using ValueType = T;

  using Reference = T&;
  using ConstReference = const T&;

  using Pointer = T*;
  using ConstPointer = const T*;

  using Iterator = Pointer;
  using ConstIterator = ConstPointer;

private:
  Pointer data_;
  size_t size_;
  size_t capacity_;

  Pointer alloc(size_t n) {
    return static_cast<T*>(operator new(sizeof(T) * n, std::align_val_t{alignof(T)}));
  }

  void dealloc(Pointer data) {
    operator delete(data, std::align_val_t{alignof(T)});
  }

  void destroy_range(Pointer data, size_t range_size) {
    for (size_t i = range_size; i > 0; --i) {
      data[i - 1].~T();
    }
  }

public:
  // O(1) nothrow
  Vector() noexcept
      : data_(nullptr)
      , size_(0)
      , capacity_(0) {}

  // O(N) strong
  Vector(const Vector& other)
      : data_(nullptr)
      , size_(other.size())
      , capacity_(other.size()) {
    if (empty()) {
      return;
    }
    data_ = alloc(capacity());
    size_t i = 0;
    try {
      for (; i < size(); ++i) {
        new (data() + i) T(other.data()[i]);
      }
    } catch (...) {
      destroy_range(data(), i);
      dealloc(data());
      throw;
    }
  }

  // O(1) nothrow
  Vector(Vector&& other) noexcept
      : Vector() {
    swap(other);
  }

  // O(N) strong
  Vector& operator=(const Vector& other) {
    if (this == &other) {
      return *this;
    }
    Vector tmp(other);
    swap(tmp);
    return *this;
  }

  // O(N) nothrow
  Vector& operator=(Vector&& other) noexcept {
    if (this == &other) {
      return *this;
    }
    Vector(std::move(other)).swap(*this);
    return *this;
  }

  // O(N) nothrow
  ~Vector() noexcept {
    destroy_range(data(), size());
    dealloc(data());
  }

private:
  Vector(Vector& other, size_t capacity)
      : data_(alloc(capacity))
      , size_(std::min(other.size(), capacity))
      , capacity_(capacity) {
    size_t i = 0;
    try {
      for (; i < size_; ++i) {
        new (data() + i) T(std::move_if_noexcept(other.data_[i]));
      }
    } catch (...) {
      destroy_range(data(), i);
      dealloc(data());
      throw;
    }
  }

public:
  // O(1) nothrow
  Reference operator[](size_t index) noexcept {
    return data()[index];
  }

  // O(1) nothrow
  ConstReference operator[](size_t index) const noexcept {
    return data()[index];
  }

  // O(1) nothrow
  Pointer data() noexcept {
    return data_;
  }

  // O(1) nothrow
  ConstPointer data() const noexcept {
    return data_;
  }

  // O(1) nothrow
  size_t size() const noexcept {
    return size_;
  }

  // O(1) nothrow
  Reference front() noexcept {
    return data()[0];
  }

  // O(1) nothrow
  ConstReference front() const noexcept {
    return data()[0];
  }

  // O(1) nothrow
  Reference back() noexcept {
    return data()[size_ - 1];
  }

  // O(1) nothrow
  ConstReference back() const noexcept {
    return data()[size_ - 1];
  }

  template <typename F>
  void push_back_impl(F construct) {
    if (size_ < capacity_) {
      construct(data() + size_);
      size_++;
      return;
    }

    size_t newcap = 1 + capacity_ * 2;
    T* newdata = alloc(newcap);

    size_t i = 0;
    bool constructed = false;
    try {
      construct(newdata + size_);
      constructed = true;
      for (; i < size_; ++i) {
        new (newdata + i) T(std::move_if_noexcept(data()[i]));
      }
    } catch (...) {
      if (constructed) {
        newdata[size_].~T();
      }
      destroy_range(newdata, i);
      dealloc(newdata);
      throw;
    }
    destroy_range(data(), size());
    dealloc(data());
    data_ = newdata;
    capacity_ = newcap;
    ++size_;
  }

  // O(1)* strong
  void push_back(const T& value) {
    push_back_impl([&value](Pointer data) {
      new (data) T(value);
    });
  }

  // O(1)* strong if value is a vector element, otherwise basic
  void push_back(T&& value) {
    push_back_impl([&value](Pointer data) {
      new (data) T(std::move(value));
    });
  }

  // O(1) nothrow
  void pop_back() noexcept {
    --size_;
    data()[size_].~T();
  }

  // O(1) nothrow
  bool empty() const noexcept {
    return size_ == 0;
  }

  // O(1) nothrow
  size_t capacity() const noexcept {
    return capacity_;
  }

  // O(N) strong
  void reserve(size_t new_capacity) {
    if (new_capacity <= capacity_) {
      return;
    }
    Vector tmp(*this, new_capacity);
    swap(tmp);
  }

  // O(N) strong
  void shrink_to_fit() {
    if (size_ == capacity_) {
      return;
    }
    Vector tmp(*this, size_);
    swap(tmp);
  }

  // O(N) nothrow
  void clear() noexcept {
    for (size_t i = size_; i > 0; --i) {
      data()[i - 1].~T();
    }
    size_ = 0;
  }

  // O(1) nothrow
  void swap(Vector& other) noexcept {
    std::swap(data_, other.data_);
    std::swap(size_, other.size_);
    std::swap(capacity_, other.capacity_);
  }

  // O(1) nothrow
  Iterator begin() noexcept {
    return data();
  }

  // O(1) nothrow
  Iterator end() noexcept {
    return data() + size_;
  }

  // O(1) nothrow
  ConstIterator begin() const noexcept {
    return data();
  }

  // O(1) nothrow
  ConstIterator end() const noexcept {
    return data() + size_;
  }

  // Helper swap function
  Iterator swap_in(size_t idx) {
    for (size_t i = 1; i < size_ - idx; ++i) {
      std::swap(*(end() - i), *(end() - (i + 1)));
    }
    return begin() + idx;
  }

  // O(N) strong if swap is noexcept, otherwise basic
  Iterator insert(ConstIterator pos, const T& value) {
    size_t idx = pos - begin();
    push_back(value);
    return swap_in(idx);
  }

  // O(N) strong if swap is noexcept, otherwise basic
  Iterator insert(ConstIterator pos, T&& value) {
    size_t idx = pos - begin();
    push_back(std::move(value));
    return swap_in(idx);
  }

  // O(N) noexcept if (swap is noexcept), otherwise basic
  Iterator erase_n(size_t start, size_t count) noexcept(std::is_nothrow_swappable_v<T>) {
    for (size_t i = start; i < size_ - count; ++i) {
      std::swap(data()[i + count], data()[i]);
    }
    for (size_t i = 0; i < count; ++i) {
      pop_back();
    }
    return begin() + start;
  }

  // O(N) same as erase_n
  Iterator erase(ConstIterator pos) noexcept(std::is_nothrow_swappable_v<T>) {
    size_t start = pos - begin();
    return erase_n(start, 1);
  }

  // O(N) same as erase_n
  Iterator erase(ConstIterator first, ConstIterator last) noexcept(std::is_nothrow_swappable_v<T>) {
    size_t start = first - begin();
    size_t count = last - first;
    return erase_n(start, count);
  }
};

} // namespace ct
