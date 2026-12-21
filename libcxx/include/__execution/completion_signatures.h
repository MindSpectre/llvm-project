// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_COMPLETION_SIGNATURES_H
#define _LIBCPP___EXECUTION_COMPLETION_SIGNATURES_H

#include <__config>
#include <__cstddef/size_t.h>
#include <__execution/completion_functions.h>
#include <__type_traits/conditional.h>
#include <__type_traits/is_same.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/type_list.h>
#include <__utility/integer_sequence.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

template <class _Fn>
struct __signature_traits;

template <class _Tag, class... _Args>
struct __signature_traits<_Tag(_Args...)> {
  using __tag        = _Tag;
  using __normalized = _Tag(_Args&&...);

  static constexpr bool __valid =
      is_same_v<_Tag, set_value_t> || (is_same_v<_Tag, set_error_t> && sizeof...(_Args) == 1) ||
      (is_same_v<_Tag, set_stopped_t> && sizeof...(_Args) == 0);

  template <template <class...> class _Tuple>
  using __apply = _Tuple<_Args...>;
};

// [exec.general], MATCHING-SIG
template <class _Fn1, class _Fn2>
inline constexpr bool __matching_sig =
    is_same_v<typename __signature_traits<_Fn1>::__normalized, typename __signature_traits<_Fn2>::__normalized>;

template <class _Fn>
concept __completion_signature = __signature_traits<_Fn>::__valid;

// [exec.cmplsig]
template <__completion_signature... _Fns>
struct completion_signatures {
  template <class _Tag>
  _LIBCPP_HIDE_FROM_ABI static constexpr size_t __count_of(_Tag) {
    return (size_t{0} + ... + is_same_v<_Tag, typename __signature_traits<_Fns>::__tag>);
  }

  template <class _Fn>
  _LIBCPP_HIDE_FROM_ABI static constexpr void __for_each(_Fn&& __fn) {
    (__fn(static_cast<_Fns*>(nullptr)), ...);
  }

  // Both packs are known before substitution into the templates, which may have fixed arity.
  template <template <class...> class _Tuple, template <class...> class _Variant>
  using __apply = _Variant<typename __signature_traits<_Fns>::template __apply<_Tuple>...>;
};

template <class _Tp>
concept __valid_completion_signatures = __is_specialization_v<_Tp, completion_signatures>;

template <class _Tag, class _Completions>
struct __gather_signatures_impl;

template <class _Tag, class... _Fns>
struct __gather_signatures_impl<_Tag, completion_signatures<_Fns...>> {
  // Select the matching signatures first. The tuple template need not accept the
  // argument lists of the other completion channels.
  static constexpr auto __indices = [] {
    struct {
      size_t __positions[sizeof...(_Fns) + 1]{};
      size_t __count = 0;
    } __result;
    constexpr bool __matches[] = {is_same_v<_Tag, typename __signature_traits<_Fns>::__tag>..., false};
    for (size_t __i = 0; __i < sizeof...(_Fns); ++__i)
      if (__matches[__i])
        __result.__positions[__result.__count++] = __i;
    return __result;
  }();

  template <size_t... _Is>
  static auto __select(index_sequence<_Is...>)
      -> completion_signatures<__type_pack_element<__indices.__positions[_Is], _Fns...>...>;

  using type = decltype(__select(make_index_sequence<__indices.__count>{}));
};

template <class _Tag,
          __valid_completion_signatures _Completions,
          template <class...> class _Tuple,
          template <class...> class _Variant>
using __gather_signatures =
    typename __gather_signatures_impl<_Tag, _Completions>::type::template __apply<_Tuple, _Variant>;

// Preserve the first occurrence of each type. Decay, when required, is the caller's responsibility.
template <class _Seen, class... _Ts>
struct __unique_types;

template <class... _Seen, class _Tp, class... _Ts>
struct __unique_types<__type_list<_Seen...>, _Tp, _Ts...>
    : __unique_types<_If<(is_same_v<_Tp, _Seen> || ...), __type_list<_Seen...>, __type_list<_Seen..., _Tp>>, _Ts...> {};

template <class... _Seen>
struct __unique_types<__type_list<_Seen...>> {
  template <template <class...> class _Collector>
  using __apply = _Collector<_Seen...>;
};

template <template <class...> class _Collector, class... _Ts>
using __unique_types_t = typename __unique_types<__type_list<>, _Ts...>::template __apply<_Collector>;

// Concatenate sets of signatures, preserving the first occurrence of each signature.
_LIBCPP_HIDE_FROM_ABI consteval auto __concat_signatures() { return completion_signatures<>{}; }

template <class... _Sigs, class... _Sets>
_LIBCPP_HIDE_FROM_ABI consteval auto __concat_signatures(completion_signatures<_Sigs...>, _Sets... __rest) {
  if constexpr (sizeof...(_Sets) == 0)
    return __unique_types_t<completion_signatures, _Sigs...>{};
  else
    return []<class... _Next>(completion_signatures<_Next...>, auto... __tail) {
      return execution::__concat_signatures(completion_signatures<_Sigs..., _Next...>{}, __tail...);
    }(__rest...);
}

// Each signature maps to zero or more completions. Evaluate the mapping so
// errors from the child or the adaptor propagate during constant evaluation.
template <class... _Sigs, class _Fn>
_LIBCPP_HIDE_FROM_ABI consteval auto __map_signatures(completion_signatures<_Sigs...>, _Fn __fn) {
  return execution::__concat_signatures(__fn(static_cast<_Sigs*>(nullptr))...);
}

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_COMPLETION_SIGNATURES_H
