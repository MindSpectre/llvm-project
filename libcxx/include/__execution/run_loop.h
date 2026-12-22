// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_RUN_LOOP_H
#define _LIBCPP___EXECUTION_RUN_LOOP_H

#include <__condition_variable/condition_variable.h>
#include <__config>
#include <__exception/terminate.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/env.h>
#include <__execution/operation_state.h>
#include <__execution/queries.h>
#include <__execution/scheduler.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__mutex/lock_guard.h>
#include <__mutex/mutex.h>
#include <__mutex/unique_lock.h>
#include <__stop_token/concepts.h>
#include <__stop_token/inplace_stop_token.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__utility/forward.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.run.loop]
class run_loop {
  struct __operation_base {
    run_loop* __loop_;
    void (*__execute_)(__operation_base*) noexcept;
    __operation_base* __next_ = nullptr;
  };

  template <class _Rcvr>
  class __operation : private __operation_base {
    _LIBCPP_NO_UNIQUE_ADDRESS _Rcvr __rcvr_;

    _LIBCPP_HIDE_FROM_ABI static void __execute(__operation_base* __op) noexcept {
      auto& __rcvr = static_cast<__operation*>(__op)->__rcvr_;
      if constexpr (!unstoppable_token<stop_token_of_t<env_of_t<_Rcvr>>>) {
        if (std::get_stop_token(execution::get_env(__rcvr)).stop_requested())
          return execution::set_stopped(std::move(__rcvr));
      }
      execution::set_value(std::move(__rcvr));
    }

  public:
    using operation_state_concept = operation_state_tag;

    template <class _Other>
    _LIBCPP_HIDE_FROM_ABI
    __operation(run_loop* __loop, _Other&& __rcvr) noexcept(is_nothrow_constructible_v<_Rcvr, _Other>)
        : __operation_base{__loop, &__execute}, __rcvr_(std::forward<_Other>(__rcvr)) {}
    __operation(__operation&&) = delete;

    _LIBCPP_HIDE_FROM_ABI void start() & noexcept { __loop_->__push_back(this); }
  };

  struct __sender;

  struct __scheduler {
    using scheduler_concept = scheduler_tag;
    // Both value and stopped completions run on this loop.
    using __all_completions_on_self = __scheduler;
    run_loop* __loop_;

    _LIBCPP_HIDE_FROM_ABI bool operator==(const __scheduler&) const = default;

    _LIBCPP_HIDE_FROM_ABI static constexpr forward_progress_guarantee query(get_forward_progress_guarantee_t) noexcept {
      // Progress depends on the thread that calls run().
      return forward_progress_guarantee::weakly_parallel;
    }

    _LIBCPP_HIDE_FROM_ABI __scheduler query(get_completion_scheduler_t<set_value_t>) const noexcept { return *this; }

    _LIBCPP_HIDE_FROM_ABI __scheduler query(get_completion_scheduler_t<set_stopped_t>) const noexcept { return *this; }

    _LIBCPP_HIDE_FROM_ABI __sender schedule() const noexcept { return {__loop_}; }
  };

  struct __sender {
    using sender_concept = sender_tag;
    run_loop* __loop_;

    _LIBCPP_HIDE_FROM_ABI __scheduler get_env() const noexcept { return {__loop_}; }

    template <class, class _Env>
    _LIBCPP_HIDE_FROM_ABI static consteval auto get_completion_signatures() {
      if constexpr (unstoppable_token<stop_token_of_t<_Env>>)
        return completion_signatures<set_value_t()>{};
      else
        return completion_signatures<set_value_t(), set_stopped_t()>{};
    }

    template <class _Rcvr>
    _LIBCPP_HIDE_FROM_ABI auto connect(_Rcvr&& __rcvr) const
        noexcept(is_nothrow_constructible_v<decay_t<_Rcvr>, _Rcvr>) {
      return __operation<decay_t<_Rcvr>>(__loop_, std::forward<_Rcvr>(__rcvr));
    }
  };

  enum class __state { __starting, __running, __finishing, __finished };

  mutex __mutex_;
  condition_variable __ready_;
  __state __state_          = __state::__starting;
  __operation_base* __head_ = nullptr;
  // Points to the link where the next operation will be appended.
  __operation_base** __tail_ = &__head_;

  _LIBCPP_HIDE_FROM_ABI void __push_back(__operation_base* __op) noexcept {
    lock_guard __lock(__mutex_);
    *__tail_ = __op;
    __tail_  = &__op->__next_;
    __ready_.notify_one();
  }

public:
  _LIBCPP_HIDE_FROM_ABI run_loop() noexcept = default;
  run_loop(run_loop&&)                      = delete;

  _LIBCPP_HIDE_FROM_ABI ~run_loop() {
    if (__head_ != nullptr || __state_ == __state::__running)
      std::terminate();
  }

  _LIBCPP_HIDE_FROM_ABI __scheduler get_scheduler() noexcept { return {this}; }

  _LIBCPP_HIDE_FROM_ABI void run() noexcept {
    unique_lock __lock(__mutex_);
    if (__state_ == __state::__starting)
      __state_ = __state::__running;
    while (true) {
      __ready_.wait(__lock, [this] { return __head_ != nullptr || __state_ == __state::__finishing; });
      if (__head_ == nullptr) {
        __state_ = __state::__finished;
        return;
      }

      // Unlink before completion. The receiver can destroy the operation or enqueue more work.
      auto* __op = __head_;
      __head_    = __op->__next_;
      if (__head_ == nullptr)
        __tail_ = &__head_;
      __lock.unlock();
      __op->__execute_(__op);
      __lock.lock();
    }
  }

  _LIBCPP_HIDE_FROM_ABI void finish() noexcept {
    lock_guard __lock(__mutex_);
    __state_ = __state::__finishing;
    __ready_.notify_one();
  }
};

template <>
struct __signature_query<decltype(run_loop().get_scheduler().schedule())> {
  // Only stop capability affects the signatures. This environment and
  // env<> cover both cases, regardless of the receiver's token type.
  using __stoppable_env               = prop<get_stop_token_t, inplace_stop_token>;
  using type                          = get_stop_token_t;
  static constexpr bool __fixed_agent = true;
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_RUN_LOOP_H
