# C

The C implementation: a tracer library in C11 with no dependencies beyond the C standard library and
`libm`, a runner, and one file per topic. It emits the same traces as the Python reference, checked by
`tools/algoviz.py check` and `fuzz` like the other languages. Read
[adding a topic](adding-a-topic.md) first: the rules there (same traced operations in the same order,
one traced call per expression, determinism) hold here too. This page is the C specifics.

## Layout

| What | Where |
|---|---|
| Public headers | `impl/c/include/algoviz/` (`topic.h` includes the rest) |
| Tracer | `include/algoviz/tracer.h`, `src/tracer.c` |
| JSON reading, event values, building | `include/algoviz/json.h`, `src/json.c` |
| Arena, growable arrays, `av_format`, `av_fail`, `av_sort` | `include/algoviz/memory.h`, `src/memory.c` |
| Prng (SplitMix64), fmath | `prng.h`/`src/prng.c`, `fmath.h`/`src/fmath.c` |
| Runner (manifest protocol) | `impl/c/runner.c` |
| Generated topic table | `impl/c/registry.c.in`, written to `build/c/registry.c` |
| Unit tests (Prng, fmath, tracer vectors) | `impl/c/tests/tracer_tests.c` |
| Topics | `impl/c/topics/<module>/<topic>.c` |

Build and test (CMake and Ninja, as for C++):

```
cmake -S impl/c -B build/c -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/c
ctest --test-dir build/c --output-on-failure       # or build/c/algoviz-tests
python3 tools/algoviz.py check sorting/ --langs c
python3 tools/algoviz.py fuzz sorting/quicksort --runs 100 --langs python c
```

Everything is compiled with `-std=c11 -Wall -Wextra -Wpedantic -Werror -ffp-contract=off`. A warning
is an error: fix it, do not silence it. `-ffp-contract=off` stops the compiler fusing a multiply and an
add into one instruction, which rounds once instead of twice and would change the last digit of a real.
Never add `-ffast-math` or anything that reorders floating-point arithmetic.

## Adding a topic: one file, no registry

A topic is one file whose name mirrors the topic id with hyphens turned into underscores, in the same
directories as C++ and Python:

| Topic id | File |
|---|---|
| `sorting/quicksort` | `impl/c/topics/sorting/quicksort.c` |
| `graphs/breadth-first-search` | `impl/c/topics/graphs/breadth_first_search.c` |
| `dynamic-programming/edit-distance` | `impl/c/topics/dynamic_programming/edit_distance.c` |

That is: take the C++ path from `topic.json` and change `impl/cpp/` to `impl/c/` and `.cpp` to `.c`.
The file ends with its entry point and one registration line:

```c
#include "algoviz/topic.h"

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  quicksort(a, t);
}

ALGOVIZ_TOPIC("sorting/quicksort", run);
```

`CMakeLists.txt` finds every `.c` under `topics/` with a glob (`CONFIGURE_DEPENDS`, so a new file is
picked up by the next build without re-running CMake by hand), compiles each with its own
`ALGOVIZ_TOPIC_SYMBOL` (`algoviz_topic_sorting__quicksort`, from the path), and generates
`build/c/registry.c`, the table the runner searches by id. Adding a topic never edits a shared file
other than its `topic.json`, whose `sources` gains `"c": "impl/c/topics/<module>/<topic>.c"`. Everything
in the file except `ALGOVIZ_TOPIC` is `static`, so names never collide between topics. The runner
refuses to start if two files register the same id.

## The tracer API

Every call that records an event is a macro that adds the caller's `__LINE__` and calls the function
of the same name with a trailing underscore: `av_array_get(a, i)` is `av_array_get_(a, i, __LINE__)`.
Calls that record nothing (sizes, peeks, untraced reads) are plain functions. Names are the Python
names with an `av_<structure>_` prefix; structures are opaque pointers made by the tracer.

Conventions: an optional string is `NULL` when absent (`of`, axis labels, a node's label, a graph's
layout); a list is a pointer and a count; Python's keyword options become a second macro (`av_plot_with`,
`av_plane_field_scaled`, `av_plane_filled_path`) or an explicit argument. Everything a run allocates
lives until the run ends (see Memory).

### Tracer and values

| Python | C |
|---|---|
| `t.note("text")` | `av_note(t, "text")`, `av_notef(t, "%d balls", n)` |
| `t.legend("done", "Alive")` | `av_legend(t, "done", "Alive")` |
| `t.set("target", 7)` | `av_set(t, "target", av_int(7))` |
| `t.set("x", None)` | `av_set(t, "x", av_null())` |
| `t.enter("sort", lo=lo, hi=hi)` | `av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)})` |
| `t.enter("solve")` | `av_enter(t, "solve")` |
| `t.exit()` | `av_exit(t)` |
| `t.pause()`, `t.resume()` | `av_pause(t)`, `av_resume(t)` |
| `Tracer.none()` | `av_tracer_none()` |

A value written into an event is an `AvValue`: `av_int(long long)`, `av_real(double)`, `av_bool`,
`av_str(s)` (`NULL` writes `null`), `av_null()`, `av_int_list(p, n)`, `av_real_list(p, n)`,
`av_str_list(p, n)` (always lists, even when `p` is `NULL` and `n` is 0), `av_json(json)` for any
`AvJson`, and `av_raw(text)` for JSON text built by hand.

### Reading the input

`run` receives the parsed input. `av_get(object, "key")` returns a member (a null value if absent),
`av_at(array, i)` an item, `av_len(v)` a count, `av_is_null(v)` and `av_has(object, "key")` test.
Converters: `av_as_int` (a `long long`), `av_as_real`, `av_as_str`, `av_as_bool`, and `av_as_ints`,
`av_as_reals`, `av_as_strs` for a whole array. Shortcuts: `av_get_int(input, "k")`, `av_get_real`,
`av_get_str`, `av_get_bool`, `av_at_int(array, i)`, `av_at_real`, `av_at_str`. A wrong type or an index
out of range stops the run with a message; it never reads garbage.

To build a spec the Python version writes as a dict (a grid with computed values, a graph made in the
topic): `AvJson *spec = av_json_object(); av_json_put(spec, "directed", av_bool(true));
AvJson *rows = av_json_put(spec, "values", av_json(av_json_array())); av_json_push(rows, av_int_list(row, n));`
or parse literal text with `av_json_parse("{\"cells\": [\"..#\"]}")`.

### Structures

| Python | C |
|---|---|
| `t.array("a", values)` | `av_array(t, "a", values, n)`, `av_array_json(t, "a", json)` |
| `t.array("h", values, layout="heap")` | `av_heap_array(t, "h", values, n)` |
| `t.labelled_array("c", values, labels)` | `av_labelled_array(t, "c", values, n, labels)` |
| `t.graph("g", spec)`, `layout="layers"` | `av_graph(t, "g", spec, NULL)`, `av_graph(t, "g", spec, "layers")` |
| `t.empty_graph("g", True)` | `av_empty_graph(t, "g", true, NULL)` |
| `t.grid("grid", spec)` | `av_grid(t, "grid", spec)` |
| `t.table("dp", rows, cols)` | `av_table(t, "dp", rows, nrows, cols, ncols)` |
| `t.nodes("tree", "tree")` | `av_nodes(t, "tree", "tree")` |
| `t.buckets("b", 8)`, with labels | `av_buckets(t, "b", 8)`, `av_labelled_buckets(t, "b", 8, labels)` |
| `t.plane("p", spec)` | `av_plane(t, "p", spec)` |
| `t.plot("c", series, "x", "y")` | `av_plot(t, "c", series, n, "x", "y")` (labels may be `NULL`) |
| `t.plot(..., log_y=True, y_range=(1, 9), steps=["q"])` | `av_plot_with(t, "c", series, n, "x", "y", ((AvPlotOptions){.log_y = true, .y_min = 1, .y_max = 9, .steps = steps, .step_count = 1}))` |
| `t.net("n", [2, 4, 1], inputs, outputs)` | `av_net(t, "n", layers, 3, inputs, 2, outputs, 1)` (`NULL`, 0 for none) |
| `t.text("s", "ABC")` | `av_text(t, "s", "ABC")` |
| `t.pegs("p", ["A", "B", "C"], 4)` | `av_pegs(t, "p", names, 3, 4)` |
| `t.queue("q", of="g")`, `stack`, `list`, `priority_queue` | `av_queue(t, "q", "g")`, `av_stack`, `av_list`, `av_priority_queue` (`of` may be `NULL`) |
| `t.symbol_queue("q")`, `symbol_stack`, `symbol_list`, `symbol_priority_queue` | `av_symbol_queue(t, "q")`, ... |

Methods, by structure (Python name → C name; untraced ones in italics):

- **Array**: `get`, `set`, `less`, `swap`, `mark`, `range`, `pointer`, `extent` → `av_array_get(a, i)` and so
  on; *`av_array_size`*, *`av_array_peek`*, *`av_array_values`*.
- **Graph**: `av_graph_neighbor(g, u, k)` (traced: the k-th neighbour, see below), `av_graph_inspect`,
  `av_graph_mark_node`, `av_graph_mark_edge`, `av_graph_set_value` (and `av_graph_clear_value` for
  `None`), `av_graph_set_weight`, `av_graph_label_edge` (`NULL` clears), `av_graph_add_node(g, "C")`,
  `av_graph_add_node_xy(g, "C", x, y)`, `av_graph_add_edge(g, u, v, w)` (the weight is always given;
  Python's default is 1), `av_graph_remove_edge`; *`av_graph_size`, `av_graph_directed`,
  `av_graph_label`, `av_graph_weight`, `av_graph_degree`, `av_graph_peek_neighbor`,
  `av_graph_edge_count`, `av_graph_edge(g, k)`* (an `AvEdge` with `u`, `v`, `weight`).
- **Grid**: `av_grid_neighbor(g, cell, k)` (traced), `get`, `set`, `clear`, `get_real`, `set_real`,
  `set_text`, `mark`, `set_cell`, `mark_cell`, `add_row(g, label)` (`NULL` for a table without row
  labels); *`rows`, `cols`, `size`, `cell`, `row`, `col`, `is_wall`, `value`, `real_value`,
  `neighbor_count`*.
- **Nodes**: `av_nodes_create(nodes, v)`, `av_nodes_create_label(nodes, v, "x")`,
  `av_nodes_create_keys(nodes, keys, n)`, `av_nodes_free`, `av_nodes_pointer(nodes, "cur", node)`
  (`NULL` for nothing), `av_nodes_drop`. A node (`AvNode *`): `av_node_value(n)` (a traced read),
  `av_node_set_value`, `av_node_set_next/prev/left/right/parent(n, m)`, `av_node_set_child(n, "a", m)`,
  `av_node_mark`, `av_node_note`, `av_node_key(n, i)`, `av_node_set_keys(n, keys, count)`,
  `av_node_set_children(n, children, count)`, `av_node_colour`; *`av_node_peek`, `av_node_next`... ,
  `av_node_child(n, "a")`, `av_node_id`, `av_node_key_count`, `av_node_peek_key`, `av_node_keys`,
  `av_node_child_count`, `av_node_child_at`*.
- **Buckets**: `probe`, `key` (traced read), `put(b, bucket, key)`, `put_value(..., value)`,
  `put_label(..., label)`, `put_value_label(..., value, label)`, `set_value`, `remove`, `mark`, `resize`;
  *`count`, `size`, `peek_key`, `value`*.
- **Plane**: `av_plane_field(p, cols, rows, f, context, relief)` with `double f(void *context, double x,
  double y)` (C has no closures: put what `f` needs in a struct and pass its address),
  `av_plane_field_scaled(..., lo, hi)`, `av_plane_add(p, x, y)`, `av_plane_add_labelled(p, x, y, label,
  "diamond")`, `move`, `remove`, `remove_all(p, points, n)`, `mark`, `mark_all`, `av_plane_group(p, point,
  g)` and `av_plane_ungroup` for `None`, `probe`, `pair`, `av_plane_path(p, name, xy, n, closed, state)`
  with `xy` holding 2n numbers `x0, y0, x1, y1, ...` (`NULL`, 0 removes the path),
  `av_plane_filled_path(p, name, xy, n, state)` for Python's `fill=True`,
  `extend`; *`x_min`... , `x(p, point)`, `y(p, point)`*.
- **Plot**: `av_plot_add(c, "series", x, y)`, `av_plot_reference(c, "name", y)`,
  `av_plot_clear_reference(c, "name")`.
- **Net**: `av_net_set_weights(n, layer, weights, rows, cols, biases)` with `weights` row-major
  (`weights[j * cols + i]` from neuron `i` before to neuron `j`), `av_net_activate(n, layer, values,
  count)`, `av_net_error`, `av_net_clear`.
- **Text**: `get`, `equal(s, i, other, j)`, `align`, `append`, `splice`, `set(s, i, 'c')`, `insert`,
  `remove(s, i, count)`, `clear`, `mark`, `range`, `pointer`; *`size`, `peek`, `str`*.
- **Pegs**: `av_pegs_move(p, from, to)`; *`count`, `height`, `top`*.
- **Sequences**: `av_queue_push`, `av_queue_pop`, *`av_queue_front`, `size`, `empty`*; the same for
  `av_stack_` (`top`), `av_list_append` (*`get`, `values`*), `av_priority_queue_push(q, value,
  priority)`, `pop` (*`min_priority`*), and the `av_symbol_` kinds with `const char *` values (copied on
  push).

Visiting neighbours records each inspection as the neighbour is produced, as Python's generator does:

```c
for (int k = 0; k < av_graph_degree(g, u); k++) {
  int v = av_graph_neighbor(g, u, k);
  ...
}
```

The loop reads the degree afresh each time, so edges added to `u` inside the loop are visited, as in
Python. `break` stops the inspections where Python's `break` would.

### Prng and fmath

`AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));` then `av_prng_next_u64(&prng)`,
`av_prng_next_int(&prng, bound)`, `av_prng_next_double`, `av_prng_next_gaussian`,
`av_prng_shuffle(&prng, ints, n)` and `av_prng_shuffle_any(&prng, items, n, sizeof items[0])`.
`av_exp`, `av_log`, `av_sin`, `av_cos`, `av_tanh`, `av_sigmoid` and `AV_PI` are fmath: use them
wherever Python uses `fmath`. `sqrt`, `floor`, `ceil`, `fabs` from `<math.h>` are exact and allowed.

## How numbers and strings are written

Events are written straight to the trace file in the field order Python uses. Integers are written in
decimal. A real is written as the shortest of `%.15g`, `%.16g` and `%.17g` that reads back as the same
double: `1` for 1.0, `0.1`, `1e-07`, `2.5e+20`, `-0` for -0.0. These are valid JSON and the same numbers
Python writes (`1.0`, `1e-07`); traces compare numbers by value, so `1` and `1.0` are equal. A real
that is not finite stops the run, as Python's `json.dumps(allow_nan=False)` does. Strings are written as
UTF-8 bytes, escaping `"`, `\`, `\n`, `\r`, `\t` and other control characters (`\u00XX`), exactly as
C++ does. Object keys keep the order they were written in.

## Memory

Everything a run allocates comes from one arena: the parsed input, the traced structures, strings
from `av_format` and `av_strdup`, `AV_NEW(type, n)` (zeroed), and the storage of growable arrays. The
runner releases it all after each run, so a topic never calls `free`. Growable arrays:

```c
typedef AV_VEC(Item) Items;      // any element type; AvInts, AvReals and AvStrs are predefined
Items items = {0};               // empty: len 0 and items NULL
av_push(&items, (Item){r, 0});   // the item is the last argument, so a compound literal works
Item last = av_pop(&items);      // or items.len-- to drop it; av_last(&items) to look
av_last(&items) = last;          // av_last is an lvalue: C++'s items.back() = x
av_insert(&items, i, x);  av_remove(&items, i);
for (int k = 0; k < items.len; k++) use(items.items[k]);
```

Plus `av_ints_index`, `av_ints_contains`, `av_ints_copy`, `av_strs_index`, `av_strs_contains` (there is
no `av_strs_copy`: copy a string list item by item). `av_fail("format", ...)` stops the run with a
message, where Python raises an exception.

`AV_NEW` takes a type name that a `*` can follow, so `AV_NEW(int[4], n)` does not compile. For an
array of fixed-size rows, call `av_alloc` directly (`int (*corners)[4] = av_alloc(sizeof(int[4]) * n);`)
or wrap the row in a struct. The arena never shrinks during a run: a training loop or inner loop that
allocates on every pass grows it by that much each time, so allocate scratch buffers once (in the
model's struct) and reuse them, and reset a temporary vector with `len = 0` instead of making a new one.

## Porting a topic

Port from the C++ version, which already mirrors Python statement by statement, keeping the same
traced calls in the same order. The ten exemplars (`sorting/quicksort`, `graphs/breadth-first-search`,
`dynamic-programming/edit-distance`, `trees/binary-search-tree`, `machine-learning/k-means`,
`optimization/simulated-annealing`, `machine-learning/multilayer-perceptron`, `strings/lr-parsing`,
`systems/generational-gc`, `systems/power-of-two-choices`) show each kind of structure. A class becomes
a struct and functions that take a pointer to it; a lambda passed to `set_field` becomes a static
function and a context struct; `std::map` and `std::set` become arrays searched in order.

Then `python3 tools/algoviz.py check <id> --langs c` and `fuzz <id> --runs 100 --langs python c`. Each
takes one filter, a substring of the topic id (`quicksort`, `sorting/`); to check several unrelated
topics, run the command once for each.

## Porting notes from C++

Collected while porting the catalogue from C++. Read the first group before porting anything: those
mistakes compile cleanly and often pass the golden inputs, then produce a different trace (or undefined
behaviour) on some fuzzed input.

### Silent mismatches and undefined behaviour

- **Struct copies share storage.** A C++ vector copies its items when the object is copied; an
  `AV_VEC` (including `AvInts`, `AvStrs`) is a pointer, a length and a capacity, so assigning a struct
  that holds one copies only the pointer. Both copies then write to the same items, and a push through
  one can move the storage under the other. Wherever C++ copies a vector by value (`Term out = term;
  out.kids[k] = x;`, `facts_ = base_;`, looping over a copy of `roots_` while changing it), copy the
  items: `av_ints_copy` for ints, a loop for anything else, and one copy per inner vector for a vector
  of vectors.

  ```c
  Term out = term;
  out.kids = (Kids){0};                       // not shared with term.kids
  for (int k = 0; k < term.kids.len; k++) av_push(&out.kids, term.kids.items[k]);
  out.kids.items[i] = x;
  ```

- **Pointers into a growable array dangle after a push**: the storage moves when it grows. A C++
  reference held across a push (`auto &s = states[k]; states.push_back(...); s.done = true;`) becomes
  an index looked up again after the push, or a copy of the element by value
  (`const Items items = table->states.items[k];`) when it is only read.
- **A compound literal ends with its block.** `(int[]){a, b}` lives until the end of the enclosing
  block, so a pointer to one assigned inside an `if` or a loop body dangles after it. The compiler does
  not always warn. Declare a named array in the outer block and fill it:

  ```c
  int pair[2];          // not: const int *pair; if (swap) pair = (int[]){b, a}; else ...
  if (swap) { pair[0] = b; pair[1] = a; } else { pair[0] = a; pair[1] = b; }
  av_plane_mark_all(p, pair, 2, "active");
  ```

- **C++ members are constructed in declaration order**, whatever order the constructor's initializer
  list names them in. Every traced structure records a creation event, so create the C structures in
  the order the members are declared in the C++ class, not the order the initializer list suggests. A
  `std::optional<Traced...>` member that is built only sometimes becomes a pointer that starts `NULL`
  and is created at its declared position when it is created at all.
- **Division and remainder.** Python's `//` and `%` round down (`-7 // 2 == -4`, `-7 % 3 == 2`); C's
  round toward zero. Use `av_floordiv` and `av_mod` (both `long long`) wherever an operand can be
  negative, including a step backwards around a ring (`av_mod(i - 1, n)`).
- **Ties keep the first.** Python's `min`, `max` and `sorted`, and C++'s `std::min_element`,
  `std::max_element` and `std::stable_sort`, keep the first of equal keys. In an argmin or argmax loop,
  start from item 0 and replace the best only when the new key is strictly better (`<` for a minimum,
  `>` for a maximum). `std::max(a, b)` returns `a` unless `a < b`, so write it `a < b ? b : a`, and
  `std::min(a, b)` as `b < a ? b : a`. Never sort with `qsort`, which is not stable: see Sorting below.
- **The text of an `AvText` changes under you.** `av_text_str` returns the text's own buffer, which
  every edit (`av_text_splice`, `insert`, `set`, `remove`, `append`, `clear`) rewrites and may move.
  `av_strdup` it before editing if the old text is still needed.
- **`NULL` is not an empty list or an empty string.** A `NULL` string writes `null`; a C++
  `std::string` where empty means "none" stays `""`. A table with row labels that starts with no rows
  (`t.table("dp", [], cols)`) needs a non-`NULL` row-label pointer with a count of 0: `NULL` makes a
  table without row labels and writes `row_labels: null`. An empty `AV_VEC` has `items == NULL`, so
  passing an empty vector's items hits this too:

  ```c
  static const char *no_rows[1];
  AvGrid *dp = av_table(t, "dp", labels.len ? labels.items : no_rows, labels.len, cols, ncols);
  ```

  Event value lists are the other way round: `av_int_list(NULL, 0)` is still `[]`; use `av_null()`
  where Python writes `None`.

### Sorting and iteration order

- `av_sort` is stable, as Python's sorts are. A sort on a tuple key becomes an array of small structs
  and a comparison that compares the same fields in the same order as the tuple. Compute keys exactly
  as the C++ does: an angle sort around a pivot must do the same floating-point steps as the C++
  `cross()`, or near-ties come out in a different order.
- `av_sort`'s comparison takes no context. Sort `{key, index}` structs built for the sort, or, for a
  C++ `stable_sort` whose lambda captures something, point a file-static variable at what the
  comparison needs before calling `av_sort`.
- Python's dicts iterate in insertion order. Where a topic iterates one, keep an array in insertion
  order; never iterate anything hash-ordered. A C++ `std::map` or `std::set` iterates in key order:
  if the C++ iterates one, keep its C array sorted (insert in place) or sort it before the loop.

### C++ types and their C equivalents

| C++ | C |
|---|---|
| `std::vector<int>(n, 0)` | `AV_NEW(int, n)` (zeroed), or an `AvInts` if it grows |
| `std::vector<std::vector<bool>>` | one flat `bool *` indexed `r * cols + c` |
| `std::deque` used as a queue | an `AvInts` and a head index (or `av_remove(&v, 0)` for a short one) |
| `std::set<int>` used for membership | an `AvInts` with `av_ints_contains` and `av_remove` |
| `std::set<char>`, `std::map<char, int>` | `bool[256]`, `int[256]` indexed by `(unsigned char)c` (index order is key order) |
| `std::map<K, V>` | parallel arrays of keys and values searched in order; assignment replaces or appends, and a missing key calls `av_fail` where `at` throws |
| `std::map` keyed on a large state | an array indexed directly (a permutation's rank, a mixed-radix number) |
| `std::map<std::vector<int>, int>` numbering signatures | an array of `av_ints_copy` copies compared by length and `memcmp` |
| `std::optional<int>` result | a `bool` result and an `int *out` (callers pass a dummy even when they ignore it) |
| `std::optional<TracedPlane>` | an `AvPlane *` that may be `NULL` |
| `std::optional<std::vector<...>>` | the list plus a `bool`; test the input with `av_has` or `av_is_null` first, since converting a null stops the run |
| `std::exchange`, `std::tie(a, b) = std::make_pair(b, a + b)` | compute the new values into temporaries, then assign |
| a capturing lambda | a static function taking the captures as arguments, or a context struct |
| an exception caught by the caller | `setjmp`/`longjmp` (below) |

- A C++ exception that unwinds a recursive parser to a caller that catches it becomes `setjmp` in the
  caller and `longjmp` in the failing helper. Keep the parser state, the `jmp_buf` included, in a struct
  from `AV_NEW` reached through a pointer: locals changed between `setjmp` and `longjmp` have
  indeterminate values afterwards. Declare the failing helper `_Noreturn`, or the compiler reports
  variables that may be used uninitialised after calls to it.
- Where Python raises for a bad input, call `av_fail` with the same message. Library calls check
  indexes and fail with a message rather than read out of bounds. Where the C++ has undefined behaviour
  on a malformed input, an `av_fail` guard is fine.
- Python's `xs[-1]` is the last item; in C a negative index reads out of bounds. Mirror what the C++
  does, and check such indexes against what fuzz can generate.

### Tracer calls

- **Defaults are written out.** Python's keyword defaults become explicit arguments or a second macro:

  | Python or C++ | C |
  |---|---|
  | `p.path(name, points, fill=True)` | `av_plane_filled_path(p, name, xy, n, state)` |
  | `p.path(name, [])` (removes the path) | `av_plane_path(p, name, NULL, 0, false, NULL)` |
  | `s.remove(i)` | `av_text_remove(s, i, 1)` |
  | `g.clear_edge_label(u, v)` | `av_graph_label_edge(g, u, v, NULL)` |
  | `t.array("h", values, "heap")` from the input | `av_heap_array(t, "h", av_as_ints(v), av_len(v))` (`av_array_json` takes no layout) |
  | a node with no keys | `av_nodes_create_keys(nodes, NULL, 0)` |
  | a single node or key as a list | `&x, 1` |

- **Evaluation order.** C, like C++, does not fix the order in which function arguments and the
  operands of `+`, `<` and so on are evaluated. Never put two traced calls in one expression: read into
  named locals, one statement each (`&&`, `||`, `?:` and `,` are ordered and are fine).
- **Line numbers.** Each traced macro records the line it is written on. A helper the C port adds that
  the C++ does not have (say, one that builds the `xy` array and draws a path) records its own line
  instead of the caller's. Give it an `int line` parameter, call the underscore function
  (`av_plane_path_(p, name, xy, n, false, "active", false, line)`), and pass `__LINE__` at each call.
- **Node ids** count up from 0 in creation order, per `av_nodes` pool. Side arrays indexed by
  `av_node_id` work only if they are pushed in the same order the nodes are created.
- **Changing a node's keys or children.** `av_node_keys` returns the node's own storage, and children
  are read one at a time with `av_node_child_at`. Copy them into a buffer of your own, change that, then
  pass it to `av_node_set_keys` or `av_node_set_children`.
- **Commas inside a macro argument.** A compound literal written straight into a traced call splits
  into several macro arguments: `av_node_set_children(n, (AvNode *[]){a, b}, 2)` does not compile. Wrap
  it in parentheses: `av_node_set_children(n, ((AvNode *[]){a, b}), 2)`. The same goes for
  `(AvPlotOptions){...}`, `(int[]){...}` and literal label lists (`((const char *[]){"count", "end"})`).
  Computed labels go in an `AV_NEW(const char *, n)` array filled with `av_format("%d", k)`.
- **Building JSON.** `av_json(x)` stores `x` itself, not a copy, so a subtree of the input can be
  reused in a built spec, and an array pushed with `av_json(av_json_array())` can be filled afterwards
  through the pointer `av_json_push` returns. A row that holds Python's `None` cannot be an
  `av_int_list`: build it with `av_json_array()` and push `av_int(v)` or `av_null()` item by item. An
  object's members can be walked with its `count`, `keys[k]` and `items[k]`, in file order.

### Numbers

- **Integer width.** Python integers never overflow; C's `int` does at 2^31. Sums, products, hashes and
  counts that can grow need `long long` (and `%lld` in formats); a product of two numbers below 2^31
  needs 64 bits before a `%`. For unsigned 64-bit arithmetic (hashes, bit tricks) use `uint64_t`, and
  mask where Python masks. Where even 64 bits can overflow (a hash of products, as in minhash), reduce
  each factor modulo first, as the result Python computes allows. `av_get_int` returns `long long`:
  cast to `int` where the value is small.
- **Rounding.** Python's `round(x)` rounds halves to even; C's `round` rounds them away from zero. Use
  `rint` (or `nearbyint`) for Python's `round(x)`; `round(x, digits)` has no C equivalent, so see what
  the C++ port does. `int(x)` and a C cast both truncate toward zero; `math.floor` is `floor`.
- **`-0.0`.** Which of two equal plain numbers a `min` returns does not matter, except for `-0.0` and
  `0.0`: `fmin` and `fmax` may return either, which matters only if the sign reaches a trace.
- **Floats.** Use fmath for `exp`, `log`, `sin`, `cos`, `tanh`, `sigmoid`, never `<math.h>`'s. Write
  sums and products in the same order as Python (`a + b * c` is fine; `-ffp-contract=off` stops fusion).
  `x ** 2` is `x * x`. Integers convert to double exactly as in Python (`(double)n`, or an `int` operand
  in a `double` expression). Topics do not format reals into captions; if one must, `%.2f` matches
  Python's `f"{x:.2f}"`, but Python's `str(x)` of a real has no printf equivalent.

### Strings

- `strlen` counts bytes; Python's `len` counts characters. Inputs and labels are ASCII except for a
  few symbols such as `∞`, `→` and `·`, which are several bytes in C: never index a string that holds
  one. Compare strings with `strcmp` (byte order is Python's code-point order for UTF-8). A Python
  `str(True)` is `"True"`.
- `std::string::find(ch)` becomes a loop bounded by the length, not `strchr`: `strchr(s, '\0')` finds
  the terminator where `find` returns `npos`.
- `s.compare(pos, len, t) == 0`, with `len` the length of `t`, is `strncmp(s + pos, t, strlen(t)) == 0`.
- Splitting: `std::istringstream >> word` splits on any whitespace and skips runs of it; a loop on
  `find(' ')` splits on single spaces and yields empty words. Copy whichever the C++ uses.
- Zero padding, `std::string(width - digits.size(), '0') + digits`, is `av_format("%0*lld", width, n)`
  (`width` an `int`).

### Names

- Static functions share one namespace with the C library headers that `topic.h` includes
  (`<stdio.h>`, `<stdlib.h>`, `<string.h>`, `<math.h>`): a helper called `remove`, `free`, `floor`,
  `round`, `exp`, `log`, `abs`, `div` or `rand` does not compile. POSIX and other systems' headers add
  more (`index`, `link`, `unlink`, `select`, `send`, `bind`, `read`, `time`, `clock`, `error`), so avoid
  those too.
- C has no methods or overloading: C++ methods of different classes with the same name (`insert`,
  `remove`, `find`, `clear`, `move`, `apply`) collide once they are static functions in one file. Name
  helpers for what they do (`remove_key`, `link_trees`, `select_kth`, `send_flow`, `is_free`).

### Compiler warnings under -Werror

- A static function that is never called is an error (`-Wunused-function`): leave out C++ methods the
  topic never calls.
- `av_pop(&v);` on its own is an unused value; write `v.len--`. A traced call whose result Python
  ignores (`av_array_get(a, i);`) is fine: functions may be called for their effect.
- `av_push(&v, x)` where `x` reads `v`'s length (`av_push(&v, av_format("m%d", v.len + 1))`,
  `av_push(&path, parent[av_last(&path)])`) is `-Werror=sequence-point`: the macro increments `len` in
  the same expression. Read the value into a local first.
- A `const int` is not a constant expression in C: it cannot size a file-scope array or be a `case`
  label, and an unused `static const` at file scope is an error. Write integer constants as
  `enum { BASE = 256 };`.
- Passing a `double m[N][M]` to a parameter declared `const double m[N][M]` is an error under
  `-Wpedantic` in C11 (pointers to arrays with different qualifiers). Wrap the 2-D array in a struct
  or drop the `const`.
