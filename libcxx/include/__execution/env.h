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
#include <__cstddef/size_t.h>
#include <__type_traits/unwrap_ref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/integer_sequence.h>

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

// The constraint uses a default-constructed tag, but the actual call passes
// the named tag as an lvalue. Use that expression for selection and noexcept.
template <size_t _Index, class _QueryTag, class... _Args>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) __first_match(const auto& __env) noexcept {
  const auto& [... __children, __tail] = __env;
  if constexpr (_Index == sizeof...(__children))
    return execution::__first_match<0, _QueryTag, _Args...>(__tail);
  else if constexpr (requires(_QueryTag& __q) { __children...[_Index].query(__q, std::declval<_Args>()...); })
    return (__children...[_Index]);
  else
    return execution::__first_match<_Index + 1, _QueryTag, _Args...>(__env);
}

#  define _LIBCPP_EXECUTION_ENV_QUERY                                                                                  \
    template <class _QueryTag, class... _Args>                                                                         \
      requires(__has_query<_Envs, _QueryTag, _Args...> || ...)                                                         \
    _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_QueryTag __q, _Args&&... __args) const noexcept(noexcept(    \
        execution::__first_match<0, _QueryTag, _Args...>(*this).query(__q, std::forward<_Args>(__args)...))) {         \
      return execution::__first_match<0, _QueryTag, _Args...>(*this).query(__q, std::forward<_Args>(__args)...);       \
    }

// List the children directly so each accepts its own braced initializer.
// There is no pack expansion for data members. After eight children, use
// another env in place of the non-assignable marker and continue lookup there.
#  define _LIBCPP_EXECUTION_ENV_FIELDS_0
#  define _LIBCPP_EXECUTION_ENV_FIELDS_1 _Envs...[0] __e0_;
#  define _LIBCPP_EXECUTION_ENV_FIELDS_2 _LIBCPP_EXECUTION_ENV_FIELDS_1 _Envs...[1] __e1_;
#  define _LIBCPP_EXECUTION_ENV_FIELDS_3 _LIBCPP_EXECUTION_ENV_FIELDS_2 _Envs...[2] __e2_;
#  define _LIBCPP_EXECUTION_ENV_FIELDS_4 _LIBCPP_EXECUTION_ENV_FIELDS_3 _Envs...[3] __e3_;
#  define _LIBCPP_EXECUTION_ENV_FIELDS_5 _LIBCPP_EXECUTION_ENV_FIELDS_4 _Envs...[4] __e4_;
#  define _LIBCPP_EXECUTION_ENV_FIELDS_6 _LIBCPP_EXECUTION_ENV_FIELDS_5 _Envs...[5] __e5_;
#  define _LIBCPP_EXECUTION_ENV_FIELDS_7 _LIBCPP_EXECUTION_ENV_FIELDS_6 _Envs...[6] __e6_;
#  define _LIBCPP_EXECUTION_ENV_FIELDS_8 _LIBCPP_EXECUTION_ENV_FIELDS_7 _Envs...[7] __e7_;

template <class... _Envs>
concept __queryable_pack = (__queryable<_Envs> && ...);

template <class... _Envs>
  requires __queryable_pack<_Envs...>
struct env {
  template <size_t... _Is>
  static auto __tail(index_sequence<_Is...>) -> env<_Envs...[_Is + 8]...>;

  _LIBCPP_EXECUTION_ENV_FIELDS_8
  decltype(__tail(make_index_sequence<sizeof...(_Envs) - 8>{})) __rest_;

  _LIBCPP_EXECUTION_ENV_QUERY
};

#  define _LIBCPP_EXECUTION_ENV(_Size)                                                                                 \
    template <class... _Envs>                                                                                          \
      requires __queryable_pack<_Envs...> && (sizeof...(_Envs) == _Size)                                               \
    struct env<_Envs...> {                                                                                             \
      _LIBCPP_EXECUTION_ENV_FIELDS_##_Size _LIBCPP_NO_UNIQUE_ADDRESS const __no_assign<env> __no_assign_ = {};         \
      _LIBCPP_EXECUTION_ENV_QUERY                                                                                      \
    };

_LIBCPP_EXECUTION_ENV(0)
_LIBCPP_EXECUTION_ENV(1)
_LIBCPP_EXECUTION_ENV(2)
_LIBCPP_EXECUTION_ENV(3)
_LIBCPP_EXECUTION_ENV(4)
_LIBCPP_EXECUTION_ENV(5)
_LIBCPP_EXECUTION_ENV(6)
_LIBCPP_EXECUTION_ENV(7)
_LIBCPP_EXECUTION_ENV(8)

#  undef _LIBCPP_EXECUTION_ENV
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_8
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_7
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_6
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_5
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_4
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_3
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_2
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_1
#  undef _LIBCPP_EXECUTION_ENV_FIELDS_0
#  undef _LIBCPP_EXECUTION_ENV_QUERY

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
