// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_CONTINUES_ON_H
#define _LIBCPP___EXECUTION_CONTINUES_ON_H

#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception.h>
#include <__exception/exception_ptr.h>
#include <__exception/operations.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/connect.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/receiver.h>
#include <__execution/schedule_from.h>
#include <__execution/scheduler.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_constructible.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/remove_cvref.h>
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

// [exec.continues.on]
// The same decayed signatures describe the stored tuples and the completions
// replayed when the schedule operation succeeds.
template <class... _Sigs>
_LIBCPP_HIDE_FROM_ABI consteval auto __continues_on_results(completion_signatures<_Sigs...> __sigs) {
  return execution::__map_signatures(__sigs, []<class _Tag, class... _Args>(_Tag (*)(_Args...)) {
    if constexpr (!(is_constructible_v<decay_t<_Args>, _Args> && ...))
      return execution::__signature_error<exception>();
    else if constexpr ((is_nothrow_constructible_v<decay_t<_Args>, _Args> && ...))
      return completion_signatures<_Tag(decay_t<_Args>...)>{};
    else
      return completion_signatures<_Tag(decay_t<_Args>...), set_error_t(exception_ptr)>{};
  });
}

template <class _Sch, class _Child>
struct __continues_on_attrs {
  _Sch __sch_;
  __fwd_env_t<env_of_t<_Child>> __attrs_;

  template <class _Query, class... _Args>
    requires(!__is_specialization_v<remove_cvref_t<_Query>, get_completion_scheduler_t>) &&
            (!__is_specialization_v<remove_cvref_t<_Query>, get_completion_domain_t>) &&
            __accepts_query<decltype(__attrs_), _Query, _Args...>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Query&& __query, _Args&&... __args) const
      noexcept(noexcept(__attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...))) {
    return __attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...);
  }

  static constexpr bool __same_scheduler =
      requires { requires same_as<typename _Sch::__all_completions_on_self, _Sch>; };

  // The query CPOs retry without an environment. Missing signatures must
  // not be mistaken for an empty set of completions. The schedule sender
  // only needs to be inspected if it can add a distinct completion agent.
  template <class _Tag, class... _Envs>
    requires(sizeof...(_Envs) <= 1) && sender_in<_Child&&, __fwd_env_t<_Envs>...> &&
            (same_as<_Tag, set_value_t> || __same_scheduler ||
             sender_in<schedule_result_t<_Sch&>, __fwd_env_t<_Envs>...>)
  struct __sources {
    using _Results =
        decltype(execution::__continues_on_results(completion_signatures_of_t<_Child&&, __fwd_env_t<_Envs>...>{}));
    static constexpr bool __success = _Results::__count_of(_Tag()) != 0;
    static constexpr bool __failure = [] {
      if constexpr (same_as<_Tag, set_value_t> || !sender_in<schedule_result_t<_Sch&>, __fwd_env_t<_Envs>...>)
        return false;
      else
        return completion_signatures_of_t<schedule_result_t<_Sch&>, __fwd_env_t<_Envs>...>::__count_of(_Tag()) != 0;
    }();
  };

  template <__completion_tag _Tag, class... _Envs, class _Sources = __sources<_Tag, _Envs...>>
    requires(_Sources::__success && (!_Sources::__failure || __same_scheduler))
  _LIBCPP_HIDE_FROM_ABI constexpr _Sch query(get_completion_scheduler_t<_Tag>, _Envs&&...) const noexcept {
    return __sch_;
  }

  template <__completion_tag _Tag, class... _Envs, class _Sources = __sources<_Tag, _Envs...>>
    requires(!_Sources::__success && _Sources::__failure)
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept
      -> decltype(execution::get_completion_scheduler<_Tag>(
          __sch_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...)) {
    return execution::get_completion_scheduler<_Tag>(__sch_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...);
  }

  template <class _Tag, class... _Envs>
  using __domain = decltype(execution::get_completion_domain<_Tag>(
      std::declval<const _Sch&>(), std::declval<__fwd_env_t<_Envs>>()...));

  template <class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<>, _Envs&&...) noexcept
      -> __domain<void, _Envs...> {
    return {};
  }

  template <__completion_tag _Tag, class... _Envs, class _Sources = __sources<_Tag, _Envs...>>
    requires((_Sources::__success || _Sources::__failure) &&
             (!_Sources::__success || requires { typename __domain<set_value_t, _Envs...>; }) &&
             (!_Sources::__failure || requires { typename __domain<_Tag, _Envs...>; }))
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag>, _Envs&&...) noexcept {
    if constexpr (_Sources::__success && _Sources::__failure)
      return execution::__common_domain(__domain<set_value_t, _Envs...>(), __domain<_Tag, _Envs...>());
    else if constexpr (_Sources::__success)
      return __domain<set_value_t, _Envs...>();
    else
      return __domain<_Tag, _Envs...>();
  }
};

template <class _Tag, class... _Args>
auto __continues_on_tuple(_Tag (*)(_Args...)) -> __decayed_tuple<_Tag, _Args...>;

template <class... _Sigs>
auto __continues_on_variant(completion_signatures<_Sigs...>)
    -> __unique_types_t<variant, monostate, decltype(execution::__continues_on_tuple(static_cast<_Sigs*>(nullptr)))...>;

// The scheduler may instantiate these completion functions while computing
// its operation type. Keep the result and receiver independent of that type.
template <class _Rcvr, class _Variant>
struct __continues_on_receiver {
  using receiver_concept = receiver_tag;
  _Rcvr& __rcvr_;
  _Variant& __result_;

  _LIBCPP_HIDE_FROM_ABI constexpr auto get_env() const noexcept -> __fwd_env_t<env_of_t<_Rcvr>> {
    return {execution::get_env(__rcvr_)};
  }

  _LIBCPP_HIDE_FROM_ABI constexpr void set_value() && noexcept {
    std::visit(
        [this]<class _Tuple>(_Tuple& __result) noexcept {
          if constexpr (!same_as<_Tuple, monostate>) {
            auto& [__tag, ... __args] = __result;
            __tag(std::move(__rcvr_), std::move(__args)...);
          }
        },
        __result_);
  }

  template <class _Error>
  _LIBCPP_HIDE_FROM_ABI constexpr void set_error(_Error&& __err) && noexcept {
    execution::set_error(std::move(__rcvr_), std::forward<_Error>(__err));
  }

  _LIBCPP_HIDE_FROM_ABI constexpr void set_stopped() && noexcept { execution::set_stopped(std::move(__rcvr_)); }
};

template <class _Sch, class _Rcvr, class _Variant>
struct __continues_on_state {
  using _Receiver = __continues_on_receiver<_Rcvr, _Variant>;
  _Variant __result_;
  connect_result_t<schedule_result_t<_Sch&>, _Receiver> __op_;

  __continues_on_state(__continues_on_state&&) = delete;

  _LIBCPP_HIDE_FROM_ABI constexpr __continues_on_state(_Sch __sch, _Rcvr& __rcvr) noexcept(
      noexcept(execution::connect(execution::schedule(__sch), _Receiver{__rcvr, __result_})))
      : __result_(), __op_(execution::connect(execution::schedule(__sch), _Receiver{__rcvr, __result_})) {}
};

struct continues_on_t;

// The signature query is shared by all cvref qualifications of the sender.
// Before attributing the dependency to the loop alone, check that the input's
// signatures are independent of the receiver in every supported category.
template <class _Sch, class _Child>
  requires __continues_on_attrs<_Sch, _Child>::__same_scheduler &&
           requires { typename __signature_query<schedule_result_t<_Sch&>>::__stoppable_env; } && sender_in<_Child&&> &&
           (!sender<_Child&> || sender_in<_Child&>) && (!sender<const _Child&> || sender_in<const _Child&>) &&
           (!sender<const _Child &&> || sender_in<const _Child &&>)
struct __signature_query<__basic_sender<continues_on_t, _Sch, _Child>> : __signature_query<schedule_result_t<_Sch&>> {};

template <>
struct __impls_for<continues_on_t> : __default_impls {
  static constexpr auto __get_attrs = []<class _Sch, class _Child>(const _Sch& __sch, const _Child& __child) noexcept {
    return __continues_on_attrs<_Sch, _Child>{__sch, {execution::get_env(__child)}};
  };

  template <class _Sndr, class _Rcvr>
  using __state =
      __continues_on_state< decay_t<__data_type<_Sndr>>,
                            _Rcvr,
                            decltype(execution::__continues_on_variant(execution::__continues_on_results(
                                completion_signatures_of_t<__child_type<_Sndr>, __fwd_env_t<env_of_t<_Rcvr>>>{})))>;

  static constexpr auto __get_state =
      []<class _Sndr, class _Rcvr>(_Sndr&& __sndr, _Rcvr& __rcvr) noexcept(noexcept(__state<_Sndr, _Rcvr>(
          __sndr.template get<1>(), __rcvr))) -> __state<_Sndr, _Rcvr> { return {__sndr.template get<1>(), __rcvr}; };

  static constexpr auto __complete =
      []<class _Tag, class... _Args>(auto, auto& __state, auto&, _Tag, _Args&&... __args) noexcept {
        using _Result = __decayed_tuple<_Tag, _Args...>;
#  if _LIBCPP_HAS_EXCEPTIONS
        try {
#  endif
          __state.__result_.template emplace<_Result>(_Tag(), std::forward<_Args>(__args)...);
#  if _LIBCPP_HAS_EXCEPTIONS
        } catch (...) {
          if constexpr (!(is_nothrow_constructible_v<decay_t<_Args>, _Args> && ...))
            __state.__result_.template emplace<tuple<set_error_t, exception_ptr>>(
                execution::set_error, std::current_exception());
        }
#  endif
        execution::start(__state.__op_);
      };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Sch     = decay_t<__data_type<_Sndr>>;
    auto __sched   = execution::get_completion_signatures<schedule_result_t<_Sch&>, __fwd_env_t<_Envs>...>();
    auto __results = execution::__continues_on_results(
        execution::get_completion_signatures<__child_type<_Sndr>, __fwd_env_t<_Envs>...>());
    auto __failures = execution::__map_signatures(__sched, []<class _Tag, class... _Args>(_Tag (*)(_Args...)) {
      if constexpr (same_as<_Tag, set_value_t>)
        return completion_signatures<>{};
      else
        return completion_signatures<_Tag(_Args...)>{};
    });
    return execution::__concat_signatures(__results, __failures);
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

struct continues_on_t {
  template <sender _Sndr, scheduler _Sch>
    requires __movable_value<_Sch>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr, _Sch&& __sch) {
    return execution::__make_sender(
        continues_on_t(), std::forward<_Sch>(__sch), execution::schedule_from(std::forward<_Sndr>(__sndr)));
  }

  template <scheduler _Sch>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  operator()(_Sch&& __sch) noexcept(noexcept(execution::__bind_sender<continues_on_t>(std::forward<_Sch>(__sch))))
      -> decltype(execution::__bind_sender<continues_on_t>(std::forward<_Sch>(__sch))) {
    return execution::__bind_sender<continues_on_t>(std::forward<_Sch>(__sch));
  }
};

inline constexpr continues_on_t continues_on{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_CONTINUES_ON_H
