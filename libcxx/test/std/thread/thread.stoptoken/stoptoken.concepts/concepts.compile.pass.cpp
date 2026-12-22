//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: no-threads, libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [stoptoken.concepts]

#include <concepts>
#include <stop_token>

static_assert(std::stoppable_token<std::stop_token>);
static_assert(!std::unstoppable_token<std::stop_token>);

using Callback = void (*)();
static_assert(std::same_as<std::stop_token::callback_type<Callback>, std::stop_callback<Callback>>);
static_assert(std::same_as<std::stop_callback_for_t<std::stop_token, Callback>, std::stop_callback<Callback>>);

struct NoCallback {
  static constexpr bool stop_possible() noexcept { return false; }
  static constexpr bool stop_requested() noexcept { return false; }
  bool operator==(const NoCallback&) const = default;
};
static_assert(!std::stoppable_token<NoCallback>);
static_assert(!std::unstoppable_token<NoCallback>);

struct NotATemplate : NoCallback {
  using callback_type = int;
};
static_assert(!std::stoppable_token<NotATemplate>);

struct Token : NoCallback {
  // The concept checks that the alias template exists without instantiating it.
  template <class T>
  using callback_type = typename T::Registration;
};
static_assert(std::stoppable_token<Token>);
static_assert(std::unstoppable_token<Token>);

struct AlwaysPossible : Token {
  static constexpr bool stop_possible() noexcept { return true; }
};
static_assert(std::stoppable_token<AlwaysPossible>);
static_assert(!std::unstoppable_token<AlwaysPossible>);

struct ThrowingCopy : Token {
  ThrowingCopy(const ThrowingCopy&) noexcept(false);
  ThrowingCopy& operator=(const ThrowingCopy&) = default;
};
static_assert(!std::stoppable_token<ThrowingCopy>);

struct NonAssignable : Token {
  int& ref;
};
static_assert(!std::stoppable_token<NonAssignable>);

struct NoEquality : Token {
  bool operator==(const NoEquality&) const = delete;
};
static_assert(!std::stoppable_token<NoEquality>);

struct ThrowingRequested : Token {
  bool stop_requested() const;
};
static_assert(!std::stoppable_token<ThrowingRequested>);

struct ThrowingPossible : Token {
  bool stop_possible() const;
};
static_assert(!std::stoppable_token<ThrowingPossible>);

struct WrongRequested : Token {
  int stop_requested() const noexcept;
};
static_assert(!std::stoppable_token<WrongRequested>);

struct WrongPossible : Token {
  int stop_possible() const noexcept;
};
static_assert(!std::stoppable_token<WrongPossible>);
