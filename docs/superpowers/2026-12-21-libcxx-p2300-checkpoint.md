# libc++ P2300 step 1 review

This [draft](specs/2026-12-21-libcxx-p2300-design.md) covers stop tokens and
execution vocabulary through step 1. Measurements compare `dc87db740c78` with
`7d78ec6916e7` on Linux x86-64, Release, libc++ ABI v1, pthreads, hardening off.
The new declarations require C++26 and the experimental library switch.
Stop tokens and cancellation queries additionally require threads.

## What works

- `<stop_token>` adds the stoppable and unstoppable concepts, callback selection
  for existing and new tokens, `never_stop_token` and the in-place family.
  The in-place source owns the state. Its tokens and registrations borrow it.
  Tests cover synchronous late registration, self-destruction, concurrent
  deregistration and repeated requests.
- The callback lifetime fix also affects C++20 shared stop states. A requester
  now holds the list lock from publication of completion through notification.
  A waiting destructor reacquires the lock after the wait. This closes a window
  where the callback could be destroyed before notification. User code still
  runs outside the lock.
- `<execution>` adds the three completion functions, `completion_signatures`,
  internal signature matching and gathering, `operation_state` and `start`.
  `prop`, `env`, `get_env` and the general queries support first-match lookup,
  reference returns, forwarding, scheduler allocator fallback to `get_allocator`
  and a default `never_stop_token`. The scheduler allocator follows
  [P4453R1](https://isocpp.org/files/papers/P4453R1.html).
- Sender-dependent signatures, receiver and sender concepts, connecting,
  schedulers, algorithms and waits remain outside this checkpoint. No PSTL,
  feature-test macro, paper status or stable ABI list changes were made.

## Verification

| Check | Result |
| --- | --- |
| Clang 22.1.8, experimental C++26 | 394 passed, 13 unsupported, 0 failed across both thread and execution suites, the two header version tests, `std.pass.cpp` and the module map check |
| Focused stop-token, execution and version tests | 34 passed and 14 gated in each of experimental C++20, experimental C++23 and nonexperimental C++26 |
| Installed headers and modules | Clang compiled `import std` clients using the new names. Clang and GCC 16.2.1 confirmed the names were hidden in experimental C++23 and ordinary C++26 |
| Configuration probes | Both compilers syntax-checked all 10 new positive tests with exceptions disabled and the six execution tests with a no-threads configuration header |
| GCC with libc++ | All seven new runtime tests passed. The four negative sources triggered all 19 expected mandate assertions |
| Callback lifetime | ASan passed the in-place tests and shared callback destruction. TSan with instrumented libc++ passed both callback tests and 2,500 rounds racing two registrations with two stop requests |

Instrumenting only the client initially produced TSan reports around an
uninstrumented barrier. They disappeared with an instrumented barrier, a POSIX
barrier or a fully instrumented library. No suppressions were used. Clang 20
failed on the same visibility pragma in both header sets.

## ABI observations

Both compilers gave these sizes and alignments in bytes. `F` is an empty
callable, `I` is a property with an empty query tag and an `int` value, and
`P`, `E` and `S` are defined below.

| Type | Size | Alignment |
| --- | ---: | ---: |
| `stop_source`, `stop_token` (baseline and draft) | 8 | 8 |
| `stop_callback<F>` (baseline and draft) | 48 | 8 |
| Private `__stop_state` (baseline and draft), new `inplace_stop_source` | 24 | 8 |
| `inplace_stop_token`, `P`, `E` | 8 | 8 |
| `inplace_stop_callback<F>` | 56 | 8 |
| `never_stop_token`, its callback, `env<>`, `S`, completion and query tags, `start_t`, `operation_state_tag` | 1 | 1 |
| `I`, `env<I>` | 4 | 4 |
| `env<P, P>`, `env<P, I>` | 16 | 8 |

All 1,976 defined dynamic symbol name/type pairs in `libc++.so.1` matched.
The implementation adds no out-of-line runtime definitions. The client still
uses existing libc++ atomic wait and notification symbols. A baseline C++23
provider returned a shared token and requested stop for an experimental C++26
client, which observed one callback. This single-thread check cannot establish
the new ordering guarantee for old object code.

The two-file probe below passed all four Clang/GCC provider and client pairings
with the same installed headers. `nm -C` showed matching defined and undefined
`cancel` symbols containing the source, environment, property, token and
signature types. These types can therefore affect client ABI independently of
the shared library exports.

```cpp
// probe.h
#include <execution>
#include <stop_token>
namespace ex = std::execution;
using Token = std::inplace_stop_token;
using P = ex::prop<std::get_stop_token_t, Token>;
using E = ex::env<P>;
using S = ex::completion_signatures<ex::set_value_t(int), ex::set_stopped_t()>;
bool cancel(std::inplace_stop_source&, E, S);

// provider.cpp
#include "probe.h"
bool cancel(std::inplace_stop_source& s, E e, S) {
  return std::get_stop_token(e) == s.get_token() && s.request_stop();
}

// main.cpp
#include "probe.h"
int main() {
  std::inplace_stop_source s;
  E e{P{std::get_stop_token, s.get_token()}};
  int calls = 0;
  std::inplace_stop_callback cb(std::get_stop_token(e), [&] { ++calls; });
  return !(cancel(s, e, {}) && calls == 1 && std::get_stop_token(e).stop_requested());
}
```

Use matching `cxx-test-depends` build directories `before` and `after`, or save
the first symbol list before rebuilding. For layouts, print `sizeof(T)` and
`alignof(T)` for each row using the same flags.

```bash
for b in "$before" "$after"; do
  nm -D --defined-only --format=posix "$b/lib/libc++.so.1" |
    cut -d' ' -f1-2 | sort > "$b/exports"
done
diff -u "$before/exports" "$after/exports"
flags=(-std=c++26 -D_LIBCPP_ENABLE_EXPERIMENTAL -O2 -pthread -nostdinc++
       -isystem "$after/libcxx/test-suite-install/include/c++/v1")
clang++ "${flags[@]}" -c provider.cpp
g++ "${flags[@]}" -c main.cpp
nm -C provider.o main.o | grep 'cancel('
clang++ -pthread -nostdlib++ provider.o main.o -L"$after/lib" \
  -Wl,-rpath,"$after/lib" -lc++ -o probe
./probe
```

## Open review points

- `env` has direct members for up to eight children. Larger packs use a nested
  tail. Both compilers found the tenth child with `{{9}, {10}}` as the last
  initializer but rejected separate `{9}, {10}` initializers for two aggregate
  children there. Review aggregate initialization and layout before freezing
  this representation.
- Allocator and stop-token queries check the unqualified result type after
  removing references. This preserves the property examples where a query
  returns a reference. Confirm this interpretation against final wording.
- The embedded state reuses shared-state bookkeeping. Ordinary members allow
  immovable callbacks and property values to be constructed directly, at a
  space cost for empty types. Review that tradeoff before committing to sizes.
- GCC 16 rejects construction of `std::stop_callback_for_t<std::stop_token, F>`
  from a factory convertible to an immovable callable `F`, even when
  `std::constructible_from<F, Factory>` holds. Baseline `std::stop_callback<F>`
  has the same issue. GCC requires a move for the `[[no_unique_address]]`
  member. Clang 22 accepts both forms. Both compilers accept the factory for
  `std::inplace_stop_callback<F>`. The shared layout is unchanged pending ABI
  review.
- Step 6 remains unimplemented and unmeasured. Review the replaceable
  `parallel_scheduler_replacement::query_parallel_scheduler_backend()` symbol,
  its `shared_ptr<parallel_scheduler_backend>` lifetime across shared libraries,
  and the virtual interfaces of `receiver_proxy`, `bulk_item_receiver_proxy`
  and `parallel_scheduler_backend` before choosing a default backend.
