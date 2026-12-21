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

// [stoptoken.inplace], [stopsource.inplace]

#include <cassert>
#include <concepts>
#include <stop_token>
#include <type_traits>

using Token  = std::inplace_stop_token;
using Source = std::inplace_stop_source;

static_assert(std::stoppable_token<Token>);
static_assert(!std::unstoppable_token<Token>);
static_assert(Token{} == Token{});
static_assert(std::is_nothrow_default_constructible_v<Source>);
static_assert(!std::is_copy_constructible_v<Source>);
static_assert(!std::is_move_constructible_v<Source>);
static_assert(!std::is_copy_assignable_v<Source>);
static_assert(!std::is_move_assignable_v<Source>);
static_assert(Source::stop_possible());
static_assert(noexcept(Source::stop_possible()));

int main(int, char**) {
  static constinit Source source;
  constexpr auto token = source.get_token();
  static_assert(std::same_as<decltype(token), const Token>);
  static_assert(token == source.get_token());
  static_assert(token != Token{});
  static_assert(noexcept(source.get_token()));
  static_assert(noexcept(source.stop_requested()));
  static_assert(noexcept(source.request_stop()));

  assert(!source.stop_requested());
  assert(token.stop_possible());
  assert(!token.stop_requested());

  Token empty;
  assert(empty == Token{});
  assert(!empty.stop_possible());
  assert(!empty.stop_requested());

  Source other;
  Token copy = token;
  assert(copy != other.get_token());
  static_assert(noexcept(copy.swap(empty)));
  copy.swap(empty);
  assert(copy == Token{});
  assert(empty == token);

  assert(source.request_stop() && !source.request_stop());
  assert(source.stop_requested());
  assert(token.stop_possible());
  assert(token.stop_requested());
  assert(empty.stop_requested());
  assert(!copy.stop_requested());
  assert(!other.get_token().stop_requested());

  return 0;
}
