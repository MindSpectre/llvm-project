// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_ON_H
#define _LIBCPP___EXECUTION_ON_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/continues_on.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/product_type.h>
#include <__execution/scheduler.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__execution/starts_on.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/type_identity.h>
#include <__utility/as_const.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/forward_like.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.on]
// The return scheduler can be known without a receiver environment only
// when it is a completion scheduler of the original child.
template <class _Sndr, class... _Envs>
  requires(sizeof...(_Envs) <= 1)
_LIBCPP_HIDE_FROM_ABI constexpr auto __on_transform(_Sndr&& __sndr, const _Envs&... __envs) {
  auto&& [__tag, __data, __child] = std::forward<_Sndr>(__sndr);
  if constexpr (scheduler<remove_cvref_t<decltype(__data)>>) {
    if constexpr (requires { execution::get_start_scheduler(__envs...); }) {
      auto __orig = execution::get_start_scheduler(__envs...);
      return execution::continues_on(
          execution::starts_on(std::forward_like<_Sndr>(__data), std::forward_like<_Sndr>(__child)), std::move(__orig));
    } else {
      return __not_a_sender{};
    }
  } else {
    auto& [__sch, __closure] = __data;
    if constexpr (requires {
                    execution::get_completion_scheduler<set_value_t>(execution::get_env(__child), __envs...);
                    {
                      std::forward_like<_Sndr>(__closure)(
                          execution::continues_on(std::forward_like<_Sndr>(__child), __sch))
                    } -> sender;
                  }) {
      auto __orig = execution::get_completion_scheduler<set_value_t>(execution::get_env(__child), __envs...);
      return execution::continues_on(
          std::forward_like<_Sndr>(__closure)(execution::continues_on(std::forward_like<_Sndr>(__child), __sch)),
          __orig);
    } else {
      return __not_a_sender{};
    }
  }
}

struct on_t {
  template <scheduler _Sch, sender _Sndr>
    requires __movable_value<_Sch> && (!__sender_adaptor_closure<remove_cvref_t<_Sndr>>)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sch&& __sch, _Sndr&& __sndr) {
    return execution::__make_sender(on_t(), std::forward<_Sch>(__sch), std::forward<_Sndr>(__sndr));
  }

  template <sender _Sndr, scheduler _Sch, class _Closure>
    requires __movable_value<_Sch> && __movable_value<_Closure> && __sender_adaptor_closure<remove_cvref_t<_Closure>>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr, _Sch&& __sch, _Closure&& __closure) {
    using _Data = __product_type<decay_t<_Sch>, decay_t<_Closure>>;
    return execution::__make_sender(
        on_t(),
        _Data{{{auto(std::forward<_Sch>(__sch))}, {auto(std::forward<_Closure>(__closure))}}},
        std::forward<_Sndr>(__sndr));
  }

  template <scheduler _Sch, class _Closure>
    requires __sender_adaptor_closure<remove_cvref_t<_Closure>> && (!sender<_Closure>)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sch&& __sch, _Closure&& __closure) noexcept(
      noexcept(execution::__bind_sender<on_t>(std::forward<_Sch>(__sch), std::forward<_Closure>(__closure))))
      -> decltype(execution::__bind_sender<on_t>(std::forward<_Sch>(__sch), std::forward<_Closure>(__closure))) {
    return execution::__bind_sender<on_t>(std::forward<_Sch>(__sch), std::forward<_Closure>(__closure));
  }

  template <sender _Sndr>
    requires same_as<tag_of_t<_Sndr>, on_t> && (__builtin_structured_binding_size(remove_cvref_t<_Sndr>) == 3)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto transform_sender(set_value_t, _Sndr&& __sndr, const auto& __env) {
    return execution::__on_transform(std::forward<_Sndr>(__sndr), __env);
  }
};

inline constexpr on_t on{};

template <class _Data, class _Child>
struct __on_attrs {
  __fwd_env_t<env_of_t<_Child>> __attrs_;

  template <class _Query, class... _Args>
    requires(!__is_specialization_v<remove_cvref_t<_Query>, get_completion_scheduler_t>) &&
            (!__is_specialization_v<remove_cvref_t<_Query>, get_completion_domain_t> ||
             same_as<remove_cvref_t<_Query>, get_completion_domain_t<>>) &&
            __accepts_query<decltype(__attrs_), _Query, _Args...>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Query&& __query, _Args&&... __args) const
      noexcept(noexcept(__attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...))) {
    return __attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...);
  }

  // Use the final continues_on's completion sources without invoking the
  // closure or moving the child to construct a transformed sender.
  template <class... _Envs>
    requires(sizeof...(_Envs) <= 1)
  _LIBCPP_HIDE_FROM_ABI static auto __attrs_for() {
    using _Sender  = __basic_sender<on_t, _Data, _Child>;
    using _Lowered = decltype(execution::__on_transform(std::declval<_Sender>(), std::declval<_Envs>()...));
    // A closure can be callable only as an lvalue. Avoid instantiating
    // that overload if the rvalue transformation already succeeded.
    if constexpr (same_as<_Lowered, __not_a_sender> && sender<_Sender&>) {
      using _Lvalue = decltype(execution::__on_transform(std::declval<_Sender&>(), std::declval<_Envs>()...));
      return type_identity<env_of_t<_Lvalue>>{};
    } else {
      return type_identity<env_of_t<_Lowered>>{};
    }
  }

  template <class... _Envs>
  using __attrs = typename decltype(__attrs_for<_Envs...>())::type;

  template <__completion_tag _Tag, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag> __tag, _Envs&&... __envs) noexcept
      -> decltype(__attrs<_Envs...>::query(__tag, std::forward<_Envs>(__envs)...)) {
    return {};
  }

  template <__completion_tag _Tag, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag> __tag, _Envs&&... __envs) const noexcept
      -> decltype(auto(std::declval<const __attrs<_Envs...>&>().query(__tag, std::forward<_Envs>(__envs)...))) {
    auto __orig = [&] {
      if constexpr (scheduler<_Data>)
        return execution::get_start_scheduler(__envs...);
      else
        return execution::get_completion_scheduler<set_value_t>(__attrs_.__env_, std::as_const(__envs)...);
    }();
    if constexpr (__attrs<_Envs...>::template __sources<_Tag, _Envs...>::__success)
      return __orig;
    else
      return execution::get_completion_scheduler<_Tag>(__orig, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...);
  }
};

template <>
struct __impls_for<on_t> : __default_impls {
  static constexpr auto __get_attrs = []<class _Data, class _Child>(const _Data&, const _Child& __child) noexcept {
    return __on_attrs<_Data, _Child>{{execution::get_env(__child)}};
  };

  // The transformed sender checks the children in their actual environments.
  template <class, class...>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {}

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Lowered = decltype(execution::__on_transform(std::declval<_Sndr>(), std::declval<_Envs>()...));
    if constexpr (sizeof...(_Envs) == 0 && same_as<_Lowered, __not_a_sender>)
      return execution::__signature_error<dependent_sender_error>();
    else
      return execution::get_completion_signatures<_Lowered, _Envs...>();
  }
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_ON_H
