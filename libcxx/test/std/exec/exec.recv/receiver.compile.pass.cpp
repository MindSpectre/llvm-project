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

// [exec.recv.concepts]

#include <execution>

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
};

struct DerivedTag {
  struct receiver_concept : ex::receiver_tag {};
  ex::env<> get_env() const noexcept;
};

struct PrivateTag {
  struct receiver_concept : private ex::receiver_tag {};
};

struct WrongTag {
  using receiver_concept = ex::operation_state_tag;
};

struct NoTag {
  void set_value() && noexcept;
};

static_assert(ex::receiver<Receiver>);
static_assert(ex::receiver<Receiver&>);
static_assert(ex::receiver<const Receiver&>);
static_assert(ex::receiver<DerivedTag>);
static_assert(!ex::receiver<PrivateTag>);
static_assert(!ex::receiver<WrongTag>);
static_assert(!ex::receiver<NoTag>);
static_assert(!ex::receiver<void>);

struct MoveOnly : Receiver {
  MoveOnly(MoveOnly&&) noexcept;
};

struct Immovable : Receiver {
  Immovable(Immovable&&) = delete;
};

struct ThrowingMove : Receiver {
  ThrowingMove(ThrowingMove&&) noexcept(false);
};

struct ExplicitMove : Receiver {
  explicit ExplicitMove(ExplicitMove&&) noexcept;
};

struct ThrowingCopy : Receiver {
  ThrowingCopy(ThrowingCopy&&) noexcept;
  ThrowingCopy(const ThrowingCopy&) noexcept(false);
};

static_assert(ex::receiver<MoveOnly>);
static_assert(ex::receiver<MoveOnly&&>);
static_assert(!ex::receiver<MoveOnly&>);
static_assert(!ex::receiver<const MoveOnly&>);
static_assert(!ex::receiver<Immovable>);
static_assert(!ex::receiver<ThrowingMove>);
static_assert(!ex::receiver<ExplicitMove>);
static_assert(ex::receiver<const ThrowingCopy&>);

// An operation state can still be incomplete when checking its receiver.
struct Child;

struct Inlinable : Receiver {
  static Inlinable make_receiver_for(Child*) noexcept;
};

struct ThrowingFactory : Receiver {
  static ThrowingFactory make_receiver_for(Child*);
};

struct WrongResult : Receiver {
  static WrongResult& make_receiver_for(Child*) noexcept;
};

struct NotReceiver {
  static NotReceiver make_receiver_for(Child*) noexcept;
};

static_assert(ex::inlinable_receiver<Inlinable, Child>);
static_assert(ex::inlinable_receiver<const Inlinable&, Child>);
static_assert(!ex::inlinable_receiver<Inlinable, const Child>);
static_assert(!ex::inlinable_receiver<Receiver, Child>);
static_assert(!ex::inlinable_receiver<ThrowingFactory, Child>);
static_assert(!ex::inlinable_receiver<WrongResult, Child>);
static_assert(!ex::inlinable_receiver<NotReceiver, Child>);
