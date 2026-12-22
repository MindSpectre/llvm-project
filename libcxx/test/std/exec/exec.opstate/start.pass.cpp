//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.opstate]

#include <cassert>
#include <concepts>
#include <execution>
#include <type_traits>

namespace ex = std::execution;

struct Op {
  using operation_state_concept = ex::operation_state_tag;
  bool started                  = false;

  Op()          = default;
  Op(const Op&) = delete;
  constexpr void start() & noexcept { started = true; }
};

struct ConstOp {
  struct operation_state_concept : ex::operation_state_tag {};
  void start() const noexcept;
};

struct NoTag {
  void start() noexcept;
};

struct PrivateTag {
  struct operation_state_concept : private ex::operation_state_tag {};
  void start() noexcept;
};

struct NoMember {
  using operation_state_concept = ex::operation_state_tag;
  friend void start(NoMember&) noexcept;
};

static_assert(std::semiregular<ex::start_t>);
static_assert(std::is_nothrow_invocable_v<ex::start_t, Op&>);
static_assert(std::same_as<std::invoke_result_t<ex::start_t, Op&>, void>);
static_assert(!std::invocable<ex::start_t, const Op&>);
static_assert(!std::invocable<ex::start_t, ConstOp>);
static_assert(!std::invocable<ex::start_t, const ConstOp>);
static_assert(!std::invocable<ex::start_t, NoMember&>);
static_assert(std::invocable<ex::start_t, NoTag&>);

static_assert(ex::operation_state<Op>);
static_assert(ex::operation_state<const ConstOp>);
static_assert(!ex::operation_state<Op&>);
static_assert(!ex::operation_state<const Op>);
static_assert(!ex::operation_state<NoTag>);
static_assert(!ex::operation_state<PrivateTag>);
static_assert(!ex::operation_state<NoMember>);

constexpr bool test() {
  Op op;
  ex::start(op);
  return op.started;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
