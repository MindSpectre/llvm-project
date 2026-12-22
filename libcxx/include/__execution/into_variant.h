// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_INTO_VARIANT_H
#define _LIBCPP___EXECUTION_INTO_VARIANT_H

#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception.h>
#include <__exception/exception_ptr.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__execution/then.h>
#include <__execution/try_eval.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_constructible.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/type_identity.h>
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

// [exec.into.variant]
struct into_variant_t;

// Mapping values into a variant preserves the child's signature dependency.
template <class _Child>
  requires requires { typename __signature_query<_Child>::type; }
struct __signature_query<__basic_sender<into_variant_t, __empty_data, _Child>> : __signature_query<_Child> {};

// The converting constructor of variant moves the selected tuple into place.
// Check that alternative in isolation, since another may fail CHECK-TYPES.
template <class... _Args>
inline constexpr bool __nothrow_into_variant =
    noexcept(__decayed_tuple<_Args...>{std::declval<_Args>()...}) &&
    is_nothrow_move_constructible_v<__decayed_tuple<_Args...>>;

// Attribute queries only need the completion tags, so they can omit _Variant.
template <class _Variant = void>
struct __into_variant_signatures {
  template <class _Tag, class... _Args>
  _LIBCPP_HIDE_FROM_ABI static consteval auto operator()(_Tag (*)(_Args...)) {
    if constexpr (!(is_constructible_v<decay_t<_Args>, _Args> && ...))
      return execution::__signature_error<exception>();
    else if constexpr (!same_as<_Tag, set_value_t>)
      return completion_signatures<_Tag(_Args...)>{};
    else {
      using _Tuple = __decayed_tuple<_Args...>;
      if constexpr (!is_move_constructible_v<_Tuple> || !requires { _Tuple{std::declval<_Args>()...}; })
        return execution::__signature_error<exception>();
      else if constexpr (__nothrow_into_variant<_Args...>)
        return execution::__set_value_signatures<_Variant>();
      else
        return execution::__set_value_signatures<_Variant, set_error_t(exception_ptr)>();
    }
  }
};

template <>
struct __impls_for<into_variant_t> : __default_impls {
  static constexpr auto __get_attrs = []<class _Child>(const auto&, const _Child& __child) noexcept {
    return __mapped_attrs<_Child, __into_variant_signatures<>>{{execution::get_env(__child)}};
  };

  static constexpr auto __get_state = []<class _Sndr, class _Rcvr>(_Sndr&&, _Rcvr&) noexcept
      -> type_identity<value_types_of_t<__child_type<_Sndr>, __fwd_env_t<env_of_t<_Rcvr>>>> { return {}; };

  static constexpr auto __complete = []<class _State, class _Tag, class... _Args>(
                                         auto, _State, auto& __rcvr, _Tag, _Args&&... __args) noexcept {
    if constexpr (same_as<_Tag, set_value_t>) {
      using _Variant = typename _State::type;
      execution::__try_eval(__rcvr, [&]() noexcept(__nothrow_into_variant<_Args...>) {
        execution::set_value(std::move(__rcvr), _Variant(__decayed_tuple<_Args...>{std::forward<_Args>(__args)...}));
      });
    } else {
      _Tag()(std::move(__rcvr), std::forward<_Args>(__args)...);
    }
  };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    auto __sigs    = execution::get_completion_signatures<__child_type<_Sndr>, __fwd_env_t<_Envs>...>();
    using _Variant = __gather_signatures<set_value_t, decltype(__sigs), __decayed_tuple, __variant_or_empty>;
    return execution::__map_signatures(__sigs, __into_variant_signatures<_Variant>{});
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

struct into_variant_t : sender_adaptor_closure<into_variant_t> {
  template <sender _Sndr>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr) {
    return execution::__make_sender(into_variant_t(), {}, std::forward<_Sndr>(__sndr));
  }
};

inline constexpr into_variant_t into_variant{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_INTO_VARIANT_H
