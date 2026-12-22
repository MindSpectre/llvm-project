// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___STOP_TOKEN_INPLACE_STOP_TOKEN_H
#define _LIBCPP___STOP_TOKEN_INPLACE_STOP_TOKEN_H

#include <__concepts/constructible.h>
#include <__concepts/destructible.h>
#include <__concepts/invocable.h>
#include <__config>
#include <__stop_token/stop_state.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__utility/forward.h>
#include <__utility/private_constructor_tag.h>
#include <__utility/swap.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_THREADS && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

template <class _CallbackFn>
class inplace_stop_callback;

class inplace_stop_token {
public:
  template <class _CallbackFn>
  using callback_type = inplace_stop_callback<_CallbackFn>;

  _LIBCPP_HIDE_FROM_ABI inplace_stop_token()                                           = default;
  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI bool operator==(const inplace_stop_token&) const = default;

  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI bool stop_requested() const noexcept {
    return __state_ != nullptr && __state_->__stop_requested();
  }
  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI bool stop_possible() const noexcept { return __state_ != nullptr; }
  _LIBCPP_HIDE_FROM_ABI void swap(inplace_stop_token& __other) noexcept { std::swap(__state_, __other.__state_); }

private:
  __stop_state* __state_ = nullptr;

  friend class inplace_stop_source;
  template <class _CallbackFn>
  friend class inplace_stop_callback;

  _LIBCPP_HIDE_FROM_ABI constexpr explicit inplace_stop_token(__stop_state& __state) noexcept : __state_(&__state) {}
};

class inplace_stop_source {
public:
  _LIBCPP_HIDE_FROM_ABI constexpr inplace_stop_source() noexcept = default;
  inplace_stop_source(inplace_stop_source&&)                     = delete;
  inplace_stop_source(const inplace_stop_source&)                = delete;
  inplace_stop_source& operator=(inplace_stop_source&&)          = delete;
  inplace_stop_source& operator=(const inplace_stop_source&)     = delete;
  _LIBCPP_HIDE_FROM_ABI ~inplace_stop_source()                   = default;

  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI constexpr inplace_stop_token get_token() const noexcept {
    return inplace_stop_token(__state_);
  }
  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI static constexpr bool stop_possible() noexcept { return true; }
  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI bool stop_requested() const noexcept { return __state_.__stop_requested(); }
  _LIBCPP_HIDE_FROM_ABI bool request_stop() noexcept { return __state_.__request_stop(); }

private:
  // Tokens obtained from a const source can still register callbacks.
  mutable __stop_state __state_{__private_constructor_tag{}};
};

template <class _CallbackFn>
class inplace_stop_callback : private __stop_callback_base {
  static_assert(invocable<_CallbackFn>, "inplace_stop_callback requires an invocable callback");
  static_assert(destructible<_CallbackFn>, "inplace_stop_callback requires a destructible callback");

public:
  using callback_type = _CallbackFn;

  template <class _Initializer>
    requires constructible_from<_CallbackFn, _Initializer>
  _LIBCPP_HIDE_FROM_ABI explicit inplace_stop_callback(inplace_stop_token __st, _Initializer&& __init) noexcept(
      is_nothrow_constructible_v<_CallbackFn, _Initializer>)
      : __stop_callback_base([](__stop_callback_base* __cb) noexcept {
          std::forward<_CallbackFn>(static_cast<inplace_stop_callback*>(__cb)->__callback_)();
        }),
        __callback_(std::forward<_Initializer>(__init)),
        __state_(__st.__state_) {
    // If a stop was already requested, __add_callback invoked the callback synchronously.
    if (__state_ != nullptr && !__state_->__add_callback(this))
      __state_ = nullptr;
  }

  _LIBCPP_HIDE_FROM_ABI ~inplace_stop_callback() {
    if (__state_ != nullptr)
      __state_->__remove_callback(this);
  }

  inplace_stop_callback(inplace_stop_callback&&)                 = delete;
  inplace_stop_callback(const inplace_stop_callback&)            = delete;
  inplace_stop_callback& operator=(inplace_stop_callback&&)      = delete;
  inplace_stop_callback& operator=(const inplace_stop_callback&) = delete;

private:
  // A potentially-overlapping subobject would prevent guaranteed copy elision from an initializer.
  _CallbackFn __callback_;
  __stop_state* __state_;
};

template <class _CallbackFn>
inplace_stop_callback(inplace_stop_token, _CallbackFn) -> inplace_stop_callback<_CallbackFn>;

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_THREADS && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___STOP_TOKEN_INPLACE_STOP_TOKEN_H
