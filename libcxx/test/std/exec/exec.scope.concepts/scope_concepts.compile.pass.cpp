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

// [exec.scope.concepts]

#include <execution>

namespace ex = std::execution;

template <class Derived>
struct AssociationBase {
  explicit operator bool() const noexcept;
  Derived try_associate() const;
};

struct Association : AssociationBase<Association> {
  Association()                         = default;
  Association(Association&&)            = default;
  Association& operator=(Association&&) = default;
};

struct NoDefault : AssociationBase<NoDefault> {
  NoDefault() = delete;
};

struct ExplicitMove : AssociationBase<ExplicitMove> {
  ExplicitMove()                          = default;
  explicit ExplicitMove(ExplicitMove&&)   = default;
  ExplicitMove& operator=(ExplicitMove&&) = default;
};

struct ThrowingMove : AssociationBase<ThrowingMove> {
  ThrowingMove() = default;
  ThrowingMove(ThrowingMove&&) noexcept(false);
  ThrowingMove& operator=(ThrowingMove&&) = default;
};

struct ThrowingAssignment : AssociationBase<ThrowingAssignment> {
  ThrowingAssignment()                     = default;
  ThrowingAssignment(ThrowingAssignment&&) = default;
  ThrowingAssignment& operator=(ThrowingAssignment&&) noexcept(false);
};

struct ThrowingBool {
  explicit operator bool() const;
  ThrowingBool try_associate() const;
};

struct WrongResult : AssociationBase<WrongResult> {
  const WrongResult& try_associate() const;
};

struct NonConstAssociate : AssociationBase<NonConstAssociate> {
  NonConstAssociate try_associate();
};

static_assert(ex::scope_association<Association>);
static_assert(!ex::scope_association<Association&>);
static_assert(!ex::scope_association<NoDefault>);
static_assert(!ex::scope_association<ExplicitMove>);
static_assert(!ex::scope_association<ThrowingMove>);
static_assert(!ex::scope_association<ThrowingAssignment>);
static_assert(!ex::scope_association<ThrowingBool>);
static_assert(!ex::scope_association<WrongResult>);
static_assert(!ex::scope_association<NonConstAssociate>);

struct Token {
  Association try_associate() const;

  template <ex::sender Sndr>
  Sndr wrap(Sndr) const;
};

// The wrapped sender can require an environment to compute its signatures.
template <class Sndr>
struct Wrapped {
  using sender_concept = ex::sender_tag;

  template <class Self, class Env>
  static consteval ex::completion_signatures_of_t<Sndr, Env> get_completion_signatures() {
    return {};
  }
};

struct WrappingToken : Token {
  template <ex::sender Sndr>
  Wrapped<Sndr> wrap(Sndr) const;
};

struct NonCopyable : Token {
  NonCopyable(NonCopyable&&)            = default;
  NonCopyable& operator=(NonCopyable&&) = default;
};

struct BadAssociation : Token {
  Association& try_associate() const;
};

struct NonConstWrap : Token {
  template <ex::sender Sndr>
  Sndr wrap(Sndr);
};

struct NotSender : Token {
  template <ex::sender Sndr>
  int wrap(Sndr) const;
};

struct NoSignatures {
  using sender_concept = ex::sender_tag;
};

struct InvalidWrap : Token {
  template <ex::sender Sndr>
  NoSignatures wrap(Sndr) const;
};

static_assert(ex::scope_token<Token>);
static_assert(ex::scope_token<WrappingToken>);
static_assert(!ex::scope_token<Token&>);
static_assert(!ex::scope_token<NonCopyable>);
static_assert(!ex::scope_token<BadAssociation>);
static_assert(!ex::scope_token<NonConstWrap>);
static_assert(!ex::scope_token<NotSender>);
static_assert(ex::sender<NoSignatures>);
static_assert(!ex::scope_token<InvalidWrap>);
