// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SCHEDULER_QUERIES_H
#define _LIBCPP___EXECUTION_SCHEDULER_QUERIES_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/completion_functions.h>
#include <__execution/default_domain.h>
#include <__execution/queries.h>
#include <__execution/scheduler.h>
#include <__memory/addressof.h>
#include <__type_traits/common_reference.h>
#include <__type_traits/is_reference.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/remove_reference.h>
#include <__type_traits/type_identity.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.queries.expos]
template <class _Queryable, class _Tag, class... _Args>
concept __can_query = requires(const remove_reference_t<_Queryable>& __q, const _Tag& __tag, _Args&&... __args) {
  __q.query(__tag, std::forward<_Args>(__args)...);
};

template <class _Queryable, class _Tag, class... _Args>
  requires __can_query<_Queryable, _Tag, _Args...>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto)
__try_query(const _Queryable& __q,
            const _Tag& __tag,
            _Args&&... __args) noexcept(noexcept(__q.query(__tag, std::forward<_Args>(__args)...))) {
  return __q.query(__tag, std::forward<_Args>(__args)...);
}

template <class _Queryable, class _Tag, class... _Args>
  requires(!__can_query<_Queryable, _Tag, _Args...>) && __can_query<_Queryable, _Tag>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto)
__try_query(const _Queryable& __q, const _Tag& __tag, _Args&&...) noexcept(noexcept(__q.query(__tag))) {
  return __q.query(__tag);
}

struct get_scheduler_t;
struct get_domain_t;

template <class _Env>
struct __hide_scheduler {
  const _Env& __env_;

  template <class _Tag, class... _Args>
    requires(!same_as<remove_cvref_t<_Tag>, get_scheduler_t>) && (!same_as<remove_cvref_t<_Tag>, get_domain_t>) &&
            requires(const _Env& __env, _Tag&& __tag, _Args&&... __args) {
              __env.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...);
            }
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Tag&& __tag, _Args&&... __args) const
      noexcept(noexcept(__env_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...))) {
    return __env_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...);
  }
};

// [exec.get.compl.sched]
template <class _Tag>
concept __completion_tag = same_as<_Tag, set_value_t> || same_as<_Tag, set_error_t> || same_as<_Tag, set_stopped_t>;

template <class _Sch, class... _Envs>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) __recurse_query(_Sch&& __sch, _Envs&&... __envs) noexcept;

template <class _CPO>
struct get_completion_scheduler_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Queryable, class... _Envs>
    requires __completion_tag<_CPO> && (__can_query<_Queryable, get_completion_scheduler_t, _Envs...> ||
                                        __can_query<_Queryable, get_completion_scheduler_t>)
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Queryable& __q, _Envs&&... __envs) const noexcept {
    static_assert(noexcept(execution::__try_query(__q, *this, std::forward<_Envs>(__envs)...)),
                  "get_completion_scheduler must be noexcept");
    using _Sch = decltype(execution::__try_query(__q, *this, std::forward<_Envs>(__envs)...));
    static_assert(scheduler<decltype(execution::__recurse_query<_Sch>(std::declval<_Sch>(), std::declval<_Envs>()...))>,
                  "get_completion_scheduler must return a scheduler");
    return execution::__recurse_query<_Sch>(
        execution::__try_query(__q, *this, std::forward<_Envs>(__envs)...), std::forward<_Envs>(__envs)...);
  }

  template <class _Queryable, class... _Envs>
    requires __completion_tag<_CPO> && (sizeof...(_Envs) != 0) &&
             (!__can_query<_Queryable, get_completion_scheduler_t, _Envs...>) &&
             (!__can_query<_Queryable, get_completion_scheduler_t>) && scheduler<_Queryable>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  operator()(_Queryable&& __q, _Envs&&...) noexcept(noexcept(auto(std::forward<_Queryable>(__q)))) {
    static_assert(scheduler<remove_cvref_t<_Queryable>>, "get_completion_scheduler must return a scheduler");
    return std::forward<_Queryable>(__q);
  }
};

template <class _CPO>
inline constexpr get_completion_scheduler_t<_CPO> get_completion_scheduler{};

// Follow changes of scheduler type at compile time. A query can also return a
// different instance of the same type, so compare values until they stabilize.
template <class _Sch, class... _Envs>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) __recurse_query(_Sch&& __sch, _Envs&&... __envs) noexcept {
  const auto& __tag = execution::get_completion_scheduler<set_value_t>;
  if constexpr (requires { execution::__try_query(__sch, __tag, std::forward<_Envs>(__envs)...); }) {
    static_assert(noexcept(execution::__try_query(__sch, __tag, std::forward<_Envs>(__envs)...)),
                  "get_completion_scheduler must be noexcept");
    using _Next = decltype(execution::__try_query(__sch, __tag, std::forward<_Envs>(__envs)...));
    if constexpr (!same_as<remove_cvref_t<_Sch>, remove_cvref_t<_Next>>) {
      // A reference into a temporary scheduler must not escape.
      decltype(auto) __next = execution::__try_query(__sch, __tag, std::forward<_Envs>(__envs)...);
      if constexpr (is_reference_v<_Sch>)
        return execution::__recurse_query<_Next>(std::forward<_Next>(__next), std::forward<_Envs>(__envs)...);
      else
        return auto(execution::__recurse_query<_Next>(std::forward<_Next>(__next), std::forward<_Envs>(__envs)...));
    } else if constexpr (is_reference_v<_Sch> && is_reference_v<_Next>) {
      // The value query can add const to a borrowed scheduler.
      using _Ref                          = common_reference_t<_Sch, _Next>;
      remove_reference_t<_Ref>* __current = std::addressof(__sch);
      while (true) {
        auto&& __next = execution::__try_query(*__current, __tag, std::forward<_Envs>(__envs)...);
        if (*__current == __next)
          return static_cast<_Ref>(*__current);
        __current = std::addressof(__next);
      }
    } else {
      auto __current = std::forward<_Sch>(__sch);
      while (true) {
        decltype(auto) __next = execution::__try_query(__current, __tag, std::forward<_Envs>(__envs)...);
        if (__current == __next)
          return __current;
        __current = std::forward<_Next>(__next);
      }
    }
  } else {
    return static_cast<_Sch>(std::forward<_Sch>(__sch));
  }
}

// [exec.get.compl.domain]
template <class _CPO, class _Attrs, class... _Envs>
_LIBCPP_HIDE_FROM_ABI auto __completion_domain_type(_Attrs&& __attrs, _Envs&&... __envs);

template <class _CPO = void>
struct get_completion_domain_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Attrs, class... _Envs>
    requires(__completion_tag<_CPO> || same_as<_CPO, void>) && requires {
      typename decltype(execution::__completion_domain_type<_CPO>(
          std::declval<_Attrs>(), std::declval<_Envs>()...))::type;
    }
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) operator()(_Attrs&& __attrs, _Envs&&... __envs) noexcept {
    using _Domain = typename decltype(execution::__completion_domain_type<_CPO>(
        std::forward<_Attrs>(__attrs), std::forward<_Envs>(__envs)...))::type;
    static_assert(noexcept(_Domain()), "get_completion_domain must be noexcept");
    return _Domain();
  }
};

template <class _CPO = void>
inline constexpr get_completion_domain_t<_CPO> get_completion_domain{};

// Only the selected domain's type is used. In particular, neither the
// scheduler query nor the domain query is evaluated.
template <class _CPO, class _Attrs, class... _Envs>
_LIBCPP_HIDE_FROM_ABI auto __completion_domain_type(_Attrs&& __attrs, _Envs&&... __envs) {
  const auto& __tag = execution::get_completion_domain<_CPO>;
  if constexpr (requires { execution::__try_query(__attrs, __tag, std::forward<_Envs>(__envs)...); }) {
    using _Domain = decltype(execution::__try_query(__attrs, __tag, std::forward<_Envs>(__envs)...));
    return type_identity<remove_reference_t<_Domain>>{};
  } else if constexpr (same_as<_CPO, void>) {
    return execution::__completion_domain_type<set_value_t>(
        std::forward<_Attrs>(__attrs), std::forward<_Envs>(__envs)...);
  } else if constexpr (requires {
                         execution::__try_query(
                             execution::get_completion_scheduler<_CPO>(
                                 std::forward<_Attrs>(__attrs), std::forward<_Envs>(__envs)...),
                             execution::get_completion_domain<set_value_t>,
                             std::forward<_Envs>(__envs)...);
                       }) {
    using _Domain = decltype(execution::__try_query(
        execution::get_completion_scheduler<_CPO>(std::forward<_Attrs>(__attrs), std::forward<_Envs>(__envs)...),
        execution::get_completion_domain<set_value_t>,
        std::forward<_Envs>(__envs)...));
    return type_identity<remove_reference_t<_Domain>>{};
  } else if constexpr (sizeof...(_Envs) != 0 && scheduler<_Attrs>) {
    return type_identity<default_domain>{};
  }
}

// [exec.get.scheduler]
struct get_scheduler_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
    requires requires(const _Env& __env, const get_scheduler_t& __tag) {
      execution::get_completion_scheduler<set_value_t>(__env.query(__tag), __hide_scheduler{__env});
    }
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept(
      noexcept(execution::get_completion_scheduler<set_value_t>(__env.query(*this), __hide_scheduler{__env}))) {
    static_assert(noexcept(__env.query(*this)), "get_scheduler must be noexcept");
    // A scheduler obtained by value can answer the completion query with a
    // reference to itself. Materialize that result before the scheduler dies.
    if constexpr (is_reference_v<decltype(__env.query(*this))>) {
      return execution::get_completion_scheduler<set_value_t>(__env.query(*this), __hide_scheduler{__env});
    } else {
      using _Sch =
          decltype(execution::get_completion_scheduler<set_value_t>(__env.query(*this), __hide_scheduler{__env}));
      static_assert(scheduler<remove_cvref_t<_Sch>>, "get_scheduler must return a scheduler");
      return auto(execution::get_completion_scheduler<set_value_t>(__env.query(*this), __hide_scheduler{__env}));
    }
  }
};

inline constexpr get_scheduler_t get_scheduler{};

// [exec.get.domain]
struct get_domain_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept {
    if constexpr (requires { auto(__env.query(*this)); }) {
      using _Domain = decltype(auto(__env.query(*this)));
      static_assert(noexcept(_Domain()), "get_domain must be noexcept");
      return _Domain();
    } else if constexpr (requires {
                           execution::get_completion_domain<set_value_t>(
                               execution::get_scheduler(__env), __hide_scheduler{__env});
                         }) {
      using _Domain = decltype(execution::get_completion_domain<set_value_t>(
          execution::get_scheduler(__env), __hide_scheduler{__env}));
      return _Domain();
    } else {
      return default_domain();
    }
  }
};

inline constexpr get_domain_t get_domain{};

// [exec.get.start.scheduler]
struct get_start_scheduler_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
    requires __can_query<_Env, get_start_scheduler_t>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept {
    static_assert(noexcept(__env.query(*this)), "get_start_scheduler must be noexcept");
    static_assert(scheduler<decltype(__env.query(*this))>, "get_start_scheduler must return a scheduler");
    return __env.query(*this);
  }
};

inline constexpr get_start_scheduler_t get_start_scheduler{};

// [exec.get.delegation.scheduler]
struct get_delegation_scheduler_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
    requires __can_query<_Env, get_delegation_scheduler_t>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept {
    static_assert(noexcept(__env.query(*this)), "get_delegation_scheduler must be noexcept");
    static_assert(scheduler<decltype(__env.query(*this))>, "get_delegation_scheduler must return a scheduler");
    return __env.query(*this);
  }
};

inline constexpr get_delegation_scheduler_t get_delegation_scheduler{};

// [exec.get.await.adapt]
struct get_await_completion_adaptor_t {
  _LIBCPP_HIDE_FROM_ABI static constexpr bool query(forwarding_query_t) noexcept { return true; }

  template <class _Env>
    requires __can_query<_Env, get_await_completion_adaptor_t>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(const _Env& __env) const noexcept {
    static_assert(noexcept(__env.query(*this)), "get_await_completion_adaptor must be noexcept");
    return __env.query(*this);
  }
};

inline constexpr get_await_completion_adaptor_t get_await_completion_adaptor{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_SCHEDULER_QUERIES_H
