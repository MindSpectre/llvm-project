// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_WITH_AWAITABLE_SENDERS_H
#define _LIBCPP___EXECUTION_WITH_AWAITABLE_SENDERS_H

#include <__concepts/same_as.h>
#include <__config>
#include <__coroutine/coroutine_handle.h>
#include <__exception/terminate.h>
#include <__execution/as_awaitable.h>
#include <__execution/class_type.h>
#include <__type_traits/invoke.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.with.awaitable.senders]
template <class _Value, class _Promise>
struct __await_transform_result : invoke_result<as_awaitable_t, _Value&&, _Promise&> {};

// A member customization determines the return type directly. Instantiating
// the CPO here would recheck its is-awaitable mandate while computing that
// very concept for a customization returning its own type.
template <class _Value, class _Promise>
  requires requires { std::declval<_Value>().as_awaitable(std::declval<_Promise&>()); }
struct __await_transform_result<_Value, _Promise> {
  using type = decltype(std::declval<_Value>().as_awaitable(std::declval<_Promise&>()));
};

template <__class_type _Promise>
struct with_awaitable_senders {
  template <class _OtherPromise>
    requires(!same_as<_OtherPromise, void>)
  _LIBCPP_HIDE_FROM_ABI void set_continuation(coroutine_handle<_OtherPromise> __h) noexcept {
    __continuation_ = __h;
    if constexpr (requires(_OtherPromise& __other) { __other.unhandled_stopped(); }) {
      __stopped_handler_ = [](void* __p) noexcept -> coroutine_handle<> {
        return coroutine_handle<_OtherPromise>::from_address(__p).promise().unhandled_stopped();
      };
    } else {
      __stopped_handler_ = &__default_unhandled_stopped;
    }
  }

  _LIBCPP_HIDE_FROM_ABI coroutine_handle<> continuation() const noexcept { return __continuation_; }

  _LIBCPP_HIDE_FROM_ABI coroutine_handle<> unhandled_stopped() noexcept {
    return __stopped_handler_(__continuation_.address());
  }

  template <class _Value>
  _LIBCPP_HIDE_FROM_ABI auto await_transform(_Value&& __value) ->
      typename __await_transform_result<_Value, _Promise>::type {
    return execution::as_awaitable(std::forward<_Value>(__value), static_cast<_Promise&>(*this));
  }

private:
  [[__noreturn__]] _LIBCPP_HIDE_FROM_ABI static coroutine_handle<> __default_unhandled_stopped(void*) noexcept {
    std::terminate();
  }

  coroutine_handle<> __continuation_{};
  coroutine_handle<> (*__stopped_handler_)(void*) noexcept = &__default_unhandled_stopped;
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_WITH_AWAITABLE_SENDERS_H
