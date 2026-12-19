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
  with `xy` holding 2n numbers `x0, y0, x1, y1, ...`, `av_plane_filled_path(p, name, xy, n, state)`,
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
Items items = {0};               // empty
av_push(&items, (Item){r, 0});   // the item is the last argument, so a compound literal works
Item last = av_pop(&items);      // or items.len-- to drop it; av_last(&items) to look
av_insert(&items, i, x);  av_remove(&items, i);
for (int k = 0; k < items.len; k++) use(items.items[k]);
```

Plus `av_ints_index`, `av_ints_contains`, `av_ints_copy`, `av_strs_index`, `av_strs_contains`.
`av_fail("format", ...)` stops the run with a message, where Python raises an exception.

## Porting a topic

Port from the C++ version, which already mirrors Python statement by statement, keeping the same
traced calls in the same order. The ten exemplars (`sorting/quicksort`, `graphs/breadth-first-search`,
`dynamic-programming/edit-distance`, `trees/binary-search-tree`, `machine-learning/k-means`,
`optimization/simulated-annealing`, `machine-learning/multilayer-perceptron`, `strings/lr-parsing`,
`systems/generational-gc`, `systems/power-of-two-choices`) show each kind of structure. A class becomes
a struct and functions that take a pointer to it; a lambda passed to `set_field` becomes a static
function and a context struct; `std::map` and `std::set` become arrays searched in order.

Then `python3 tools/algoviz.py check <id> --langs c` and `fuzz <id> --runs 100 --langs python c`.

### Pitfalls

- **Commas inside a macro argument.** A compound literal written straight into a traced call splits
  into several macro arguments: `av_node_set_children(n, (AvNode *[]){a, b}, 2)` does not compile. Wrap
  it in parentheses: `av_node_set_children(n, ((AvNode *[]){a, b}), 2)`. The same goes for
  `(AvPlotOptions){...}` and `(int[]){...}`.
- **Evaluation order.** C, like C++, does not fix the order in which function arguments and the operands
  of `+`, `<` and so on are evaluated. Never put two traced calls in one expression: read into named
  locals, one statement each (`&&`, `||`, `?:` and `,` are ordered and are fine).
- **Integer width.** Python integers never overflow; C's `int` does at 2^31. Sums, products, hashes and
  counts that can grow need `long long` (and `%lld` in formats); a product of two numbers below 2^31 needs
  64 bits before a `%`. For unsigned 64-bit arithmetic (hashes, bit tricks) use `uint64_t`, and mask
  where Python masks. `av_get_int` returns `long long`: cast to `int` where the value is small.
- **Division and remainder.** Python's `//` and `%` round down (`-7 // 2 == -4`, `-7 % 3 == 2`); C's
  round toward zero. Use `av_floordiv` and `av_mod` wherever an operand can be negative.
- **Rounding.** Python's `round(x)` rounds halves to even; C's `round` rounds them away from zero. Use
  `rint` (or `nearbyint`) for Python's `round(x)`; `round(x, digits)` has no C equivalent, so see what
  the C++ port does. `int(x)` and a C cast both truncate toward zero; `math.floor` is `floor`.
- **min and max.** Python's `min(items, key=f)` and `max` keep the first of equal keys: in an argmin
  loop update the best only when the new key is strictly better (`<` for a minimum, `>` for a maximum).
  Which of two equal plain numbers a `min` returns does not matter, except for `-0.0` and `0.0`: `fmin`
  and `fmax` may return either, which matters only if the sign reaches a trace.
- **Sorting.** `qsort` is not stable. Python's sorts are, so ties must keep their order: use `av_sort`
  with a comparison that compares the same keys in the same order as Python's key tuple.
- **Iteration order.** Python's dicts iterate in insertion order. Where a topic iterates one, keep an
  array in insertion order; never iterate anything hash-ordered.
- **Floats.** Use fmath for `exp`, `log`, `sin`, `cos`, `tanh`, `sigmoid`, never `<math.h>`'s. Write sums
  and products in the same order as Python (`a + b * c` is fine; `-ffp-contract=off` stops fusion).
  `x ** 2` is `x * x`. Integers convert to double exactly as in Python (`(double)n`, or an `int` operand in
  a `double` expression). Topics do not format reals into captions; if one must, `%.2f` matches Python's
  `f"{x:.2f}"`, but Python's `str(x)` of a real has no printf equivalent.
- **Strings.** `strlen` counts bytes; Python's `len` counts characters. Inputs and labels are ASCII except
  for a few symbols such as `∞`, `→` and `·`, which are several bytes in C: never index a string that
  holds one. Compare strings with `strcmp` (byte order is Python's code-point order for UTF-8). A Python
  `str(True)` is `"True"`.
- **Pointers into a growable array** are invalidated by the next push to that array (its storage moves).
  Copy an element by value (`const Items items = table->states.items[k];`) before pushing to the same
  array, and copy a list before changing it while walking it (`av_ints_copy`).
- **Names.** Do not name a static function after a C or POSIX library function: `remove` is declared by
  `<stdio.h>`, and `link`, `unlink`, `index` and `time` collide on some systems. The exemplars use
  `remove_key`, `link_objects`, `unlink_objects`.
- **Unused values.** `av_pop(&v);` on its own is an unused value, an error under `-Werror`; write
  `v.len--`. A traced call whose result Python ignores (`av_array_get(a, i);`) is fine: functions may be
  called for their effect.
- **Optional values.** `None` is `NULL` for strings and `av_null()` for event values. An empty list is
  still a list (`[]`), even from a `NULL` pointer with count 0; use `av_null()` where Python writes `None`.
- **Errors.** Where Python raises for a bad input, call `av_fail` with the same message. Library calls
  check indexes and fail with a message rather than read out of bounds.
