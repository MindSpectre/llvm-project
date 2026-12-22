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

// [exec.as.awaitable]

#include <cassert>
#include <concepts>
#include <coroutine>
#include <execution>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

struct Promise : ex::with_awaitable_senders<Promise> {};

struct Ready {
  int value;

  bool await_ready() noexcept { return true; }
  void await_suspend(std::coroutine_handle<Promise>) noexcept { assert(false); }
  int await_resume() noexcept { return value; }
};

struct Direct {
  using sender_concept = ex::sender_tag;
  Ready ready;

  // Direct customization must not inspect the sender's signatures.
  template <class, class...>
  static consteval auto get_completion_signatures() {
    static_assert(false);
  }

  Ready& as_awaitable(Promise&) & noexcept { return ready; }
  Ready as_awaitable(Promise&) && { return ready; }
};

struct ConstPromise {
  Ready as_awaitable(const Promise&) const noexcept { return {3}; }
};

struct Token {
  int value;
};

struct Transform {
  std::suspend_never await_transform(Token) { return {}; }
};

struct Custom {
  Token as_awaitable(Transform&) const noexcept { return {24}; }
};

// Checking the mandate on this result involves the same as_awaitable call.
struct Self : Ready {
  Self as_awaitable(Promise&) const noexcept { return *this; }
};

struct Sender {
  using sender_concept = ex::sender_tag;

  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }
};

struct VoidAdaptor : Sender {
  struct Attrs {
    auto query(ex::get_await_completion_adaptor_t) const noexcept {
      return [](VoidAdaptor&&) {};
    }
  };
  Attrs get_env() const noexcept { return {}; }
};

struct Multi : Sender {
  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int), ex::set_value_t(const int&)>{};
  }
};

struct Awaitable : Sender {
  friend Ready operator co_await(Awaitable&&) { return {1}; }
};

struct Adapted : Sender {
  int* calls;

  struct Attrs {
    int* calls;
    auto query(ex::get_await_completion_adaptor_t) const noexcept {
      return [count = calls](Adapted&& sender) noexcept {
        assert(sender.calls == count);
        ++*count;
        return Direct{{42}};
      };
    }
  };
  Attrs get_env() const noexcept { return {calls}; }
};

struct Input {
  using sender_concept = ex::sender_tag;
  struct Tag {
    static Adapted transform_sender(ex::set_value_t, Input&& s, const auto&) noexcept {
      ++*s.calls;
      return {{}, s.calls};
    }
  };
  Tag tag;
  int* calls;
  Ready operator co_await() && { return {0}; }
};

// The adapted sender borrows from the temporary returned by get_env.
struct Borrowing : Sender {
  bool* alive;
  struct Member {
    bool* alive;
    Ready as_awaitable(Promise&) const noexcept {
      assert(*alive);
      return {23};
    }
  };
  struct Attrs {
    bool* alive;
    ~Attrs() { *alive = false; }
    auto query(ex::get_await_completion_adaptor_t) const noexcept {
      return [this](Borrowing&&) noexcept { return Member{alive}; };
    }
  };
  Attrs get_env() const noexcept {
    *alive = true;
    return {alive};
  }
};

struct Immovable : Sender {
  struct Member {
    Member()         = default;
    Member(Member&&) = delete;
    Ready as_awaitable(this Member, Promise&) noexcept { return {29}; }
  };
  struct Attrs {
    auto query(ex::get_await_completion_adaptor_t) const noexcept {
      return [](Immovable&&) noexcept { return Member{}; };
    }
  };
  Attrs get_env() const noexcept { return {}; }
};

struct Inapplicable : Awaitable {
  struct Attrs {
    int query(ex::get_await_completion_adaptor_t) const noexcept {
      assert(false);
      return 0;
    }
  };
  Attrs get_env() const noexcept { return {}; }
};

static_assert(std::same_as<decltype(ex::as_awaitable), const ex::as_awaitable_t>);
static_assert(!std::invocable<ex::as_awaitable_t, int, Promise>);
static_assert(!std::invocable<ex::as_awaitable_t, Direct, Promise&&>);
static_assert(!std::invocable<ex::as_awaitable_t, VoidAdaptor, Promise&>);
static_assert(std::invocable<ex::as_awaitable_t, ConstPromise, const Promise&>);
static_assert(!std::invocable<ex::as_awaitable_t, Sender, Promise&>); // No connect.
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, Direct&, Promise&>, Ready&>);
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, Direct, Promise&>, Ready>);
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, Input, Promise&>, Ready>);
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, const int&, Promise&>, const int&>);
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, int, Promise&>, int&&>);
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, Multi, Promise&>, Multi&&>);
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, Awaitable, Promise&>, Awaitable&&>);
static_assert(std::same_as<std::invoke_result_t<ex::as_awaitable_t, Inapplicable, Promise&>, Inapplicable&&>);

int main(int, char**) {
  Promise p;
  Transform transform;
  static_assert(std::same_as<decltype(ex::as_awaitable(Custom{}, transform)), Token>);
  assert(ex::as_awaitable(Custom{}, transform).value == 24);
  assert(p.await_transform(Self{{25}}).value == 25);

  Direct d{{2}};
  static_assert(noexcept(ex::as_awaitable(d, p)));
  static_assert(!noexcept(ex::as_awaitable(std::move(d), p)));
  static_assert(noexcept(ex::as_awaitable(d.ready, p)));
  assert(&ex::as_awaitable(d, p) == &d.ready);
  assert(&ex::as_awaitable(d.ready, p) == &d.ready);
  assert(&p.await_transform(d) == &d.ready);

  int calls = 0;
  // Adapt only after transforming the sender, before checking operator co_await.
  assert(ex::as_awaitable(Input{{}, &calls}, p).value == 42);
  assert(calls == 2);
  bool alive = false;
  static_assert(noexcept(ex::as_awaitable(Borrowing{{}, &alive}, p)));
  assert(ex::as_awaitable(Borrowing{{}, &alive}, p).value == 23);
  assert(!alive);
  static_assert(noexcept(ex::as_awaitable(Immovable{}, p)));
  assert(ex::as_awaitable(Immovable{}, p).value == 29);
  Inapplicable a;
  auto&& identity = ex::as_awaitable(std::move(a), p);
  assert(&identity == &a);
  return 0;
}
