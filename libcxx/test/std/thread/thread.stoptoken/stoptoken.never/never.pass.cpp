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

// [stoptoken.never]

#include <cassert>
#include <concepts>
#include <stop_token>
#include <type_traits>

static_assert(std::unstoppable_token<std::never_stop_token>);
static_assert(!std::never_stop_token::stop_requested());
static_assert(!std::never_stop_token::stop_possible());
static_assert(std::never_stop_token{} == std::never_stop_token{});

struct Callback {
  bool& called;
  explicit Callback(bool& b) : called(b) {}
  Callback(const Callback&) = delete;

  void operator()() const { called = true; }
};

int main(int, char**) {
  using Token        = std::never_stop_token;
  using Registration = std::stop_callback_for_t<Token, Callback>;
  static_assert(std::same_as<Registration, Token::callback_type<Callback>>);
  static_assert(std::same_as<Registration, Token::callback_type<void (*)()>>);
  static_assert(std::is_nothrow_constructible_v<Registration, Token, Callback&>);

  bool called = false;
  {
    Callback cb(called);
    Registration registration(Token{}, cb);
  }
  assert(!called);
  return 0;
}
