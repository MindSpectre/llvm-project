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

// [exec.connect]

#include <cassert>
#include <concepts>
#include <execution>
#include <utility>

namespace ex = std::execution;

struct Domain;

struct Env {
  Domain query(ex::get_domain_t) const noexcept;
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int* result;
  int* queries;

  constexpr Env get_env() const noexcept {
    ++*queries;
    return {};
  }
  constexpr void set_value(int value) && noexcept { *result = value; }
};

struct Operation {
  using operation_state_concept = ex::operation_state_tag;
  Receiver receiver;
  int value;

  constexpr Operation(Receiver r, int n) : receiver(r), value(n) {}
  Operation(Operation&&) = delete;

  constexpr void start() & noexcept { ex::set_value(std::move(receiver), int(value)); }
};

struct Sender {
  using sender_concept = ex::sender_tag;
  int value;

  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }

  constexpr Operation connect(Receiver& r) & { return {r, value++}; }
  constexpr Operation connect(Receiver&& r) && noexcept { return {r, value + 1}; }
};

struct MemberOnly : Sender {
  // Member dispatch must not instantiate the coroutine fallback.
  template <class Promise>
  auto as_awaitable(Promise&) {
    static_assert(false, "unused awaitable");
  }
};

struct Input {
  using sender_concept = ex::sender_tag;
  int value;

  Operation connect(Receiver&&) && = delete;
};

struct Domain {
  static constexpr Sender transform_sender(ex::start_t, Input&& s, const Env&) { return {s.value * 2}; }
};

static_assert(std::same_as<decltype(ex::connect), const ex::connect_t>);
static_assert(std::same_as<ex::connect_result_t<Sender&, Receiver&>, Operation>);
static_assert(std::same_as<ex::connect_result_t<Input, Receiver>, Operation>);
static_assert(ex::operation_state<ex::connect_result_t<Sender, Receiver>>);
static_assert(std::same_as<ex::connect_result_t<MemberOnly, Receiver>, Operation>);
static_assert(!std::invocable<ex::connect_t, int, Receiver>);
static_assert(!std::invocable<ex::connect_t, Sender, Receiver&>);
static_assert(!std::invocable<ex::connect_t, Sender&, Receiver>);

constexpr bool test() {
  int result  = 0;
  int queries = 0;
  Receiver r{&result, &queries};
  Sender s{7};
  static_assert(!noexcept(ex::connect(s, r)));
  auto a = ex::connect(s, r);
  assert(queries == 1 && result == 0 && s.value == 8);
  ex::start(a);
  assert(result == 7);

  static_assert(noexcept(ex::connect(Sender{8}, Receiver{})));
  auto b = ex::connect(Sender{8}, std::move(r));
  assert(queries == 2 && result == 7);
  ex::start(b);
  assert(result == 9);

  int calls     = 0;
  auto receiver = [&] {
    ++calls;
    return Receiver{&result, &queries};
  };
  static_assert(!noexcept(ex::connect(Input{21}, Receiver{})));
  auto c = ex::connect(Input{21}, receiver());
  assert(calls == 1 && queries == 3 && result == 9);
  ex::start(c);
  assert(result == 43);
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
