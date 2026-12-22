// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SENDER_H
#define _LIBCPP___EXECUTION_SENDER_H

#include <__concepts/constructible.h>
#include <__concepts/derived_from.h>
#include <__config>
#include <__cstddef/size_t.h>
#include <__execution/awaitable.h>
#include <__execution/env.h>
#include <__fwd/tuple.h>
#include <__tuple/tuple_element.h>
#include <__type_traits/conditional.h>
#include <__type_traits/is_convertible.h>
#include <__type_traits/is_reference.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/remove_reference.h>
#include <__type_traits/type_identity.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/integer_sequence.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.snd.concepts]
struct sender_tag {};

// A library sender may identify the one query that determines its
// completion signatures. write_env can then resolve that dependency.
template <class _Sndr>
struct __signature_query;

template <class _Sndr>
concept __is_sender = derived_from<typename _Sndr::sender_concept, sender_tag>;

template <class _Sndr>
concept __enable_sender = __is_sender<_Sndr> || __is_awaitable<_Sndr, __env_promise<env<>>>;

template <class _Sndr>
inline constexpr bool enable_sender = __enable_sender<_Sndr>;

template <class _Sndr>
concept sender = enable_sender<remove_cvref_t<_Sndr>> && requires(const remove_cvref_t<_Sndr>& __sndr) {
  { execution::get_env(__sndr) } -> __queryable;
} && move_constructible<remove_cvref_t<_Sndr>> && constructible_from<remove_cvref_t<_Sndr>, _Sndr>;

// tuple_size alone determines the binding count for tuple-like types. Check
// that every get<I> can initialize its binding before deducing the tag.
template <class _Result, class _Element>
concept __binds_to = is_convertible_v<_Result, _If<is_lvalue_reference_v<_Result>, _Element&, _Element&&>>;

template <class _Sndr, size_t _Index>
_LIBCPP_HIDE_FROM_ABI consteval bool __has_sender_element() {
  if constexpr (!requires { typename tuple_element<_Index, remove_cvref_t<_Sndr>>::type; }) {
    return false;
  } else {
    using _Element = tuple_element_t<_Index, remove_reference_t<_Sndr>>;
    // A member get suppresses ADL even when its result cannot bind to the element.
    if constexpr (requires { std::declval<_Sndr>().template get<_Index>(); })
      return requires {
        { std::declval<_Sndr>().template get<_Index>() } -> __binds_to<_Element>;
      };
    else
      return requires {
        { get<_Index>(std::declval<_Sndr>()) } -> __binds_to<_Element>;
      };
  }
}

template <class _Sndr, size_t... _Is>
_LIBCPP_HIDE_FROM_ABI consteval bool __can_bind_sender(index_sequence<_Is...>) {
  return (__has_sender_element<_Sndr, _Is>() && ...);
}

template <class _Sndr>
  requires(__builtin_structured_binding_size(remove_cvref_t<_Sndr>) >= 2) && (!requires {
            tuple_size<remove_cvref_t<_Sndr>>::value;
          } || execution::__can_bind_sender<_Sndr>(make_index_sequence<tuple_size<remove_cvref_t<_Sndr>>::value>{}))
_LIBCPP_HIDE_FROM_ABI auto __sender_tag(_Sndr&& __sndr) {
  auto&& [__tag, __data, ... __children] = std::forward<_Sndr>(__sndr);
  if constexpr (requires { auto(__tag); })
    return type_identity<decltype(auto(__tag))>{};
}

template <sender _Sndr>
using tag_of_t = typename decltype(execution::__sender_tag(std::declval<_Sndr>()))::type;

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_SENDER_H
