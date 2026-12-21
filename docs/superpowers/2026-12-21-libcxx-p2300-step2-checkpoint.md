# libc++ P2300 step 2 review

The [experimental draft](specs/2026-12-21-libcxx-p2300-design.md) now connects
user-defined senders and awaitables to receivers. The comparison runs from
`2f6c8481fab2` to `5fa109f4a777`. The new `<execution>` declarations require
C++26 and the experimental library switch. Stop tokens, PSTL, feature-test
claims and stable ABI lists are unchanged. Shared sender machinery, the run
loop, public coroutine adaptors and algorithms remain outside this checkpoint.

## Connection and completion

- Following the [pinned synopsis](https://github.com/cplusplus/draft/blob/ab4b978e6fe44d3591758db789de9f3c59770f26/source/exec.tex),
  `receiver`, `inlinable_receiver`, `sender`, `sender_in` and `dependent_sender`
  are public. The receiver-of and sender-to checks stay internal. `sender_in`
  forces constant evaluation of the signature query. Signatures come from
  static `get_completion_signatures` customizations or awaitables. There is
  no lookup of a legacy nested `completion_signatures` alias.
- A scheduler can supply a schedule sender. Scheduler and domain queries,
  `transform_sender` and `apply_sender` support user customizations. With an
  environment, signature computation and `connect` both apply completion
  domain transformations followed by start domain transformations. A probe
  transformed 20 to 40 to 42, reported `set_value_t(int)` and delivered 42.
- `connect` prefers a transformed sender's member. The coroutine fallback owns
  the awaitable and receiver and waits for `start`. It suspends before calling
  the receiver so the callback can destroy the operation. A separate
  `as_awaitable` probe read the receiver environment and preserved an `int&`.

## Verification

Linux x86-64, Release, libc++ ABI v1, pthreads, hardening off, Clang 22.1.8
and GCC 16.2.1 with the same libc++ headers.

| Check | Result |
| --- | --- |
| Clang experimental C++26, both thread and execution suites, version tests, `std` and module map | 415 passed, 13 unsupported, 0 failed |
| Both execution suites and standard stop-token tests | 67 passed with Clang modules and 67 passed with exceptions disabled |
| Same selection in experimental C++23 and ordinary C++26 | 32 passed, 35 unsupported in each mode. Both compilers confirmed selected new names were absent |
| Header and module integration | 9 selected header checks passed. Clang compiled a scheduler and receiver client using `import std` |
| Both compilers | Parsed all 23 positive execution tests. Each installed `__execution` header parsed alone with exceptions disabled. A simulated no-threads configuration accepted a two-file scheduler client |
| Receiver destroys its operation | Clang with ASan and UBSan and GCC without sanitizers passed 100 rounds per exception mode. Each case completed once, covering a direct sender, ready and suspended values, void, stopped and, with exceptions enabled, a thrown error |

To repeat the combined lit run from the source root, set `after` to the
Clang runtimes build with libc++, libc++abi and libunwind enabled.

```bash
cmake --build "$after" --target cxx-test-depends -j8
"$after/bin/llvm-lit" -sv --param std=c++26 \
  libcxx/test/{std,libcxx}/{thread,exec} \
  libcxx/test/std/language.support/support.limits/support.limits.general/{execution,stop_token}.version.compile.pass.cpp \
  libcxx/test/std/modules/std.pass.cpp libcxx/test/libcxx/headers_in_modulemap.sh.py
```

In a separate Clang ASan and UBSan run, the checked-in `awaitable.pass.cpp`
passed 100 times in each exception mode. The receiver destruction probe in
the table also exercised a direct sender. To repeat the awaitable test from
the source root, use the same `after` build.

```bash
set -eu
for mode in -fexceptions -fno-exceptions; do
  clang++ -std=c++26 -D_LIBCPP_ENABLE_EXPERIMENTAL -O1 -g -pthread "$mode" \
    -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
    -nostdinc++ -isystem "$after/libcxx/test-suite-install/include/c++/v1" -Ilibcxx/test/support \
    libcxx/test/std/exec/exec.snd/exec.connect/awaitable.pass.cpp \
    -nostdlib++ -L"$after/lib" -Wl,-rpath,"$after/lib" -lc++ -o "$after/await-check"
  for i in {1..100}; do "$after/await-check"; done
  echo "100 runs passed $mode"
done
```

## ABI observations

All 1,976 defined dynamic symbol name/type pairs in `libc++.so.1` matched.
Step 2 adds no out-of-line library definitions. Both compilers measured these
sizes and alignments in bytes for the example below.

| Type | Size | Alignment |
| --- | ---: | ---: |
| `sender_tag`, `receiver_tag`, `scheduler_tag`, `get_scheduler_t`, `get_completion_domain_t<set_value_t>` | 1 | 1 |
| `default_domain`, `indeterminate_domain<>`, `schedule_t`, `connect_t`, `Sender`, `Ready`, `Sigs` | 1 | 1 |
| `forward_progress_guarantee`, `Scheduler` | 4 | 4 |
| `dependent_sender_error`, `Receiver`, `Direct`, `Awaited` | 8 | 8 |

`Direct` contains the user receiver. `Awaited` owns one handle. Its size
excludes the separately allocated coroutine frame. At `-O2` both provider
objects refer to allocation and deallocation functions and contain local
coroutine resume and destroy code.

All four Clang/GCC provider and client pairings passed. `nm -C` showed that
`build` encodes the scheduler, receiver and completion signatures. `run`
encodes the private `__operation_state_task<Receiver>`. Its ABI tag
`n240000qe26` also appears on `make_ready`. Exposing these types in a client
interface can tie it to the headers and configuration even with identical
shared library exports.

```cpp
// probe.h
#include <coroutine>
#include <exception>
#include <execution>
#include <utility>
namespace ex = std::execution;
struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int* calls;
  void set_value() && noexcept { ++*calls; }
  void set_stopped() && noexcept { std::terminate(); }
  void set_error(std::exception_ptr) && noexcept { std::terminate(); }
};
struct Sender {
  using sender_concept = ex::sender_tag;
  template<class Self, class... Env>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t()>{};
  }
  struct Op {
    using operation_state_concept = ex::operation_state_tag;
    Receiver r;
    void start() & noexcept { ex::set_value(std::move(r)); }
  };
  Op connect(Receiver r) && noexcept { return {r}; }
};
struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  bool operator==(const Scheduler&) const = default;
  Sender schedule() const noexcept { return {}; }
  auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
};
struct Ready {
  bool await_ready() noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) noexcept {}
  void await_resume() noexcept {}
};
using Sigs = ex::completion_signatures_of_t<ex::schedule_result_t<Scheduler>, ex::env<>>;
using Direct = ex::connect_result_t<Sender, Receiver>;
using Awaited = ex::connect_result_t<Ready, Receiver>;
Direct build(Scheduler, Receiver, Sigs);
Awaited make_ready(Receiver);
void run(Awaited&);

// provider.cpp
#include "probe.h"
Direct build(Scheduler s, Receiver r, Sigs) { return ex::connect(ex::schedule(s), r); }
Awaited make_ready(Receiver r) { return ex::connect(Ready{}, r); }
void run(Awaited& op) { ex::start(op); }

// main.cpp
#include "probe.h"
int main() {
  int calls = 0;
  auto a = build({1}, {&calls}, {});
  auto b = make_ready({&calls});
  if (calls != 0) return 1;
  ex::start(a);
  if (calls != 1) return 2;
  run(b);
  return calls != 2;
}
```

Split the example at the file comments. Set `before` to the matching baseline
build and run the following in the example directory. For other pairings,
change either compile command. Use `sizeof(T)` and `alignof(T)` with the same
flags to repeat the layout measurements.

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
nm -C provider.o main.o
clang++ -pthread -nostdlib++ provider.o main.o -L"$after/lib" \
  -Wl,-rpath,"$after/lib" -lc++ -o probe
./probe
```

## Open review points

- Clang 22 cannot catch a compile-time throw. GCC 16 lacks a constexpr
  `std::exception` constructor with these headers. The fallback for
  `dependent_sender` treats both absent and malformed environment-free
  signatures as dependent. `sender_in` still rejects invalid queries, so a
  malformed sender can be diagnosed later.
- Awaiter detection tries member, non-member and direct forms in order.
  Competing, deleted or inaccessible operators and a nonviable
  `await_transform` can give different answers from language lookup.
  Similarly, `tag_of_t` can try a free `get` when a nonviable member would
  block it in a structured binding.
- Completion queries on arbitrary attributes cannot verify that the
  originating sender actually has the requested completion channel.
- When a query returns an intermediate wrapper by value,
  [`__recurse_query`](../../libcxx/include/__execution/scheduler_queries.h#L131)
  and [`get_scheduler`](../../libcxx/include/__execution/scheduler_queries.h#L227)
  return the final scheduler by value to avoid a dangling reference into
  the wrapper. This also copies a scheduler held in stable external storage,
  changing its identity and the result type from `S&` to `S`. The query can
  then reject schedulers that only support scheduling on lvalues.
- A chain of eight nested custom transformations can introduce a move into
  the next by-value parameter and affect `noexcept`. A final reference must
  refer to storage that outlives the call.
- The C++26 `<execution>` include trace matched both the C++26 and C++29
  snapshots. Neither compiler accepted `-std=c++2d` for an independent check.
  The [deferred backend ABI inventory](2026-12-21-libcxx-p2300-checkpoint.md#open-review-points)
  remains unmeasured.
