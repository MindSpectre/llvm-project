// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_AWAITABLE_H
#define _LIBCPP___EXECUTION_AWAITABLE_H

#include <__config>
#include <__coroutine/coroutine_handle.h>
#include <__coroutine/trivial_awaitables.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_same.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/type_identity.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.awaitable]
template <class _Tp>
concept __await_suspend_result =
    is_same_v<_Tp, void> || is_same_v<_Tp, bool> || __is_specialization_v<_Tp, coroutine_handle>;

template <class _Awaiter, class... _Promise>
concept __is_awaiter = requires(_Awaiter& __a, coroutine_handle<_Promise...> __h) {
  __a.await_ready() ? 1 : 0;
  { __a.await_suspend(__h) } -> __await_suspend_result;
  __a.await_resume();
};

// Model GET-AWAITER in unevaluated operands. A function returning _Tp preserves
// prvalues (and guaranteed copy elision) as well as lvalues and xvalues.
template <class _Tp>
_Tp __await_operand() noexcept;

template <class _Tp, class _Promise>
auto __await_transform(_Promise& __p) -> decltype(__p.await_transform(execution::__await_operand<_Tp>()));

// With no promise or no await_transform, use the original operand. A single
// addressable but non-viable await_transform still blocks the fallback.
template <class _Tp, class... _Promise>
  requires((!requires { &_Promise::await_transform; }) && ...)
_Tp __await_transform(_Promise&...);

template <class _Tp>
using __member_awaiter_t = decltype(execution::__await_operand<_Tp>().operator co_await());

template <class _Tp>
using __non_member_awaiter_t = decltype(operator co_await(execution::__await_operand<_Tp>()));

// Probe each return type lazily. Deducing the return type of an unused
// operator co_await can instantiate its body.
template <class _Tp>
_LIBCPP_HIDE_FROM_ABI consteval auto __get_awaiter() {
  if constexpr (requires { typename __member_awaiter_t<_Tp>; })
    return type_identity<__member_awaiter_t<_Tp>>{};
  else if constexpr (requires { typename __non_member_awaiter_t<_Tp>; })
    return type_identity<__non_member_awaiter_t<_Tp>>{};
  else
    return type_identity<_Tp>{};
}

template <class _Tp>
using __awaiter_after_transform_t = typename decltype(execution::__get_awaiter<_Tp>())::type;

template <class _Tp, class... _Promise>
concept __is_awaitable_after_transform = requires {
  execution::__await_operand<_Tp>();
  { execution::__await_operand<__awaiter_after_transform_t<_Tp>>() } -> __is_awaiter<_Promise...>;
};

template <class _Tp, class... _Promise>
using __transformed_awaitable_t = decltype(execution::__await_transform<_Tp>(std::declval<_Promise&>()...));

template <class _Tp, class... _Promise>
concept __is_awaitable = requires {
  execution::__await_operand<_Tp>();
} && __is_awaitable_after_transform<__transformed_awaitable_t<_Tp, _Promise...>, _Promise...>;

template <class _Tp, class... _Promise>
using __awaiter_t = __awaiter_after_transform_t<__transformed_awaitable_t<_Tp, _Promise...>>;

template <class _Tp, class... _Promise>
  requires __is_awaitable<_Tp, _Promise...>
using __await_result_t = decltype(std::declval<__awaiter_t<_Tp, _Promise...>&>().await_resume());

// The result of as_awaitable is already transformed. Check it against the
// actual promise's handle without recursively invoking await_transform.
template <class _Tp, class _Promise>
concept __has_as_awaitable =
    __is_awaitable_after_transform<decltype(std::declval<_Tp>().as_awaitable(std::declval<_Promise&>())),
                                   decay_t<_Promise>>;

template <class _Derived>
struct __with_await_transform {
  template <class _Tp>
  _LIBCPP_HIDE_FROM_ABI _Tp&& await_transform(_Tp&& __value) noexcept {
    return std::forward<_Tp>(__value);
  }

  template <__has_as_awaitable<_Derived> _Tp>
  _LIBCPP_HIDE_FROM_ABI auto
  await_transform(_Tp&& __value) noexcept(noexcept(std::forward<_Tp>(__value).as_awaitable(std::declval<_Derived&>())))
      -> decltype(std::forward<_Tp>(__value).as_awaitable(std::declval<_Derived&>())) {
    return std::forward<_Tp>(__value).as_awaitable(static_cast<_Derived&>(*this));
  }
};

// Used only for type computation.
template <class _Env>
struct __env_promise : __with_await_transform<__env_promise<_Env>> {
  void get_return_object() noexcept;
  suspend_always initial_suspend() noexcept;
  suspend_always final_suspend() noexcept;
  void unhandled_exception() noexcept;
  void return_void() noexcept;
  coroutine_handle<> unhandled_stopped() noexcept;

  const _Env& get_env() const noexcept;
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_AWAITABLE_H
