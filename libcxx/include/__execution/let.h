// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_LET_H
#define _LIBCPP___EXECUTION_LET_H

#include <__concepts/constructible.h>
#include <__concepts/invocable.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception.h>
#include <__exception/exception_ptr.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/connect.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/product_type.h>
#include <__execution/receiver.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__execution/try_eval.h>
#include <__functional/invoke.h>
#include <__tuple/tuple_element.h>
#include <__type_traits/decay.h>
#include <__type_traits/invoke.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/type_identity.h>
#include <__type_traits/type_list.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/in_place.h>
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

// [exec.let]
template <class _Selected, class _Attrs, class _Env>
_LIBCPP_HIDE_FROM_ABI constexpr auto __let_env(const _Attrs& __attrs, _Env&& __env) {
  if constexpr (requires { execution::get_completion_scheduler<_Selected>(__attrs, std::forward<_Env>(__env)); }) {
    using _Sch = decay_t<decltype(execution::get_completion_scheduler<_Selected>(__attrs, std::forward<_Env>(__env)))>;
    return __sched_env<_Sch>{execution::get_completion_scheduler<_Selected>(__attrs, std::forward<_Env>(__env))};
  } else if constexpr (requires { execution::get_completion_domain<_Selected>(__attrs, std::forward<_Env>(__env)); }) {
    return execution::__make_env(
        execution::get_domain, execution::get_completion_domain<_Selected>(__attrs, std::forward<_Env>(__env)));
  } else {
    return env<>{};
  }
}

template <class _Selected, class _Child, class _Env>
using __let_env_t =
    decltype(execution::__let_env<_Selected>(std::declval<env_of_t<_Child>>(), std::declval<__fwd_env_t<_Env>>()));

template <class _Rcvr, class _Extra>
struct __let_receiver {
  using receiver_concept = receiver_tag;
  _Rcvr& __rcvr_;
  const _Extra& __extra_;

  _LIBCPP_HIDE_FROM_ABI constexpr auto get_env() const noexcept
      -> __join_env<const _Extra&, __fwd_env_t<env_of_t<_Rcvr>>> {
    return {__extra_, {execution::get_env(__rcvr_)}};
  }

  template <class... _Args>
  _LIBCPP_HIDE_FROM_ABI constexpr void set_value(_Args&&... __args) && noexcept {
    execution::set_value(std::move(__rcvr_), std::forward<_Args>(__args)...);
  }

  template <class _Error>
  _LIBCPP_HIDE_FROM_ABI constexpr void set_error(_Error&& __err) && noexcept {
    execution::set_error(std::move(__rcvr_), std::forward<_Error>(__err));
  }

  _LIBCPP_HIDE_FROM_ABI constexpr void set_stopped() && noexcept { execution::set_stopped(std::move(__rcvr_)); }
};

// The receiver itself is unknown when computing signatures. Model its
// environment and the non-throwing reference members of the inner receiver.
template <class _Env>
struct __let_probe {
  using receiver_concept = receiver_tag;
  _Env get_env() const noexcept;
  void set_value(auto&&...) && noexcept;
  void set_error(auto&&) && noexcept;
  void set_stopped() && noexcept;
};

template <class _Fn, class... _Args>
using __let_result = invoke_result_t<_Fn, decay_t<_Args>&...>;

template <class _Fn, class _Rcvr, class... _Args>
concept __let_nothrow =
    is_nothrow_constructible_v<__decayed_tuple<_Args...>, _Args...> &&
    is_nothrow_invocable_v<_Fn, decay_t<_Args>&...> && sender_in<__let_result<_Fn, _Args...>, env_of_t<_Rcvr>> &&
    requires {
      { execution::connect(std::declval<__let_result<_Fn, _Args...>>(), std::declval<_Rcvr>()) } noexcept;
    };

template <class _Selected, class _Child, class _Fn, class... _Envs>
struct __let_map {
  template <class _Env>
  using __inner_env = __join_env<const __let_env_t<_Selected, _Child, _Env>&, __fwd_env_t<_Env>>;

  // In addition to computing signatures, track where each completion can
  // run. A completion runs on a channel of the first child or on an agent
  // determined by the sender returned by the continuation.
  template <class _Which, class _Source, class _Tag, class... _Args>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __emit(_Tag (*)(_Args...)) {
    if constexpr (same_as<_Which, void>)
      return completion_signatures<_Tag(_Args...)>{};
    else if constexpr (same_as<_Which, _Tag>)
      return completion_signatures<set_value_t(_Source)>{};
    else
      return completion_signatures<>{};
  }

  template <class _Which, class _Tag, class... _Args>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __map(_Tag (*__sig)(_Args...)) {
    if constexpr (!same_as<_Tag, _Selected>) {
      return __emit<_Which, _Tag>(__sig);
    } else if constexpr (!(constructible_from<decay_t<_Args>, _Args> && ...) || !requires {
                           { std::invoke(std::declval<_Fn>(), std::declval<decay_t<_Args>&>()...) } -> sender;
                         }) {
      return execution::__signature_error<exception>();
    } else {
      using _Inner = __let_result<_Fn, _Args...>;
      auto __inner = execution::__map_signatures(
          execution::get_completion_signatures<_Inner, __inner_env<_Envs>...>(),
          []<class _Out, class... _Ts>(_Out (*__result_sig)(_Ts...)) {
            if constexpr (same_as<_Which, _Out> && __completes_inline<_Inner, _Out, __inner_env<_Envs>...>)
              return __emit<_Which, _Selected>(__result_sig);
            else
              return __emit<_Which, type_identity<_Inner>>(__result_sig);
          });
      using _Env = __inner_env<tuple_element_t<0, __product_type<_Envs..., env<>>>>;
      if constexpr (__let_nothrow<_Fn, __let_probe<_Env>, _Args...>)
        return __inner;
      else
        return execution::__concat_signatures(
            __inner, __emit<_Which, _Selected>(static_cast<set_error_t (*)(exception_ptr)>(nullptr)));
    }
  }

  template <class _Which>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __signatures() {
    return execution::__map_signatures(execution::get_completion_signatures<_Child, __fwd_env_t<_Envs>...>(),
                                       [](auto __sig) { return __map<_Which>(__sig); });
  }
};

template <class _Selected, class _Child, class _Fn>
struct __let_attrs {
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

  template <class... _Envs>
  using __mapping = __let_map<_Selected, _Child&&, _Fn, _Envs...>;

  template <__completion_tag _Tag, class... _Envs>
    requires(sizeof...(_Envs) <= 1)
  using __sources =
      __gather_signatures<set_value_t,
                          decltype(__mapping<_Envs...>::template __signatures<_Tag>()),
                          type_identity_t,
                          __type_list>;

  template <class _Tag, class... _Envs>
  static constexpr bool __is_inline =
      execution::__all_inline<_Child, __fwd_env_t<_Envs>...>(__sources<_Tag, _Envs...>());

  // The first child's attributes are available now. The returned sender
  // does not exist until the continuation runs, so only its domain is known.
  // Multiple channels of the first child can share a known scheduler,
  // e.g. when stopped_as_error maps cancellation to an existing error.
  template <__completion_tag _First, __completion_tag... _Rest>
    requires(
        sizeof...(_Rest) == 0 || requires { requires __signature_query<_Child>::__fixed_agent; } ||
        requires { requires remove_cvref_t<env_of_t<_Child>>::__same_scheduler; })
  static _First __source(__type_list<_First, _Rest...>);

  template <class _Tag, class... _Envs, class _Source = decltype(__source(__sources<_Tag, _Envs...>()))>
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept
      -> decltype(execution::get_completion_scheduler<_Source>(
          __attrs_.__env_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...)) {
    return execution::get_completion_scheduler<_Source>(
        __attrs_.__env_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...);
  }

  template <class _Tag, class... _Envs, __completion_tag _Source>
  static auto __domain(_Source) -> decltype(execution::__compl_domain<_Source>(
      std::declval<const _Child&>(), std::declval<__fwd_env_t<_Envs>>()...));

  template <class _Tag, class... _Envs, class _Inner>
  static auto __domain(type_identity<_Inner>) -> decltype(execution::__compl_domain<_Tag>(
      std::declval<_Inner>(), std::declval<typename __mapping<_Envs...>::template __inner_env<_Envs>>()...));

  template <class _Tag, class... _Envs, class... _Sources>
    requires(sizeof...(_Sources) != 0)
  static auto __domains(__type_list<_Sources...>)
      -> decltype(execution::__common_domain(__domain<_Tag, _Envs...>(_Sources())...));

  template <class _Tag, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag>, _Envs&&...) noexcept
      -> decltype(__domains<_Tag, _Envs...>(__sources<_Tag, _Envs...>())) {
    return {};
  }
};

template <class _Selected, class _Child, class _Fn, class _Rcvr>
struct __let_operation {
  using _Env    = env_of_t<_Rcvr>;
  using _Extra  = __let_env_t<_Selected, _Child, _Env>;
  using _Output = __let_receiver<_Rcvr, _Extra>;

  template <class... _Ts>
  using __variant = __unique_types_t<variant, monostate, _Ts...>;

  template <class... _Args>
  using __op = connect_result_t<__let_result<_Fn, _Args...>, _Output>;

  template <class... _Sigs>
  static auto __operations(completion_signatures<_Sigs...>)
      -> __variant<typename __signature_traits<_Sigs>::template __apply<__op>...>;

  template <class _Sndr>
  using __selected =
      typename __gather_signatures_impl<_Selected, completion_signatures_of_t<_Sndr, __fwd_env_t<_Env>>>::type;
  template <class _Sndr>
  using __ops = decltype(__operations(__selected<_Sndr>()));

  struct __base {
    _Rcvr __rcvr_;
    _Fn __fn_;
    _Extra __extra_;
    typename __selected<_Child>::template __apply<__decayed_tuple, __variant> __args_;

    template <class _Func>
    _LIBCPP_HIDE_FROM_ABI constexpr __base(const _Child& __child, _Func&& __fn, _Rcvr&& __rcvr)
        : __rcvr_(std::move(__rcvr)),
          __fn_(std::forward<_Func>(__fn)),
          __extra_(execution::__let_env<_Selected>(
              execution::get_env(__child), __fwd_env_t<_Env>{execution::get_env(__rcvr_)})) {}

    // Computing the first operation's type may instantiate its receiver's
    // completion functions. Keep them independent of that type, using a
    // callback to switch the storage to the second operation.
    using __activate = __ops<_Child>& (*)(__base&) noexcept;

    template <class _Tag, class... _Args>
    _LIBCPP_HIDE_FROM_ABI constexpr void __complete(__activate __replace, _Tag, _Args&&... __args) noexcept {
      if constexpr (same_as<_Tag, _Selected>) {
        execution::__try_eval(__rcvr_, [&]() noexcept(__let_nothrow<_Fn, _Output, _Args...>) {
          // The arguments may refer into the first operation. Save them
          // before reusing its storage and keep them until the second
          // operation has been destroyed.
          auto& __tuple  = __args_.template emplace<__decayed_tuple<_Args...>>(std::forward<_Args>(__args)...);
          auto& __ops    = __replace(*this);
          auto&& __next  = std::apply(std::move(__fn_), __tuple);
          auto& __second = __ops.template emplace<__op<_Args...>>(__emplace_from{[&] {
            return execution::connect(std::forward<decltype(__next)>(__next), _Output{__rcvr_, __extra_});
          }});
          execution::start(__second);
        });
      } else {
        _Tag()(std::move(__rcvr_), std::forward<_Args>(__args)...);
      }
    }
  };

  struct __input_receiver {
    using receiver_concept = receiver_tag;
    __base& __op_;
    typename __base::__activate __replace_;

    _LIBCPP_HIDE_FROM_ABI constexpr auto get_env() const noexcept -> __fwd_env_t<_Env> {
      return {execution::get_env(__op_.__rcvr_)};
    }

    template <class... _Args>
    _LIBCPP_HIDE_FROM_ABI constexpr void set_value(_Args&&... __args) && noexcept {
      __op_.__complete(__replace_, set_value_t(), std::forward<_Args>(__args)...);
    }

    template <class _Error>
    _LIBCPP_HIDE_FROM_ABI constexpr void set_error(_Error&& __err) && noexcept {
      __op_.__complete(__replace_, set_error_t(), std::forward<_Error>(__err));
    }

    _LIBCPP_HIDE_FROM_ABI constexpr void set_stopped() && noexcept { __op_.__complete(__replace_, set_stopped_t()); }
  };

  struct __state : __base {
    using operation_state_concept = operation_state_tag;
    using _First                  = connect_result_t<_Child, __input_receiver>;
    variant<_First, __ops<_Child>> __ops_;

    __state(__state&&) = delete;

    _LIBCPP_HIDE_FROM_ABI static constexpr auto& __replace(__base& __op) noexcept {
      return static_cast<__state&>(__op).__ops_.template emplace<1>();
    }

    template <class _Func>
    _LIBCPP_HIDE_FROM_ABI constexpr __state(_Child __child, _Func&& __fn, _Rcvr&& __rcvr)
        : __base(__child, std::forward<_Func>(__fn), std::move(__rcvr)),
          __ops_(in_place_index<0>, __emplace_from{[&] {
                   return execution::connect(std::forward<_Child>(__child), __input_receiver{*this, &__replace});
                 }}) {}

    _LIBCPP_HIDE_FROM_ABI constexpr void start() & noexcept { execution::start(std::get<0>(__ops_)); }
  };
};

template <class _Selected>
struct __let_impls : __default_impls {
  static constexpr auto __get_attrs = []<class _Fn, class _Child>(const _Fn&, const _Child& __child) noexcept {
    return __let_attrs<_Selected, _Child, _Fn>{{execution::get_env(__child)}};
  };

  template <class _Sndr, class _Rcvr>
  using __operation = __let_operation<_Selected, __child_type<_Sndr>, remove_cvref_t<__data_type<_Sndr>>, _Rcvr>;

  static constexpr auto __connect = []<class _Sndr, class _Rcvr>(_Sndr&& __sndr, _Rcvr&& __rcvr) ->
      typename __operation<_Sndr, _Rcvr>::__state
    requires constructible_from<remove_cvref_t<__data_type<_Sndr>>, __data_type<_Sndr>> && requires {
      typename __operation<_Sndr, _Rcvr>::template __ops<__child_type<_Sndr>>;
      typename connect_result_t<__child_type<_Sndr>, typename __operation<_Sndr, _Rcvr>::__input_receiver>;
    }
  {
    return {std::forward<_Sndr>(__sndr).template get<2>(),
            std::forward<_Sndr>(__sndr).template get<1>(),
            std::move(__rcvr)};
  };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Map = __let_map<_Selected, __child_type<_Sndr>, remove_cvref_t<__data_type<_Sndr>>, _Envs...>;
    return _Map::template __signatures<void>();
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

template <class _Tag, class _Selected>
struct __let_adaptor {
  template <sender _Sndr, __movable_value _Fn>
    requires(!same_as<_Selected, set_stopped_t>) || invocable<decay_t<_Fn>>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr, _Fn&& __fn) {
    return execution::__make_sender(_Tag(), std::forward<_Fn>(__fn), std::forward<_Sndr>(__sndr));
  }

  template <class _Fn>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  operator()(_Fn&& __fn) noexcept(noexcept(execution::__bind_sender<_Tag>(std::forward<_Fn>(__fn))))
      -> decltype(execution::__bind_sender<_Tag>(std::forward<_Fn>(__fn))) {
    return execution::__bind_sender<_Tag>(std::forward<_Fn>(__fn));
  }
};

struct let_value_t : __let_adaptor<let_value_t, set_value_t> {};
struct let_error_t : __let_adaptor<let_error_t, set_error_t> {};
struct let_stopped_t : __let_adaptor<let_stopped_t, set_stopped_t> {};

template <>
struct __impls_for<let_value_t> : __let_impls<set_value_t> {};
template <>
struct __impls_for<let_error_t> : __let_impls<set_error_t> {};
template <>
struct __impls_for<let_stopped_t> : __let_impls<set_stopped_t> {};

inline constexpr let_value_t let_value{};
inline constexpr let_error_t let_error{};
inline constexpr let_stopped_t let_stopped{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_LET_H
