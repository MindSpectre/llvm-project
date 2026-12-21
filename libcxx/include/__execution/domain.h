// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_DOMAIN_H
#define _LIBCPP___EXECUTION_DOMAIN_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/default_domain.h>
#include <__execution/env.h>
#include <__execution/operation_state.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__type_traits/common_type.h>
#include <__type_traits/conditional.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_reference.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.domain.indeterminate]
template <class _Domain, class _Tag, class _Sndr, class _Env, class _Result>
concept __compatible_domain =
    !requires { _Domain().transform_sender(_Tag(), std::declval<_Sndr>(), std::declval<const _Env&>()); } ||
    same_as<decay_t<decltype(_Domain().transform_sender(_Tag(), std::declval<_Sndr>(), std::declval<const _Env&>()))>,
            decay_t<_Result>>;

template <class... _Domains>
struct indeterminate_domain {
  _LIBCPP_HIDE_FROM_ABI indeterminate_domain() = default;
  _LIBCPP_HIDE_FROM_ABI constexpr indeterminate_domain(auto&&) noexcept {}

  template <class _Tag, sender _Sndr, __queryable _Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto)
  transform_sender(_Tag, _Sndr&& __sndr, const _Env& __env) noexcept(
      noexcept(default_domain().transform_sender(_Tag(), std::forward<_Sndr>(__sndr), __env))) {
    using _Result = decltype(default_domain().transform_sender(_Tag(), std::forward<_Sndr>(__sndr), __env));
    static_assert((__compatible_domain<_Domains, _Tag, _Sndr, _Env, _Result> && ...),
                  "indeterminate_domain requires the same decayed sender type as default_domain");
    return default_domain().transform_sender(_Tag(), std::forward<_Sndr>(__sndr), __env);
  }
};

// [exec.snd.transform]
// Only the type of the query result is used. Each completion step queries
// the new sender's attributes, while all start steps use the same environment.
template <auto& _Tag, class _Sndr, class _Env>
_LIBCPP_HIDE_FROM_ABI auto __transform_domain(_Sndr&& __sndr, const _Env& __env) {
  if constexpr (same_as<decltype(_Tag), const start_t&>)
    return execution::get_domain(__env);
  else if constexpr (requires { execution::get_completion_domain<>(execution::get_env(__sndr), __env); })
    return execution::get_completion_domain<>(execution::get_env(__sndr), __env);
  else
    return default_domain();
}

template <auto& _Tag, class _Sndr, class _Env>
struct __transform_recurse {
  // Model the preceding expression's exact value category. A prvalue can
  // initialize a by-value parameter without an additional move.
  static _Sndr __operand() noexcept;

  using _Domain      = decltype(execution::__transform_domain<_Tag>(__operand(), std::declval<const _Env&>()));
  using _Selected    = _If<requires(const _Env& __env) {
    _Domain().transform_sender(_Tag, __operand(), __env);
  }, _Domain, default_domain>;
  using _Transformed = decltype(_Selected().transform_sender(_Tag, __operand(), std::declval<const _Env&>()));

  static constexpr bool __stable = same_as<remove_cvref_t<_Sndr>, remove_cvref_t<_Transformed>>;
  static constexpr bool __done   = __stable && same_as<decltype(_Tag), const start_t&>;
  static constexpr auto& __tag   = _Tag;

  template <class _Input>
  using __next =
      _If<__stable, __transform_recurse<execution::start, _Input, _Env>, __transform_recurse<_Tag, _Input, _Env>>;

  // A prvalue can directly initialize a by-value parameter only within a
  // nested call. Prefer splitting at references or before default_domain,
  // whose transform_sender takes a forwarding reference.
  template <int _Index>
  static constexpr bool __split = [] {
    if constexpr (__done || is_reference_v<_Transformed> || _Index == 7)
      return true;
    else
      return same_as<typename __next<_Transformed>::_Selected, default_domain>;
  }();

  template <int _Index = 0>
  static constexpr bool __nothrow =
      noexcept(_Selected().transform_sender(_Tag, __operand(), std::declval<const _Env&>())) && [] {
        if constexpr (__done)
          return true;
        else if constexpr (__split<_Index>)
          return __next<_Transformed&&>::template __nothrow<>;
        else
          return __next<_Transformed>::template __nothrow<_Index + 1>;
      }();

  // A sender returned by value can borrow from an earlier temporary.
  // Evaluate up to eight calls as one expression, continuing recursively
  // before any of its temporaries are destroyed.
  template <class... _Steps>
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) __call(auto&& __sndr, const _Env& __env) {
    if constexpr (!__split<sizeof...(_Steps)>) {
      return __next<_Transformed>::template __call<_Steps..., __transform_recurse>(
          std::forward<decltype(__sndr)>(__sndr), __env);
    } else {
#  define _LIBCPP_EXEC_TRANSFORM(_Idx, _Arg)                                                                           \
    typename _Steps...[_Idx] ::_Selected().transform_sender(_Steps...[_Idx] ::__tag, _Arg, __env)
#  define _LIBCPP_EXEC_ARG_0 std::forward<decltype(__sndr)>(__sndr)
#  define _LIBCPP_EXEC_ARG_1 _LIBCPP_EXEC_TRANSFORM(0, _LIBCPP_EXEC_ARG_0)
#  define _LIBCPP_EXEC_ARG_2 _LIBCPP_EXEC_TRANSFORM(1, _LIBCPP_EXEC_ARG_1)
#  define _LIBCPP_EXEC_ARG_3 _LIBCPP_EXEC_TRANSFORM(2, _LIBCPP_EXEC_ARG_2)
#  define _LIBCPP_EXEC_ARG_4 _LIBCPP_EXEC_TRANSFORM(3, _LIBCPP_EXEC_ARG_3)
#  define _LIBCPP_EXEC_ARG_5 _LIBCPP_EXEC_TRANSFORM(4, _LIBCPP_EXEC_ARG_4)
#  define _LIBCPP_EXEC_ARG_6 _LIBCPP_EXEC_TRANSFORM(5, _LIBCPP_EXEC_ARG_5)
#  define _LIBCPP_EXEC_ARG_7 _LIBCPP_EXEC_TRANSFORM(6, _LIBCPP_EXEC_ARG_6)
#  define _LIBCPP_EXEC_TRANSFORM_BLOCK(_Idx)                                                                           \
    if constexpr (sizeof...(_Steps) == _Idx) {                                                                         \
      if constexpr (__done)                                                                                            \
        return _Selected().transform_sender(_Tag, _LIBCPP_EXEC_ARG_##_Idx, __env);                                     \
      else                                                                                                             \
        return __next<_Transformed&&>::__call(                                                                         \
            _Selected().transform_sender(_Tag, _LIBCPP_EXEC_ARG_##_Idx, __env), __env);                                \
    }

      _LIBCPP_EXEC_TRANSFORM_BLOCK(0)
      _LIBCPP_EXEC_TRANSFORM_BLOCK(1)
      _LIBCPP_EXEC_TRANSFORM_BLOCK(2)
      _LIBCPP_EXEC_TRANSFORM_BLOCK(3)
      _LIBCPP_EXEC_TRANSFORM_BLOCK(4)
      _LIBCPP_EXEC_TRANSFORM_BLOCK(5)
      _LIBCPP_EXEC_TRANSFORM_BLOCK(6)
      _LIBCPP_EXEC_TRANSFORM_BLOCK(7)

#  undef _LIBCPP_EXEC_TRANSFORM_BLOCK
#  undef _LIBCPP_EXEC_ARG_7
#  undef _LIBCPP_EXEC_ARG_6
#  undef _LIBCPP_EXEC_ARG_5
#  undef _LIBCPP_EXEC_ARG_4
#  undef _LIBCPP_EXEC_ARG_3
#  undef _LIBCPP_EXEC_ARG_2
#  undef _LIBCPP_EXEC_ARG_1
#  undef _LIBCPP_EXEC_ARG_0
#  undef _LIBCPP_EXEC_TRANSFORM
    }
  }
};

template <sender _Sndr, __queryable _Env>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) transform_sender(_Sndr&& __sndr, const _Env& __env) noexcept(
    __transform_recurse<execution::set_value, _Sndr&&, _Env>::template __nothrow<>) {
  return __transform_recurse<execution::set_value, _Sndr&&, _Env>::__call(std::forward<_Sndr>(__sndr), __env);
}

// [exec.snd.apply]
template <class _Tag, class _Sndr, class... _Args>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) __apply_domain(auto& __dom) noexcept {
  if constexpr (requires { __dom.apply_sender(_Tag(), std::declval<_Sndr>(), std::declval<_Args>()...); })
    return (__dom);
  else
    return default_domain();
}

template <class _Domain, class _Tag, sender _Sndr, class... _Args>
  requires requires(_Domain& __dom) {
    execution::__apply_domain<_Tag, _Sndr, _Args...>(__dom).apply_sender(
        _Tag(), std::declval<_Sndr>(), std::declval<_Args>()...);
  }
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto)
apply_sender(_Domain __dom, _Tag, _Sndr&& __sndr, _Args&&... __args) noexcept(
    noexcept(execution::__apply_domain<_Tag, _Sndr, _Args...>(__dom).apply_sender(
        _Tag(), std::forward<_Sndr>(__sndr), std::forward<_Args>(__args)...))) {
  return execution::__apply_domain<_Tag, _Sndr, _Args...>(__dom).apply_sender(
      _Tag(), std::forward<_Sndr>(__sndr), std::forward<_Args>(__args)...);
}

} // namespace execution

template <class... _Domains, class... _Other>
struct common_type<execution::indeterminate_domain<_Domains...>, execution::indeterminate_domain<_Other...>> {
  using type = execution::__unique_types_t<execution::indeterminate_domain, _Domains..., _Other...>;
};

template <class... _Domains, class _Domain>
  requires same_as<_Domain, decay_t<_Domain>>
struct common_type<execution::indeterminate_domain<_Domains...>, _Domain> {
  using type = _If<sizeof...(_Domains) == 0,
                   _Domain,
                   execution::__unique_types_t<execution::indeterminate_domain, _Domains..., _Domain>>;
};

template <class _Domain, class... _Domains>
  requires same_as<_Domain, decay_t<_Domain>>
struct common_type<_Domain, execution::indeterminate_domain<_Domains...>>
    : common_type<execution::indeterminate_domain<_Domains...>, _Domain> {};

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_DOMAIN_H
