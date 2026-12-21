//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.write.env] Completion queries use the child's joined environment.

#include <cassert>
#include <execution>
#include <stop_token>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

struct Domain {};
struct Receiver {
  using receiver_concept = ex::receiver_tag;
  ex::run_loop& loop;
  int& result;
  void set_value() && noexcept { assert(false); }
  void set_stopped() && noexcept {
    ++result;
    loop.finish();
  }
};

int main(int, char**) {
  ex::run_loop first;
  ex::run_loop second;
  auto sch   = first.get_scheduler();
  auto other = second.get_scheduler();
  auto env   = ex::prop{ex::get_scheduler, other};

  auto source  = ex::read_env(std::get_stop_token);
  auto written = ex::write_env(source, ex::env{ex::prop{ex::get_scheduler, sch}, ex::prop{ex::get_domain, Domain{}}});
  auto attrs   = ex::get_env(written);
  assert(ex::get_completion_scheduler<ex::set_value_t>(attrs, env) == sch);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<ex::set_value_t>(attrs, env)), Domain>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<ex::set_error_t>, decltype(attrs), decltype(env)>);

  auto plain       = ex::write_env(ex::schedule(sch), ex::env<>{});
  auto plain_attrs = ex::get_env(plain);
  assert(ex::get_completion_scheduler<ex::set_value_t>(plain_attrs, env) == sch);
  static_assert(
      std::is_same_v<decltype(ex::get_completion_domain<ex::set_value_t>(plain_attrs, env)), ex::default_domain>);
  static_assert(
      !std::is_invocable_v<ex::get_completion_scheduler_t<ex::set_stopped_t>, decltype(plain_attrs), decltype(env)>);
  static_assert(
      !std::is_invocable_v<ex::get_completion_domain_t<ex::set_stopped_t>, decltype(plain_attrs), decltype(env)>);

  std::inplace_stop_source stop;
  auto scheduled = ex::write_env(ex::schedule(sch), ex::prop{std::get_stop_token, stop.get_token()});
  static_assert(ex::sends_stopped<decltype(scheduled)>);
  auto stopped_attrs = ex::get_env(scheduled);
  assert(ex::get_completion_scheduler<ex::set_stopped_t>(stopped_attrs, env) == sch);
  static_assert(
      std::is_same_v<decltype(ex::get_completion_domain<ex::set_stopped_t>(stopped_attrs, env)), ex::default_domain>);
  int result = 0;
  auto op    = ex::connect(std::move(scheduled), Receiver{first, result});
  ex::start(op);
  assert(result == 0);
  stop.request_stop();
  first.run();
  assert(result == 1);
  return 0;
}
