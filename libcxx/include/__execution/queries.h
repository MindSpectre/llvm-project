// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_QUERIES_H
#define _LIBCPP___EXECUTION_QUERIES_H

#include <__concepts/constructible.h>
#include <__concepts/derived_from.h>
#include <__concepts/equality_comparable.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__cstddef/size_t.h>
#include <__stop_token/concepts.h>
#include <__stop_token/never_stop_token.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

// [exec.fwd.env]
struct forwarding_query_t {
  template <class _Query>
  _LIBCPP_HIDE_FROM_ABI constexpr auto operator()(_Query&& __query) const noexcept {
    if constexpr (requires { std::forward<_Query>(__query).query(*this); }) {
      static_assert(noexcept(std::forward<_Query>(__query).query(*this)), "forwarding_query must be noexcept");
      static_assert(
          same_as<decltype(std::forward<_Query>(__query).query(*this)), bool>, "forwarding_query must return bool");
      return std::forward<_Query>(__query).query(*this);
    } else {
      return derived_from<remove_cvref_t<_Query>, forwarding_query_t>;
    }
  }
};

inline constexpr forwarding_query_t forwarding_query{};

// [allocator.requirements.general]
template <class _Alloc>
concept __simple_allocator = requires(_Alloc __alloc, size_t __n) {
  { *__alloc.allocate(__n) } -> same_as<typename _Alloc::value_type&>;
  __alloc.deallocate(__alloc.allocate(__n), __n);
} && copy_constructible<_Alloc> && equality_comparable<_Alloc>;

// [exec.get.allocator]
struct get_allocator_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
    requires requires(const _Env& __env, const get_allocator_t& __tag) { __env.query(__tag); }
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept {
    static_assert(noexcept(__env.query(*this)), "get_allocator must be noexcept");
    static_assert(__simple_allocator<remove_cvref_t<decltype(__env.query(*this))>>,
                  "get_allocator must return a simple allocator");
    return __env.query(*this);
  }
};

inline constexpr get_allocator_t get_allocator{};

// [exec.get.scheduler.allocator]
struct get_scheduler_allocator_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
    requires requires(const _Env& __env, const get_scheduler_allocator_t& __tag) {
      __env.query(__tag);
    } || requires(const _Env& __env) { std::get_allocator(__env); }
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept {
    if constexpr (requires { __env.query(*this); }) {
      static_assert(noexcept(__env.query(*this)), "get_scheduler_allocator must be noexcept");
      static_assert(__simple_allocator<remove_cvref_t<decltype(__env.query(*this))>>,
                    "get_scheduler_allocator must return a simple allocator");
      return __env.query(*this);
    } else {
      return std::get_allocator(__env);
    }
  }
};

inline constexpr get_scheduler_allocator_t get_scheduler_allocator{};

#  if _LIBCPP_HAS_THREADS

// [exec.get.stop.token]
struct get_stop_token_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept {
    if constexpr (requires { __env.query(*this); }) {
      static_assert(noexcept(__env.query(*this)), "get_stop_token must be noexcept");
      static_assert(stoppable_token<remove_cvref_t<decltype(__env.query(*this))>>,
                    "get_stop_token must return a stoppable token");
      return __env.query(*this);
    } else {
      return never_stop_token{};
    }
  }
};

inline constexpr get_stop_token_t get_stop_token{};

template <class _Tp>
using stop_token_of_t = remove_cvref_t<decltype(std::get_stop_token(std::declval<_Tp>()))>;

#  endif // _LIBCPP_HAS_THREADS

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_QUERIES_H
