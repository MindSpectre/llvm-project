// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SYNC_WAIT_H
#define _LIBCPP___EXECUTION_SYNC_WAIT_H

#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception_ptr.h>
#include <__exception/operations.h>
#include <__execution/as_except_ptr.h>
#include <__execution/completion_functions.h>
#include <__execution/connect.h>
#include <__execution/default_domain.h>
#include <__execution/domain.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/receiver.h>
#include <__execution/run_loop.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__memory/addressof.h>
#include <__type_traits/type_identity.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/move.h>
#include <optional>
#include <tuple>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_BEGIN_NAMESPACE_STD

namespace this_thread {

// [exec.sync.wait]
struct __sync_wait_env {
  execution::run_loop* __loop_;

  _LIBCPP_HIDE_FROM_ABI auto query(execution::get_scheduler_t) const noexcept { return __loop_->get_scheduler(); }
  _LIBCPP_HIDE_FROM_ABI auto query(execution::get_start_scheduler_t) const noexcept { return __loop_->get_scheduler(); }
  _LIBCPP_HIDE_FROM_ABI auto query(execution::get_delegation_scheduler_t) const noexcept {
    return __loop_->get_scheduler();
  }
};

template <class _Sndr>
using __sync_wait_result_t =
    optional<execution::value_types_of_t<_Sndr, __sync_wait_env, execution::__decayed_tuple, type_identity_t>>;

// Use the value completion domain without evaluating the sender's attributes.
// A sender with no domain query uses the default implementation.
template <class _Sndr>
auto __sync_wait_domain(int) -> decltype(execution::get_completion_domain<execution::set_value_t>(
    execution::get_env(std::declval<_Sndr>()), __sync_wait_env{}));

template <class>
execution::default_domain __sync_wait_domain(...);

template <class _Tag, class _Result, class _Sndr>
_LIBCPP_HIDE_FROM_ABI constexpr auto __apply_sync_wait(_Sndr&& __sndr) {
  using _Domain = decltype(this_thread::__sync_wait_domain<_Sndr>(0));
  using _Actual = decltype(execution::apply_sender(_Domain(), _Tag(), std::forward<_Sndr>(__sndr)));
  static_assert(same_as<_Actual, _Result>, "apply_sender must return the specified wait result type");
  return execution::apply_sender(_Domain(), _Tag(), std::forward<_Sndr>(__sndr));
}

template <class _Sndr>
struct __sync_wait_state {
  execution::run_loop __loop_;
  exception_ptr __error_;
  __sync_wait_result_t<_Sndr> __result_;
};

template <class _Sndr>
struct __sync_wait_receiver {
  using receiver_concept = execution::receiver_tag;
  __sync_wait_state<_Sndr>* __state_;

  _LIBCPP_HIDE_FROM_ABI __sync_wait_env get_env() const noexcept { return {std::addressof(__state_->__loop_)}; }

  template <class _Fn>
  _LIBCPP_HIDE_FROM_ABI void __complete(_Fn __store) noexcept {
#  if _LIBCPP_HAS_EXCEPTIONS
    try {
#  endif
      __store();
#  if _LIBCPP_HAS_EXCEPTIONS
    } catch (...) {
      __state_->__error_ = std::current_exception();
    }
#  endif
    // The waiting thread can destroy the operation and receiver as soon as finish wakes it.
    __state_->__loop_.finish();
  }

  template <class... _Args>
  _LIBCPP_HIDE_FROM_ABI void set_value(_Args&&... __args) && noexcept {
    __complete([&] { __state_->__result_.emplace(std::forward<_Args>(__args)...); });
  }

  template <class _Error>
  _LIBCPP_HIDE_FROM_ABI void set_error(_Error&& __err) && noexcept {
    __complete([&] { __state_->__error_ = execution::__as_except_ptr(std::forward<_Error>(__err)); });
  }

  _LIBCPP_HIDE_FROM_ABI void set_stopped() && noexcept { __state_->__loop_.finish(); }
};

struct sync_wait_t {
  template <execution::sender _Sndr>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr) {
    if constexpr (!execution::sender_in<_Sndr, __sync_wait_env>)
      static_assert(false, "sync_wait requires sender_in with the sync_wait environment");
    else if constexpr (!requires { typename __sync_wait_result_t<_Sndr>; })
      static_assert(false, "sync_wait requires exactly one value completion signature");
    else
      return this_thread::__apply_sync_wait<sync_wait_t, __sync_wait_result_t<_Sndr>>(std::forward<_Sndr>(__sndr));
  }

  template <class _Sndr>
    requires execution::__sender_to<_Sndr, __sync_wait_receiver<_Sndr>>
  _LIBCPP_HIDE_FROM_ABI static __sync_wait_result_t<_Sndr> apply_sender(_Sndr&& __sndr) {
    __sync_wait_state<_Sndr> __state;
    auto __op = execution::connect(std::forward<_Sndr>(__sndr), __sync_wait_receiver<_Sndr>{std::addressof(__state)});
    execution::start(__op);
    __state.__loop_.run();
    if (__state.__error_)
      std::rethrow_exception(std::move(__state.__error_));
    return std::move(__state.__result_);
  }
};

inline constexpr sync_wait_t sync_wait{};

} // namespace this_thread

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_SYNC_WAIT_H
