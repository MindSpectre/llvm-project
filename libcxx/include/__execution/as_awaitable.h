// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_AS_AWAITABLE_H
#define _LIBCPP___EXECUTION_AS_AWAITABLE_H

#include <__concepts/constructible.h>
#include <__concepts/convertible_to.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__coroutine/coroutine_handle.h>
#include <__exception/exception_ptr.h>
#include <__exception/operations.h>
#include <__execution/awaitable.h>
#include <__execution/connect.h>
#include <__execution/domain.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/queries.h>
#include <__execution/receiver.h>
#include <__execution/scheduler_queries.h>
#include <__memory/addressof.h>
#include <__system_error/error_code.h>
#include <__system_error/system_error.h>
#include <__type_traits/add_reference.h>
#include <__type_traits/conditional.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_void.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/move.h>
#include <tuple>
#include <variant>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.general], AS-EXCEPT-PTR
template <class _Error>
_LIBCPP_HIDE_FROM_ABI exception_ptr __as_except_ptr(_Error&& __err) {
  if constexpr (same_as<decay_t<_Error>, exception_ptr>)
    return std::forward<_Error>(__err);
  else if constexpr (same_as<decay_t<_Error>, error_code>)
    return std::make_exception_ptr(system_error(std::forward<_Error>(__err)));
  else
    return std::make_exception_ptr(std::forward<_Error>(__err));
}

// [exec.as.awaitable]
template <class _Promise>
struct __awaitable_env {
  coroutine_handle<_Promise> __continuation_;

  _LIBCPP_HIDE_FROM_ABI const _Promise& __promise() const noexcept { return __continuation_.promise(); }

  // Invoke the query object on the promise's environment. A forwarding query
  // need not be implemented by a member of that environment.
  template <class _Tag, class... _Args>
    requires(std::forwarding_query(remove_cvref_t<_Tag>()))
  _LIBCPP_HIDE_FROM_ABI auto query(_Tag&& __tag, _Args&&... __args) const
      noexcept(noexcept(std::forward<_Tag>(__tag)(execution::get_env(__promise()), std::forward<_Args>(__args)...)))
          -> decltype(std::forward<_Tag>(__tag)(execution::get_env(__promise()), std::forward<_Args>(__args)...)) {
    return std::forward<_Tag>(__tag)(execution::get_env(__promise()), std::forward<_Args>(__args)...);
  }
};

template <class _Sndr, class _Promise>
struct __awaitable_receiver {
  using receiver_concept = receiver_tag;
  struct __unit {};
  using _Value   = __single_sender_value_type<_Sndr, env_of_t<_Promise>>;
  using _Result  = _If<is_void_v<_Value>, __unit, _Value>;
  using _Storage = variant<monostate, _Result, exception_ptr>;

  _Storage* __result_;
  coroutine_handle<_Promise> __continuation_;

  _LIBCPP_HIDE_FROM_ABI __awaitable_env<_Promise> get_env() const noexcept { return {__continuation_}; }

  template <class _Fn>
  _LIBCPP_HIDE_FROM_ABI void __complete(_Fn __store) noexcept {
#  if _LIBCPP_HAS_EXCEPTIONS
    try {
#  endif
      __store();
#  if _LIBCPP_HAS_EXCEPTIONS
    } catch (...) {
      __result_->template emplace<2>(std::current_exception());
    }
#  endif
    // Resuming the coroutine may immediately destroy the operation and this receiver.
    __continuation_.resume();
  }

  template <class... _Values>
  _LIBCPP_HIDE_FROM_ABI void set_value(_Values&&... __vs) && noexcept {
    static_assert(constructible_from<_Result, _Values...>, "set_value must be able to construct the await result");
    __complete([&] { __result_->template emplace<1>(std::forward<_Values>(__vs)...); });
  }

  template <class _Error>
  _LIBCPP_HIDE_FROM_ABI void set_error(_Error&& __err) && noexcept {
    __complete([&] { __result_->template emplace<2>(execution::__as_except_ptr(std::forward<_Error>(__err))); });
  }

  _LIBCPP_HIDE_FROM_ABI void set_stopped() && noexcept {
    static_cast<coroutine_handle<>>(__continuation_.promise().unhandled_stopped()).resume();
  }
};

template <class _Sndr, class _Promise>
concept __awaitable_sender = __single_sender<_Sndr, env_of_t<_Promise>> && requires(_Promise& __p) {
  { __p.unhandled_stopped() } -> convertible_to<coroutine_handle<>>;
} && __sender_to<_Sndr, __awaitable_receiver<_Sndr, _Promise>>;

template <class _Sndr, class _Promise>
class __sender_awaitable {
  using _Receiver = __awaitable_receiver<_Sndr, _Promise>;
  using _Value    = typename _Receiver::_Value;
  typename _Receiver::_Storage __result_{};
  connect_result_t<_Sndr, _Receiver> __state_;

public:
  _LIBCPP_HIDE_FROM_ABI __sender_awaitable(_Sndr&& __sndr, _Promise& __p)
      : __state_(execution::connect(
            std::forward<_Sndr>(__sndr),
            _Receiver{std::addressof(__result_), coroutine_handle<_Promise>::from_promise(__p)})) {}
  __sender_awaitable(__sender_awaitable&&) = delete;

  _LIBCPP_HIDE_FROM_ABI static constexpr bool await_ready() noexcept { return false; }
  _LIBCPP_HIDE_FROM_ABI void await_suspend(coroutine_handle<_Promise>) noexcept { execution::start(__state_); }

  _LIBCPP_HIDE_FROM_ABI _Value await_resume() {
    if (__result_.index() == 2)
      std::rethrow_exception(std::get<2>(__result_));
    if constexpr (!is_void_v<_Value>)
      return std::move(std::get<1>(__result_));
  }
};

template <class _Sndr>
concept __can_adapt_for_await_completion = requires(_Sndr&& __s) {
  execution::get_await_completion_adaptor(execution::get_env(__s))(std::forward<_Sndr>(__s));
};

// Preserve prvalues for a member with a by-value explicit object parameter.
// At run time the environment must also outlive that member invocation.
template <class _Sndr>
  requires __can_adapt_for_await_completion<_Sndr>
auto __adapt_for_await_completion() noexcept(
    noexcept(execution::get_await_completion_adaptor(execution::get_env(std::declval<_Sndr>()))(std::declval<_Sndr>())))
    -> decltype(execution::get_await_completion_adaptor(execution::get_env(std::declval<_Sndr>()))(
        std::declval<_Sndr>()));

template <class _Sndr>
_Sndr __adapt_for_await_completion() noexcept;

struct as_awaitable_t {
private:
  enum class __kind { __direct, __adapted, __identity, __sender, __invalid };

  template <class _Expr, class _Promise>
  using __transformed =
      decltype(execution::transform_sender(std::declval<_Expr>(), execution::get_env(std::declval<_Promise&>())));

  // Probe each candidate only after ruling out all higher-priority ones.
  template <class _Expr, class _Promise>
  _LIBCPP_HIDE_FROM_ABI static consteval __kind __select() {
    if constexpr (requires { std::declval<_Expr>().as_awaitable(std::declval<_Promise&>()); }) {
      return __kind::__direct;
    } else if constexpr (!__single_sender<_Expr, env_of_t<_Promise>>) {
      return __kind::__identity;
    } else {
      using _Transformed = __transformed<_Expr, _Promise>;
      using _Adapted     = decltype(execution::__adapt_for_await_completion<_Transformed>());
      if constexpr (requires {
                      execution::__adapt_for_await_completion<_Transformed>().as_awaitable(std::declval<_Promise&>());
                    })
        return __kind::__adapted;
      else if constexpr (__is_awaitable_after_transform<_Expr, decay_t<_Promise>>)
        return __kind::__identity;
      else if constexpr (__awaitable_sender<add_rvalue_reference_t<_Adapted>, _Promise>)
        return __kind::__sender;
      else
        return __kind::__invalid;
    }
  }

  template <class _Expr, class _Promise>
  _LIBCPP_HIDE_FROM_ABI static consteval bool __nothrow() {
    constexpr auto __choice = __select<_Expr, _Promise>();
    if constexpr (__choice == __kind::__direct)
      return noexcept(std::declval<_Expr>().as_awaitable(std::declval<_Promise&>()));
    else if constexpr (__choice == __kind::__adapted)
      return noexcept(
                 execution::transform_sender(std::declval<_Expr>(), execution::get_env(std::declval<_Promise&>()))) &&
             noexcept(execution::__adapt_for_await_completion<__transformed<_Expr, _Promise>>().as_awaitable(
                 std::declval<_Promise&>()));
    else
      return __choice == __kind::__identity;
  }

  template <class _Sndr, class _Promise>
  _LIBCPP_HIDE_FROM_ABI static auto __connect(_Sndr&& __s, _Promise& __p) {
    return __sender_awaitable<_Sndr&&, _Promise>{std::forward<_Sndr>(__s), __p};
  }

  template <__kind _Choice, class _Sndr, class _Promise>
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) __adapt(_Sndr&& __s, _Promise& __p) {
    if constexpr (_Choice == __kind::__adapted)
      return execution::get_await_completion_adaptor(execution::get_env(__s))(std::forward<_Sndr>(__s))
          .as_awaitable(__p);
    else if constexpr (__can_adapt_for_await_completion<_Sndr>)
      return __connect(execution::get_await_completion_adaptor(execution::get_env(__s))(std::forward<_Sndr>(__s)), __p);
    else
      return __connect(std::forward<_Sndr>(__s), __p);
  }

public:
  template <class _Expr, class _Promise>
    requires(__select<_Expr &&, _Promise>() != __kind::__invalid)
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto)
  operator()(_Expr&& __expr, _Promise& __p) noexcept(__nothrow<_Expr&&, _Promise>()) {
    constexpr auto __choice = __select<_Expr&&, _Promise>();
    if constexpr (__choice == __kind::__direct) {
      using _Awaitable = decltype(std::forward<_Expr>(__expr).as_awaitable(__p));
      static_assert(__is_awaitable<_Awaitable, decay_t<_Promise>>, "as_awaitable must return an awaitable");
      return std::forward<_Expr>(__expr).as_awaitable(__p);
    } else if constexpr (__choice == __kind::__identity) {
      return std::forward<_Expr>(__expr);
    } else if constexpr (__choice == __kind::__adapted &&
                         !__can_adapt_for_await_completion<__transformed<_Expr&&, _Promise>>) {
      return execution::transform_sender(std::forward<_Expr>(__expr), execution::get_env(__p)).as_awaitable(__p);
    } else {
      return __adapt<__choice>(execution::transform_sender(std::forward<_Expr>(__expr), execution::get_env(__p)), __p);
    }
  }
};

inline constexpr as_awaitable_t as_awaitable{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_AS_AWAITABLE_H
