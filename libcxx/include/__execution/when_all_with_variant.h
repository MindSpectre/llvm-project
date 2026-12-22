// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_WHEN_ALL_WITH_VARIANT_H
#define _LIBCPP___EXECUTION_WHEN_ALL_WITH_VARIANT_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/into_variant.h>
#include <__execution/sender.h>
#include <__execution/when_all.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/forward_like.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.when.all]
struct when_all_with_variant_t {
  template <sender... _Sndrs>
    requires(sizeof...(_Sndrs) != 0)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndrs&&... __sndrs) {
    return execution::__make_sender(when_all_with_variant_t{}, {}, std::forward<_Sndrs>(__sndrs)...);
  }

  template <sender _Sndr>
    requires same_as<tag_of_t<_Sndr>, when_all_with_variant_t> &&
             (__builtin_structured_binding_size(remove_cvref_t<_Sndr>) > 2)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto transform_sender(set_value_t, _Sndr&& __sndr, const auto&) {
    auto&& [__tag, __data, ... __children] = std::forward<_Sndr>(__sndr);
    return execution::when_all(execution::into_variant(std::forward_like<_Sndr>(__children))...);
  }
};

inline constexpr when_all_with_variant_t when_all_with_variant{};

template <>
struct __impls_for<when_all_with_variant_t> : __default_impls {
  static constexpr auto __get_attrs =
      []<class... _Children>(const auto& __data, const _Children&... __children) noexcept {
        // when_all stores only the last child's attributes. Map those in place
        // without constructing any of the intermediate senders.
        using _Attrs = __when_all_attrs<decltype(execution::into_variant(std::declval<_Children>()))...>;
        return _Attrs{{__impls_for<into_variant_t>::__get_attrs(__data, __children...[sizeof...(_Children) - 1])}};
      };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Joined = decltype(when_all_with_variant.transform_sender(set_value, std::declval<_Sndr>(), env<>{}));
    return execution::get_completion_signatures<_Joined, _Envs...>();
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_WHEN_ALL_WITH_VARIANT_H
