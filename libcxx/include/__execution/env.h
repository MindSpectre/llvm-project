// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_ENV_H
#define _LIBCPP___EXECUTION_ENV_H

#include <__concepts/destructible.h>
#include <__config>
#include <__type_traits/unwrap_ref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

template <class _Tp>
concept __queryable = destructible<_Tp>;

namespace execution {

// A const empty member prevents assignment without suppressing the implicit
// move constructor or losing aggregate initialization.
template <class _Owner>
struct __no_assign {};

// [exec.prop]
template <class _Value>
struct __prop_like {
  const _Value& query(auto) const noexcept;
};

template <class _QueryTag, class _Value>
struct prop {
  static_assert(
      requires { std::declval<_QueryTag>()(std::declval<__prop_like<_Value>>()); },
      "the query tag must be callable with a property of the given value type");

  _LIBCPP_NO_UNIQUE_ADDRESS _QueryTag __query_;
  // Values and environment children must permit guaranteed copy elision.
  _Value __value_;
  _LIBCPP_NO_UNIQUE_ADDRESS const __no_assign<prop> __no_assign_ = {};

  _LIBCPP_HIDE_FROM_ABI constexpr const _Value& query(_QueryTag, auto&&...) const noexcept { return __value_; }
};

template <class _QueryTag, class _Value>
prop(_QueryTag, _Value) -> prop<_QueryTag, unwrap_reference_t<_Value>>;

// [exec.env]
template <class _Env, class _QueryTag, class... _Args>
concept __has_query =
    requires(const _Env& __env, _Args&&... __args) { __env.query(_QueryTag(), std::forward<_Args>(__args)...); };

// Keep direct aggregate initialization (including immovable children), without
// requiring nested braces for the common small environments.
template <class... _Envs>
struct __env_storage;

template <>
struct __env_storage<> {
  _LIBCPP_NO_UNIQUE_ADDRESS const __no_assign<__env_storage> __no_assign_ = {};
};

template <class _E0>
struct __env_storage<_E0> {
  _E0 __first_;
  _LIBCPP_NO_UNIQUE_ADDRESS const __no_assign<__env_storage> __no_assign_ = {};
};

template <class _E0, class _E1>
struct __env_storage<_E0, _E1> {
  _E0 __first_;
  _E1 __second_;
  _LIBCPP_NO_UNIQUE_ADDRESS const __no_assign<__env_storage> __no_assign_ = {};
};

template <class _E0, class _E1, class _E2>
struct __env_storage<_E0, _E1, _E2> {
  _E0 __first_;
  _E1 __second_;
  _E2 __third_;
  _LIBCPP_NO_UNIQUE_ADDRESS const __no_assign<__env_storage> __no_assign_ = {};
};

template <class _E0, class _E1, class _E2, class _E3, class... _Rest>
struct __env_storage<_E0, _E1, _E2, _E3, _Rest...> {
  _E0 __first_;
  _E1 __second_;
  _E2 __third_;
  __env_storage<_E3, _Rest...> __rest_;
};

template <__queryable... _Envs>
struct env {
  __env_storage<_Envs...> __envs_;

private:
  // The constraint uses a default-constructed tag, but the actual call passes
  // the named tag as an lvalue. Use that expression for selection and noexcept.
  template <class _QueryTag, class... _Args>
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) __first_match(const auto& __envs) noexcept {
    if constexpr (requires(_QueryTag& __q) { __envs.__first_.query(__q, std::declval<_Args>()...); })
      return (__envs.__first_);
    else if constexpr (requires(_QueryTag& __q) { __envs.__second_.query(__q, std::declval<_Args>()...); })
      return (__envs.__second_);
    else if constexpr (requires(_QueryTag& __q) { __envs.__third_.query(__q, std::declval<_Args>()...); })
      return (__envs.__third_);
    else
      return __first_match<_QueryTag, _Args...>(__envs.__rest_);
  }

public:
  template <class _QueryTag, class... _Args>
    requires(__has_query<_Envs, _QueryTag, _Args...> || ...)
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_QueryTag __q, _Args&&... __args) const
      noexcept(noexcept(__first_match<_QueryTag, _Args...>(__envs_).query(__q, std::forward<_Args>(__args)...))) {
    return __first_match<_QueryTag, _Args...>(__envs_).query(__q, std::forward<_Args>(__args)...);
  }
};

template <class... _Envs>
env(_Envs...) -> env<unwrap_reference_t<_Envs>...>;

// [exec.get.env]
struct get_env_t {
  template <class _Tp>
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) operator()(const _Tp& __obj) noexcept {
    if constexpr (requires { __obj.get_env(); }) {
      static_assert(noexcept(__obj.get_env()), "get_env must be noexcept");
      static_assert(__queryable<decltype(__obj.get_env())>, "get_env must return a queryable type");
      return __obj.get_env();
    } else {
      return env<>{};
    }
  }
};

inline constexpr get_env_t get_env{};

template <class _Tp>
using env_of_t = decltype(execution::get_env(std::declval<_Tp>()));

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_ENV_H
