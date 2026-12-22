// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifdef _LIBCPP_ENABLE_EXPERIMENTAL
export namespace std {
  // [execpol.type], execution policy type trait
  using std::is_execution_policy;
  using std::is_execution_policy_v;
} // namespace std

export namespace std::execution {
  // [execpol.seq], sequenced execution policy
  using std::execution::sequenced_policy;

  // [execpol.par], parallel execution policy
  using std::execution::parallel_policy;

  // [execpol.parunseq], parallel and unsequenced execution policy
  using std::execution::parallel_unsequenced_policy;

  // [execpol.unseq], unsequenced execution policy
  using std::execution::unsequenced_policy;

  // [execpol.objects], execution policy objects
  using std::execution::par;
  using std::execution::par_unseq;
  using std::execution::seq;
  using std::execution::unseq;
} // namespace std::execution
#endif // _LIBCPP_ENABLE_EXPERIMENTAL

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION
export namespace std {
  // [exec.queries], queries
  using std::forwarding_query;
  using std::forwarding_query_t;
  using std::get_allocator;
  using std::get_allocator_t;
  using std::get_scheduler_allocator;
  using std::get_scheduler_allocator_t;
#  if _LIBCPP_HAS_THREADS
  using std::get_stop_token;
  using std::get_stop_token_t;
  using std::stop_token_of_t;
#  endif
} // namespace std

export namespace std::execution {
  // [exec.queries], queries
  using std::execution::forward_progress_guarantee;
  using std::execution::get_await_completion_adaptor;
  using std::execution::get_await_completion_adaptor_t;
  using std::execution::get_completion_domain;
  using std::execution::get_completion_domain_t;
  using std::execution::get_completion_scheduler;
  using std::execution::get_completion_scheduler_t;
  using std::execution::get_delegation_scheduler;
  using std::execution::get_delegation_scheduler_t;
  using std::execution::get_domain;
  using std::execution::get_domain_t;
  using std::execution::get_forward_progress_guarantee;
  using std::execution::get_forward_progress_guarantee_t;
  using std::execution::get_scheduler;
  using std::execution::get_scheduler_t;
  using std::execution::get_start_scheduler;
  using std::execution::get_start_scheduler_t;

  // [exec.get.env], environment query
  using std::execution::env_of_t;
  using std::execution::get_env;
  using std::execution::get_env_t;

  // [exec.domain.indeterminate], execution domains
  using std::execution::indeterminate_domain;

  // [exec.domain.default], execution domains
  using std::execution::default_domain;

  // [exec.sched], schedulers
  using std::execution::scheduler;
  using std::execution::scheduler_tag;

  // [exec.recv], receivers
  using std::execution::inlinable_receiver;
  using std::execution::receiver;
  using std::execution::receiver_tag;
  using std::execution::set_error;
  using std::execution::set_error_t;
  using std::execution::set_stopped;
  using std::execution::set_stopped_t;
  using std::execution::set_value;
  using std::execution::set_value_t;

  // [exec.opstate], operation states
  using std::execution::operation_state;
  using std::execution::operation_state_tag;
  using std::execution::start;
  using std::execution::start_t;

  // [exec.snd], senders
  using std::execution::dependent_sender;
  using std::execution::enable_sender;
  using std::execution::error_types_of_t;
  using std::execution::sender;
  using std::execution::sender_in;
  using std::execution::sender_tag;
  using std::execution::sends_stopped;
  using std::execution::tag_of_t;
  using std::execution::value_types_of_t;

  // [exec.snd.transform], sender transformations
  using std::execution::transform_sender;

  // [exec.snd.apply], sender algorithm application
  using std::execution::apply_sender;

  // [exec.getcomplsigs], get completion signatures
  using std::execution::completion_signatures_of_t;
  using std::execution::get_completion_signatures;

  // [exec.connect], the connect sender algorithm
  using std::execution::connect;
  using std::execution::connect_result_t;
  using std::execution::connect_t;

  // [exec.factories], sender factories
  using std::execution::just;
  using std::execution::just_error;
  using std::execution::just_error_t;
  using std::execution::just_stopped;
  using std::execution::just_stopped_t;
  using std::execution::just_t;
  using std::execution::read_env;
  using std::execution::schedule;
  using std::execution::schedule_result_t;
  using std::execution::schedule_t;

  // [exec.adapt], sender adaptors
  using std::execution::bulk;
  using std::execution::bulk_chunked;
  using std::execution::bulk_chunked_t;
  using std::execution::bulk_t;
  using std::execution::bulk_unchunked;
  using std::execution::bulk_unchunked_t;
  using std::execution::continues_on;
  using std::execution::continues_on_t;
  using std::execution::into_variant;
  using std::execution::into_variant_t;
  using std::execution::let_error;
  using std::execution::let_error_t;
  using std::execution::let_stopped;
  using std::execution::let_stopped_t;
  using std::execution::let_value;
  using std::execution::let_value_t;
  using std::execution::on;
  using std::execution::on_t;
  using std::execution::schedule_from;
  using std::execution::schedule_from_t;
  using std::execution::sender_adaptor_closure;
  using std::execution::starts_on;
  using std::execution::starts_on_t;
  using std::execution::stopped_as_error;
  using std::execution::stopped_as_error_t;
  using std::execution::stopped_as_optional;
  using std::execution::stopped_as_optional_t;
  using std::execution::then;
  using std::execution::then_t;
  using std::execution::upon_error;
  using std::execution::upon_error_t;
  using std::execution::upon_stopped;
  using std::execution::upon_stopped_t;
#  if _LIBCPP_HAS_THREADS
  using std::execution::unstoppable;
  using std::execution::when_all;
  using std::execution::when_all_t;
  using std::execution::when_all_with_variant;
  using std::execution::when_all_with_variant_t;
#  endif
  using std::execution::write_env;

  // [exec.cmplsig], completion signatures
  using std::execution::completion_signatures;
  using std::execution::dependent_sender_error;

  // [exec.scope.concepts], execution scope concepts
  using std::execution::scope_association;
  using std::execution::scope_token;

  // [exec.prop], properties
  using std::execution::prop;

  // [exec.env], environments
  using std::execution::env;

#  if _LIBCPP_HAS_THREADS
  // [exec.run.loop], run loop
  using std::execution::run_loop;
#  endif

  // [exec.as.awaitable], coroutine utility as_awaitable
  using std::execution::as_awaitable;
  using std::execution::as_awaitable_t;

  // [exec.with.awaitable.senders], coroutine utility with_awaitable_senders
  using std::execution::with_awaitable_senders;
} // namespace std::execution

#  if _LIBCPP_HAS_THREADS
export namespace std::this_thread {
  // [exec.consumers], consumers
  using std::this_thread::sync_wait;
  using std::this_thread::sync_wait_t;
  using std::this_thread::sync_wait_with_variant;
  using std::this_thread::sync_wait_with_variant_t;
} // namespace std::this_thread
#  endif
#endif
