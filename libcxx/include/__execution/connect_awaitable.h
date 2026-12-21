// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_CONNECT_AWAITABLE_H
#define _LIBCPP___EXECUTION_CONNECT_AWAITABLE_H

#include <__config>
#include <__coroutine/coroutine_handle.h>
#include <__coroutine/coroutine_traits.h>
#include <__coroutine/noop_coroutine_handle.h>
#include <__coroutine/trivial_awaitables.h>
#include <__exception/exception_ptr.h>
#include <__exception/operations.h>
#include <__exception/terminate.h>
#include <__execution/awaitable.h>
#include <__execution/completion_functions.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/receiver.h>
#include <__type_traits/is_void.h>
#include <__utility/forward.h>
#include <__utility/move.h>
#include <__utility/unreachable.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.connect]
// Aggregate initialization sequences transformation before the receiver is
// moved, even when it owns the environment used by transform_sender.
template <class _Sndr, class _Rcvr>
struct __connect_args {
  _Sndr __sndr_;
  _Rcvr __rcvr_;
};

template <class _Rcvr>
struct _LIBCPP_HIDE_STRUCT_FROM_ABI __operation_state_task {
  using operation_state_concept = operation_state_tag;

  struct promise_type : __with_await_transform<promise_type> {
    template <class _Sndr>
    _LIBCPP_HIDE_FROM_ABI promise_type(__connect_args<_Sndr, _Rcvr>& __args) noexcept : __rcvr_(__args.__rcvr_) {}

    _LIBCPP_HIDE_FROM_ABI suspend_always initial_suspend() noexcept { return {}; }
    [[__noreturn__]] _LIBCPP_HIDE_FROM_ABI suspend_always final_suspend() noexcept { std::terminate(); }
    [[__noreturn__]] _LIBCPP_HIDE_FROM_ABI void unhandled_exception() noexcept { std::terminate(); }
    [[__noreturn__]] _LIBCPP_HIDE_FROM_ABI void return_void() noexcept { std::terminate(); }

    _LIBCPP_HIDE_FROM_ABI coroutine_handle<> unhandled_stopped() noexcept {
      execution::set_stopped(std::move(__rcvr_));
      return std::noop_coroutine();
    }

    _LIBCPP_HIDE_FROM_ABI __operation_state_task get_return_object() noexcept {
      return __operation_state_task{coroutine_handle<promise_type>::from_promise(*this)};
    }

    _LIBCPP_HIDE_FROM_ABI env_of_t<_Rcvr> get_env() const noexcept { return execution::get_env(__rcvr_); }

  private:
    _Rcvr& __rcvr_;
  };

  _LIBCPP_HIDE_FROM_ABI explicit __operation_state_task(coroutine_handle<> __coro) noexcept : __coro_(__coro) {}
  __operation_state_task(__operation_state_task&&) = delete;
  _LIBCPP_HIDE_FROM_ABI ~__operation_state_task() { __coro_.destroy(); }

  _LIBCPP_HIDE_FROM_ABI void start() & noexcept { __coro_.resume(); }

private:
  coroutine_handle<> __coro_;
};

// The receiver may destroy the operation during completion. Suspend first,
// keeping the result alive in the co_await expression until the frame is destroyed.
template <class _Fn>
struct __completion_awaiter {
  _Fn __fn_;

  _LIBCPP_HIDE_FROM_ABI static constexpr bool await_ready() noexcept { return false; }
  _LIBCPP_HIDE_FROM_ABI void await_suspend(coroutine_handle<>) noexcept { __fn_(); }
  [[__noreturn__]] _LIBCPP_HIDE_FROM_ABI void await_resume() noexcept { std::unreachable(); }
};

template <class _Tag, class... _Args>
_LIBCPP_HIDE_FROM_ABI auto __suspend_complete(_Tag __tag, _Args&&... __args) noexcept {
  return __completion_awaiter{[&, __tag]() noexcept { __tag(std::forward<_Args>(__args)...); }};
}

// _LIBCPP_HIDE_FROM_ABI forces inlining on GCC, which cannot inline the coroutine.
// The operation state in its return type carries the ABI tag instead.
template <class _Sndr, class _Rcvr>
  requires __receiver_of<
      _Rcvr,
      decltype(execution::__await_completion_signatures<_Sndr, typename __operation_state_task<_Rcvr>::promise_type>())>
_LIBCPP_HIDDEN __operation_state_task<_Rcvr> __connect_awaitable(__connect_args<_Sndr, _Rcvr> __args) {
  auto& [__sndr, __rcvr] = __args;
  using _Result          = __await_result_t<_Sndr, typename __operation_state_task<_Rcvr>::promise_type>;
#  if _LIBCPP_HAS_EXCEPTIONS
  exception_ptr __ep;
  try {
#  endif
    if constexpr (is_void_v<_Result>) {
      co_await std::move(__sndr);
      co_await execution::__suspend_complete(execution::set_value, std::move(__rcvr));
    } else {
      co_await execution::__suspend_complete(execution::set_value, std::move(__rcvr), co_await std::move(__sndr));
    }
#  if _LIBCPP_HAS_EXCEPTIONS
  } catch (...) {
    __ep = std::current_exception();
  }
  co_await execution::__suspend_complete(execution::set_error, std::move(__rcvr), std::move(__ep));
#  endif
}

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_CONNECT_AWAITABLE_H
