// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_JUST_H
#define _LIBCPP___EXECUTION_JUST_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/product_type.h>
#include <__execution/sender_env.h>
#include <__type_traits/decay.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.just]
template <class _Tag>
struct __just_impls : __default_impls {
  static constexpr auto __get_attrs = [](const auto&) noexcept { return __inline_attrs<_Tag>{}; };

  static constexpr auto __start = [](auto& __state, auto& __rcvr) noexcept {
    auto& [... __ts] = __state;
    _Tag()(std::move(__rcvr), std::move(__ts)...);
  };

  template <class... _Ts>
  static auto __signatures(const __product_type<_Ts...>&) -> completion_signatures<_Tag(_Ts...)>;

  template <class _Sndr, class...>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures()
      -> decltype(__signatures(std::declval<__data_type<_Sndr>>())) {
    return {};
  }
};

struct just_t;
struct just_error_t;
struct just_stopped_t;

template <>
struct __impls_for<just_t> : __just_impls<set_value_t> {};

template <>
struct __impls_for<just_error_t> : __just_impls<set_error_t> {};

template <>
struct __impls_for<just_stopped_t> : __just_impls<set_stopped_t> {};

struct just_t {
  template <__movable_value... _Ts>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Ts&&... __ts) {
    return execution::__make_sender(just_t{}, __product_type<decay_t<_Ts>...>{{{auto(std::forward<_Ts>(__ts))}...}});
  }
};

struct just_error_t {
  template <__movable_value _Error>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Error&& __err) {
    return execution::__make_sender(
        just_error_t{}, __product_type<decay_t<_Error>>{{{auto(std::forward<_Error>(__err))}}});
  }
};

struct just_stopped_t {
  // Keep the sender type dependent. When Clang 22 instantiates it while building
  // the std module, its connect member is unusable by importers.
  template <class _Data = __product_type<>>
    requires same_as<_Data, __product_type<>>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()() {
    return execution::__make_sender(just_stopped_t{}, _Data{});
  }
};

inline constexpr just_t just{};
inline constexpr just_error_t just_error{};
inline constexpr just_stopped_t just_stopped{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_JUST_H
