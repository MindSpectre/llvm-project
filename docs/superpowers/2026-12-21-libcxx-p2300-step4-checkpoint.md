# libc++ P2300 step 4 review

From `8f2f49c3d19b` to `61682586dbd3`, experimental C++26 `<execution>` and
`import std` gain nine groups of sender algorithms. The implementation uses
the [step 3 machinery](2026-12-21-libcxx-p2300-step3-checkpoint.md) and
adds no runtime dependency. Stop tokens, PSTL, stable ABI lists and
feature-test claims are unchanged.

## Behavior and wording choices

The reference is the [pinned execution draft](https://github.com/cplusplus/draft/blob/ab4b978e6fe44d3591758db789de9f3c59770f26/source/exec.tex).

1. `just`, `just_error` and `just_stopped` deliver their single completion
   inline on start. A defaulted data type defers instantiation of
   `just_stopped()` so Clang can connect it to a receiver declared after
   `import std`.
2. `read_env` checks the query against an lvalue environment. The actual
   call determines the result and exception channel. Delivery happens
   while a temporary receiver environment is still alive.
3. `then`, `upon_error` and `upon_stopped` invoke the continuation only on
   the selected channel and forward the others. A void result sends no
   arguments. Signatures preserve references and use rvalue references
   for cv-qualified prvalues to retain qualifiers during overload resolution.
4. [`let_value`, `let_error` and `let_stopped`](../../libcxx/include/__execution/let.h)
   use the [P4354R0](https://wg21.link/P4354R0) connection hook. The operation
   saves decayed arguments, passes them by lvalue reference and keeps them
   alive for the inner sender. Destroying the first child frees its storage
   for the inner operation. This costs a callback pointer and an extra
   variant discriminator. Predicting whether inner connection can throw
   uses a probe receiver with the joined environment. A sender that bases
   `noexcept` on other receiver properties can defeat that prediction.
5. Unary `schedule_from(sender)` forwards by default. `continues_on` stores
   a tagged tuple and replays it on successful scheduling. Storage failures
   use a tagged `exception_ptr` tuple so the variant and visitor agree.
   A scheduling error or stop supersedes the stored completion.
6. `write_env` gives written properties precedence over forwarding queries
   from the receiver. With no ambient environment, it can resolve the known
   stop-token dependency of `read_env(std::get_stop_token)` and `run_loop`
   schedule senders, including through the adaptors in groups 3 and 9.
   Other queries can still need an explicit environment. Attributes borrow
   the written data from the sender. The connected operation owns its data.
7. `into_variant` merges identical decayed tuples. A zero-argument value
   produces `tuple<>`. A sender with no value channel gains none.
8. [`when_all`](../../libcxx/include/__execution/when_all.h) requires threads.
   Signatures, storage and child connections all use the same stop-token
   override. The join waits for every child and gives the first error
   precedence over stop. If cancellation synchronously completes the last
   child on the requesting thread, delivery waits until the embedded
   source's `request_stop()` returns. On another thread, unregistering
   the callback waits for it to finish. The receiver can then destroy the join.
9. [`bulk`](../../libcxx/include/__execution/bulk.h) lowers to `bulk_chunked`
   with an rvalue child. All three defaults, including `bulk_unchunked`,
   execute sequentially. A nonpositive shape issues no callback, avoiding
   an empty chunk. The default calls the function as a mutable lvalue to
   match the signature check, selecting the non-const overload when both
   exist. Closures and senders borrow libc++'s noncopyable policy objects
   by const reference and store copyable policies by value.

Completion attributes model stored children as rvalues. This can miss
channels specific to lvalue connections. The adaptors preserve known
inline completion schedulers and omit ambiguous ones. For example, two
loops have the same scheduler type but may run on different threads.
Only the exact `run_loop` scheduler carries the guarantee that all its
scheduling completions use that loop. A join's scheduler query uses a fresh
stop source, so it can reflect stop capability but cannot predict the
identity of the eventual operation's token.

## Verification

Linux x86-64, Release, ABI v1, pthreads, hardening off. Clang 22.1.8 and
GCC 16.2.1 used the same installed libc++ headers.

| Check | Result |
| --- | --- |
| Clang C++26, both thread and execution suites, version tests, `std` and module map | 449 passed, 13 unsupported, 0 failed |
| Execution suites and standard stop-token tests | 101 passed with Clang modules and 101 passed with exceptions disabled |
| Same selection in experimental C++23 and ordinary C++26 | 32 passed, 69 unsupported in each mode |
| Header and module integration | 9 selected checks passed. Clang accepted three additional `import std` clients in syntax checks |
| Both compilers, syntax only | 53 positive header-based execution tests, 37 standalone `__execution` headers with exceptions disabled, and selected clients with threads disabled via a configuration overlay |

Ten supplemental clients passed with exceptions on and off on both compilers
and under Clang ASan+UBSan. They covered destruction during completion,
coroutine resumption, environments, variants and all four bulk policies.
Four also passed separate TSan runs covering delayed `let_value` arguments,
cross-thread transfers, 150 two-loop joins and 100 external stop requests
that completed both children during cancellation.

Only the C++26 include trace was measured. The C++29 snapshot mirrors its
new `<optional>` dependency. The [earlier diagnostic and awaiter limitations](2026-12-21-libcxx-p2300-step2-checkpoint.md#open-review-points)
remain. Step 5 adaptors and synchronous waits are outside this checkpoint.

## ABI observations

All 1,976 defined dynamic symbol name/type pairs in `libc++.so.1` matched
the step 3 baseline. All four Clang/GCC provider and client combinations
delivered 42 after start. Both compilers measured these sizes and alignments
in bytes with the one-pointer receiver below.

| Pipeline | Sender size/alignment | Operation size/alignment |
| --- | ---: | ---: |
| `just(20)` | 8/4 | 16/8 |
| Add `then(add{1})` | 16/4 | 32/8 |
| Add `let_value(twice{})` | 20/4 | 80/8 |

Separately, `when_all(just(1), just(2))` occupied 20 bytes. Its operation
occupied 120 bytes with an empty receiver and 192 bytes when the receiver
returned an `inplace_stop_token` property. These measurements depend on the
headers and configuration. In the example, `nm -C` exposes private sender
types in `prepare` and the private operation type in `submit`. Changes to
these types can break client interfaces even when library exports match.

## Reproducing the checks

From the source root, set `after` to a Clang runtimes build of libc++,
libc++abi and libunwind and `before` to a matching build at `8f2f49c3d19b`.

```bash
cmake --build "$after" --target cxx-test-depends
"$after/bin/llvm-lit" -sv --param std=c++26 \
  libcxx/test/{std,libcxx}/{thread,exec} \
  libcxx/test/std/language.support/support.limits/support.limits.general/{execution,stop_token}.version.compile.pass.cpp \
  libcxx/test/std/modules/std.pass.cpp libcxx/test/libcxx/headers_in_modulemap.sh.py
for b in "$before" "$after"; do
  nm -D --defined-only --format=posix "$b/lib/libc++.so.1" |
    cut -d' ' -f1-2 | sort > "$b/exports"
done
diff -u "$before/exports" "$after/exports"
```

Save this as `probe.cpp` and compile it twice to try a mixed client.

```cpp
#include <exception>
#include <execution>
#include <utility>
namespace ex = std::execution;
struct add {
  int n;
  int operator()(int x) && noexcept { return x + n; }
};
struct twice {
  auto operator()(int& x) && noexcept { return ex::just(x * 2); }
};
struct receiver {
  using receiver_concept = ex::receiver_tag;
  int* result;
  void set_value(int n) && noexcept { *result = n; }
  void set_error(std::exception_ptr) && noexcept { std::terminate(); }
};
using sender = decltype(ex::just(20) | ex::then(add{1}) | ex::let_value(twice{}));
using operation = ex::connect_result_t<sender, receiver>;
sender build(int);
operation prepare(sender, receiver);
void submit(operation&);

#ifdef PROVIDER
sender build(int n) { return ex::just(n) | ex::then(add{1}) | ex::let_value(twice{}); }
operation prepare(sender s, receiver r) { return ex::connect(std::move(s), r); }
void submit(operation& op) { ex::start(op); }
#else
int main() {
  int result = 0;
  auto op = prepare(build(20), {&result});
  if (result != 0) return 1;
  submit(op);
  return result != 42;
}
#endif
```

```bash
flags=(-std=c++26 -D_LIBCPP_ENABLE_EXPERIMENTAL -O2 -pthread -nostdinc++
       -isystem "$after/libcxx/test-suite-install/include/c++/v1")
clang++ "${flags[@]}" -DPROVIDER -c probe.cpp -o provider.o
g++ "${flags[@]}" -c probe.cpp -o client.o
nm -C provider.o client.o
clang++ -pthread -nostdlib++ provider.o client.o -L"$after/lib" \
  -Wl,-rpath,"$after/lib" -lc++ -o probe
./probe
```
