// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_GET_COMPLETION_SIGNATURES_H
#define _LIBCPP___EXECUTION_GET_COMPLETION_SIGNATURES_H

#include <__config>
#include <__exception/exception.h>
#include <__exception/exception_ptr.h>
#include <__execution/awaitable.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/domain.h>
#include <__execution/env.h>
#include <__execution/sender.h>
#include <__fwd/tuple.h>
#include <__fwd/variant.h>
#include <__type_traits/conditional.h>
#include <__type_traits/decay.h>
#include <__type_traits/integral_constant.h>
#include <__type_traits/is_void.h>
#include <__type_traits/remove_reference.h>
#include <__type_traits/type_identity.h>
#include <__utility/declval.h>
#include <__utility/unreachable.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

struct dependent_sender_error : exception {};

// [exec.getcomplsigs]
template <class _Sndr, class... _Promise>
  requires __is_awaitable<_Sndr, _Promise...>
_LIBCPP_HIDE_FROM_ABI consteval auto __await_completion_signatures() {
  using _Result = __await_result_t<_Sndr, _Promise...>;
  if constexpr (is_void_v<_Result>)
    return completion_signatures<set_value_t(), set_error_t(exception_ptr), set_stopped_t()>{};
  else
    return completion_signatures<set_value_t(_Result), set_error_t(exception_ptr), set_stopped_t()>{};
}

template <class _Error>
_LIBCPP_HIDE_FROM_ABI consteval completion_signatures<> __signature_error() {
#  if _LIBCPP_HAS_EXCEPTIONS
  throw _Error();
#  else
  std::__libcpp_unreachable();
#  endif
}

template <class _Sndr, class... _Env>
concept __has_signatures =
    requires { remove_reference_t<_Sndr>::template get_completion_signatures<_Sndr, _Env...>(); };

template <class _Sndr, class... _Env>
_LIBCPP_HIDE_FROM_ABI consteval auto __checked_signatures() {
  using _Sender = remove_reference_t<_Sndr>;
  if constexpr (requires {
                  { _Sender::template get_completion_signatures<_Sndr, _Env...>() } -> __valid_completion_signatures;
                  typename bool_constant<(void(_Sender::template get_completion_signatures<_Sndr, _Env...>()), true)>;
                }) {
    return _Sender::template get_completion_signatures<_Sndr, _Env...>();
  } else {
    // Evaluate the selected customization even when its result is invalid, so
    // that an exception from it takes precedence over our own diagnostic.
    (void)_Sender::template get_completion_signatures<_Sndr, _Env...>();
    return execution::__signature_error<exception>();
  }
}

template <class _Sndr, class... _Env>
struct __signature_sender {
  using type = _Sndr;
};

template <class _Sndr, class _Env>
struct __signature_sender<_Sndr, _Env> {
  using type = decltype(execution::transform_sender(std::declval<_Sndr>(), std::declval<_Env>()));
};

template <class _Sndr, class... _Env>
  requires(sizeof...(_Env) <= 1)
_LIBCPP_HIDE_FROM_ABI consteval auto get_completion_signatures() -> __valid_completion_signatures auto {
  using _NewSndr = typename __signature_sender<_Sndr, _Env...>::type;
  if constexpr (__has_signatures<_NewSndr, _Env...>) {
    return execution::__checked_signatures<_NewSndr, _Env...>();
  } else if constexpr (__has_signatures<_NewSndr>) {
    return execution::__checked_signatures<_NewSndr>();
  } else if constexpr (__is_awaitable<_NewSndr, __env_promise<_Env>...>) {
    return execution::__await_completion_signatures<_NewSndr, __env_promise<_Env>...>();
  } else if constexpr (sizeof...(_Env) == 0) {
    return execution::__signature_error<dependent_sender_error>();
  } else {
    return execution::__signature_error<exception>();
  }
}

// [exec.snd.concepts]
template <class _Sndr, class... _Env>
concept sender_in = sender<_Sndr> && (sizeof...(_Env) <= 1) && (__queryable<_Env> && ...) && requires {
  typename bool_constant<(void(execution::get_completion_signatures<_Sndr, _Env...>()), true)>;
};

template <class _Sndr>
_LIBCPP_HIDE_FROM_ABI consteval bool __is_dependent_sender() {
#  if _LIBCPP_HAS_EXCEPTIONS && defined(__cpp_constexpr_exceptions) && defined(__cpp_lib_constexpr_exceptions)
  try {
    execution::get_completion_signatures<_Sndr>();
    return false;
  } catch (dependent_sender_error&) {
    return true;
  }
#  else
  // Without constexpr exceptions we cannot distinguish an unavailable query
  // from a malformed one. sender_in still rejects both.
  return !sender_in<_Sndr>;
#  endif
}

template <class _Sndr>
concept dependent_sender = sender<_Sndr> && bool_constant<execution::__is_dependent_sender<_Sndr>()>::value;

template <class _Sndr, class... _Env>
  requires sender_in<_Sndr, _Env...>
using completion_signatures_of_t = decltype(execution::get_completion_signatures<_Sndr, _Env...>());

// [exec.cmplsig]
template <class... _Ts>
using __decayed_tuple = tuple<decay_t<_Ts>...>;

// Keep the original number of value signatures. In particular, two
// alternatives that decay to the same type still do not form a single sender.
template <class _Values>
struct __single_sender_value {};

template <>
struct __single_sender_value<completion_signatures<>> : type_identity<void> {};

template <>
struct __single_sender_value<completion_signatures<set_value_t()>> : type_identity<void> {};

template <class _Tp>
struct __single_sender_value<completion_signatures<set_value_t(_Tp)>> : decay<_Tp> {};

template <class... _Ts>
struct __single_sender_value<completion_signatures<set_value_t(_Ts...)>> : type_identity<__decayed_tuple<_Ts...>> {};

template <class _Sndr, class... _Env>
using __single_sender_value_type = typename __single_sender_value<
    typename __gather_signatures_impl<set_value_t, completion_signatures_of_t<_Sndr, _Env...>>::type>::type;

template <class _Sndr, class... _Env>
concept __single_sender =
    sender_in<_Sndr, _Env...> && requires { typename __single_sender_value_type<_Sndr, _Env...>; };

struct __empty_variant {
  __empty_variant() = delete;
};

template <class... _Ts>
using __variant_or_empty = _If<sizeof...(_Ts) == 0, __empty_variant, __unique_types_t<variant, decay_t<_Ts>...>>;

template <class _Sndr,
          class _Env                         = env<>,
          template <class...> class _Tuple   = __decayed_tuple,
          template <class...> class _Variant = __variant_or_empty>
  requires sender_in<_Sndr, _Env>
using value_types_of_t = __gather_signatures<set_value_t, completion_signatures_of_t<_Sndr, _Env>, _Tuple, _Variant>;

template <class _Sndr, class _Env = env<>, template <class...> class _Variant = __variant_or_empty>
  requires sender_in<_Sndr, _Env>
using error_types_of_t =
    __gather_signatures<set_error_t, completion_signatures_of_t<_Sndr, _Env>, type_identity_t, _Variant>;

template <class _Sndr, class _Env = env<>>
  requires sender_in<_Sndr, _Env>
constexpr bool sends_stopped = completion_signatures_of_t<_Sndr, _Env>::__count_of(set_stopped_t()) != 0;

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_GET_COMPLETION_SIGNATURES_H
