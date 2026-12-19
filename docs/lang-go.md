# Go

The Go implementation of the topics: the tracer library, the runner, and how to port a topic.
Read [adding-a-topic.md](adding-a-topic.md) first; this page is what is particular to Go.

Go 1.24, standard library only. Topics are ported from the existing implementations (Python is
the reference; the C++ port is usually the closest in shape) and must produce the same events in
the same order.

## Layout

```
impl/go/
  go.mod                      module algoviz
  tracer.go, json.go, ...     package algoviz: Tracer, the traced structures, JSON, Prng
  fmath/                      package fmath: Exp, Log, Sin, Cos, Tanh, Sigmoid, Pi
  cmd/algoviz-runner/         the runner (same manifest protocol as the other languages)
  internal/gentopics/         writes the runner's topic registry; its test checks the layout
  topics/<module>/<topic>/<topic>.go
```

```sh
go -C impl/go generate ./cmd/algoviz-runner     # registry of the topics (topics_gen.go, not committed)
go -C impl/go vet ./...
go -C impl/go test ./...                        # tracer, Prng and fmath against spec/*.json; topic layout
gofmt -l impl/go                                # must print nothing
python3 tools/algoviz.py check sorting/ --langs go
python3 tools/algoviz.py fuzz sorting/quicksort --langs python go
```

`tools/algoviz.py` builds `build/go/algoviz-runner` itself (generate, then build). Build through it,
or with the same flags: it passes `-gcflags=algoviz/...=-d=fmahash=n` (see "Floating point").
`check` and `fuzz` take one optional filter, a substring of the topic id: `sorting/` is a whole
module.

## A topic is one file in its own package

The topic `graphs/breadth-first-search` is

```
impl/go/topics/graphs/breadth-first-search/breadth-first-search.go
```

- **Directory**: `topics/` + the topic id, hyphens and all (Go import paths allow them).
- **File**: the last part of the id + `.go`, hyphens kept. Not underscores: a name ending in
  `_test.go`, or in `_linux.go`, `_arm.go` and the like, would be a test file or a build-constrained
  one (`geometry/segment-intersection-test` would vanish as `segment_intersection_test.go`).
- **Package**: the last part of the id without hyphens: `package breadthfirstsearch`.
- **Entry point**: the one exported name, at the bottom of the file:

  ```go
  func Run(input algoviz.JSON, t *algoviz.Tracer)
  ```

  Everything else in the file is unexported. Each topic has a package of its own, so helpers can
  have plain names (`partition`, `sort`, `node`) without clashing with other topics.
- **`sources`** in `catalog/<id>/topic.json`: `"go": "impl/go/topics/<id>/<last part>.go"`.

**Registration**: nothing to edit. `go generate ./cmd/algoviz-runner` runs `internal/gentopics`,
which finds every package under `topics/` and writes `cmd/algoviz-runner/topics_gen.go` (ignored by
git) to import each one and register its `Run` under its id. Adding a topic is adding its file and
its `sources` entry. `go test ./internal/gentopics` checks that every topic package follows the rule
above and is listed in its `topic.json`, and that every `sources.go` names a real topic package.

A whole topic, for comparison with `impl/python/topics/sorting/quicksort.py`:

```go
// Quicksort with Lomuto partitioning (last element as pivot).
package quicksort

import "algoviz"

func quicksort(a *algoviz.Array, t *algoviz.Tracer) {
	sort(a, t, 0, a.Len()-1)
}

func sort(a *algoviz.Array, t *algoviz.Tracer, lo, hi int) {
	t.Enter("sort", "lo", lo, "hi", hi)
	a.Range("subarray", lo, hi)
	if lo < hi {
		p := partition(a, lo, hi)
		sort(a, t, lo, p-1)
		sort(a, t, p+1, hi)
	} else if lo == hi {
		a.Mark(lo, "done")
	}
	t.Exit()
}

// partition moves everything smaller than the pivot to its left and returns the pivot's index.
func partition(a *algoviz.Array, lo, hi int) int { ... }

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	quicksort(t.Array("a", input.Get("values").Ints()), t)
}
```

The other ported topics, to copy from: `graphs/breadth-first-search` (graph, queue of nodes),
`dynamic-programming/edit-distance` (table), `trees/binary-search-tree` (nodes),
`machine-learning/k-means` (plane, plot, Prng), `optimization/simulated-annealing` (field, fmath),
`machine-learning/multilayer-perceptron` (net, pause), `strings/lr-parsing` (text, symbol stacks,
text cells), `systems/generational-gc` (growing graph, symbol list and queue),
`systems/power-of-two-choices` (labelled arrays, step plot, reference line).

## Reading the input

`input` is an `algoviz.JSON`: a parsed value that keeps object keys in order and integers as
integers.

| Python | Go |
|---|---|
| `input["values"]` (list of ints) | `input.Get("values").Ints()` |
| `input["k"]`, `input["rate"]`, `input["name"]`, `input["on"]` | `.Int()`, `.Float()`, `.Str()`, `.Bool()` |
| `input["words"]` (list of strings), list of floats | `.Strs()`, `.Floats()` |
| `for item in input["ops"]` | `for _, item := range input.Get("ops").Items()` |
| `item[0]`, `len(item)` | `item.At(0)`, `item.Len()` |
| `"k" in input`, `input.get("k") is None` | `input.Has("k")`, `input.Get("k").IsNull()` |
| `input["graph"]` passed to `t.graph` | `input.Get("graph")` passed to `t.Graph` |

`Get` on a missing key gives null; a conversion of the wrong kind panics (an input bug). A topic
with an elaborate input may instead declare a struct and call `input.Decode(&in)` (encoding/json).

## The tracer API

The same operations as in the other languages, named in Go style. Optional trailing arguments are
variadic: leave them out or give one. Where Python passes `None` for a string in the middle of the
arguments (`plot` labels, a point's label, a path's state), Go passes `nil` to a parameter of type
`any`. Where Python passes `None` for a number, Go has a separate method, as C++ and Java do
(`ClearValue`, `ClearReference`, `Ungroup`, `ClearEdgeLabel`).

### Tracer

| Python | Go |
|---|---|
| `t.array("a", values)`, `layout="heap"` | `t.Array("a", values)`, `t.Array("a", values, "heap")` |
| `t.labelled_array("c", values, labels)` | `t.LabelledArray("c", values, labels)` |
| `t.graph("g", spec)`, `layout="layers"` | `t.Graph("g", spec)`, `t.Graph("g", spec, "layers")` |
| `t.empty_graph("g", True)`, with a layout | `t.EmptyGraph("g", true)`, `t.EmptyGraph("g", true, "layers-left")` |
| `t.grid("grid", spec)`, `t.table("dp", rows, cols)` | `t.Grid("grid", spec)`, `t.Table("dp", rows, cols)` |
| `t.nodes("tree", "tree")` | `t.Nodes("tree", "tree")` |
| `t.buckets("b", 8)`, `t.buckets("b", 3, ["x", "y", "z"])` | `t.Buckets("b", 8)`, `t.Buckets("b", 3, "x", "y", "z")` or `t.Buckets("b", 3, names...)` |
| `t.plane("p", spec)` | `t.Plane("p", spec)` |
| `t.plot("c", ["a", "b"], "x", "y")`, `None` labels | `t.Plot("c", []string{"a", "b"}, "x", "y")`, `t.Plot("c", series, "x", nil)` |
| `log_y=True`, `y_range=(0, 1)`, `steps=["a"]` | options after the labels: `algoviz.LogY()`, `algoviz.YRange(0, 1)`, `algoviz.Steps("a")` |
| `t.net("n", [2, 4, 1], ["x", "y"], None)` | `t.Net("n", []int{2, 4, 1}, []string{"x", "y"}, nil)` (nil is null) |
| `t.pegs("towers", ["A", "B", "C"], 4)` | `t.Pegs("towers", []string{"A", "B", "C"}, 4)` |
| `t.text("s", "ABRA")` | `t.Text("s", "ABRA")` |
| `t.queue("q")`, `of="g"` | `t.Queue("q")`, `t.Queue("q", "g")`; likewise `Stack`, `PriorityQueue`, `List` |
| `t.symbol_stack`, `symbol_queue`, `symbol_list`, `symbol_priority_queue` | `t.SymbolStack`, `t.SymbolQueue`, `t.SymbolList`, `t.SymbolPriorityQueue` |
| `t.enter("sort", lo=lo, hi=hi)`, `t.exit()` | `t.Enter("sort", "lo", lo, "hi", hi)`, `t.Exit()` |
| `t.set("x", 7)`, `t.set("x", None)` | `t.Set("x", 7)`, `t.Set("x", nil)`; also strings, bools, slices, `algoviz.Object{{"k", v}}` |
| `t.note(text)`, `t.legend("done", "Alive")` | `t.Note(text)`, `t.Legend("done", "Alive")` |
| `t.pause()`, `t.resume()` | `t.Pause()`, `t.Resume()` |
| `Tracer.none()` | `algoviz.Silent()` |

### Structures

| Python | Go |
|---|---|
| array `size, get, set, less, swap, mark, range, pointer, extent, peek, to_list` | `Len, Get, Set, Less, Swap, Mark, Range, Pointer, Extent, Peek, Values` |
| graph `size, label, weight, edges` | `Size, Label, Weight, Edges` (`[]algoviz.Edge` with `U`, `V`, `Weight`) |
| `for v in g.neighbors(u)` | `for v := range g.Neighbors(u)` (an `iter.Seq[int]`; each inspection is recorded just before the body sees it, on the `for` line) |
| `inspect, mark_node, mark_edge, set_weight` | `Inspect, MarkNode, MarkEdge, SetWeight` |
| `set_value(u, x)`, `set_value(u, None)` | `SetValue(u, x)`, `ClearValue(u)` |
| `label_edge(u, v, "3/5")`, `label_edge(u, v, None)` | `LabelEdge(u, v, "3/5")`, `ClearEdgeLabel(u, v)` |
| `add_node("C")`, `add_node("C", x, y)` | `AddNode("C")`, `AddNodeAt("C", x, y)` |
| `add_edge(u, v)`, `add_edge(u, v, 2.5)`, `remove_edge(u, v)` | `AddEdge(u, v)`, `AddEdge(u, v, 2.5)`, `RemoveEdge(u, v)` |
| grid `rows, cols, size, cell, row, col, is_wall` | `Rows, Cols, Size, Cell, Row, Col, IsWall` |
| `get, value, set, clear, mark, set_cell, mark_cell, set_text` | `Get, Value, Set, Clear, Mark, SetCell, MarkCell, SetText` |
| `get_real, real_value, set_real` | `GetReal, RealValue, SetReal` |
| `add_row()`, `add_row("label")`, `for c in grid.neighbors(cell)` | `AddRow()`, `AddRow("label")`, `for c := range grid.Neighbors(cell)` |
| `nodes.create(5)`, `create(5, "label")`, `create_keys([1, 2])` | `nodes.Create(5)`, `Create(5, "label")`, `CreateKeys([]int{1, 2})` (return `*algoviz.Node`) |
| `nodes.free(n)`, `pointer("cur", n)`, `pointer("cur", None)`, `drop("cur")` | `Free(n)`, `Pointer("cur", n)`, `Pointer("cur", nil)`, `Drop("cur")` |
| `n.value` (read), `n.value = 7`, `n.peek()`, `n.id` | `n.Value()`, `n.SetValue(7)`, `n.Peek()`, `n.ID()` |
| `n.next`, `n.next = m`, `n.child("a")`, `n.set_child("a", m)` | `n.Next()`, `n.SetNext(m)`, `n.Child("a")`, `n.SetChild("a", m)` (also `Prev`, `Left`, `Right`, `Parent`); a missing link is `nil` |
| `mark, note, colour, key, peek_key, keys, set_keys, key_count` | `Mark, Note, Colour, Key, PeekKey, Keys, SetKeys, KeyCount` |
| `set_children, child_count, child_at, children` | `SetChildren, ChildCount, ChildAt, Children` |
| buckets `count, size, probe, key, peek_key, value, set_value, remove, mark, resize` | `Count, Size, Probe, Key, PeekKey, Value, SetValue, Remove, Mark, Resize` |
| `put(b, k)`, `put(b, k, v)`, `put(b, k, label=s)`, `put(b, k, v, s)` | `Put(b, k)`, `PutValue(b, k, v)`, `PutLabelled(b, k, s)`, `PutValueLabelled(b, k, v, s)` |
| plane `x_min, x_max, y_min, y_max, x, y` | `XMin, XMax, YMin, YMax, X, Y` |
| `set_field(cols, rows, f, relief)`, with `lo=`, `hi=` | `SetField(cols, rows, f, relief)`, `SetFieldScale(cols, rows, f, relief, lo, hi)`; `f` is `func(x, y float64) float64` |
| `add(x, y)`, `add(x, y, "label", "diamond")`, `add(x, y, None, "diamond")` | `Add(x, y)`, `AddPoint(x, y, "label", "diamond")`, `AddPoint(x, y, nil, "diamond")` |
| `move, remove, remove_all, mark, mark_all, probe, pair, extend` | `Move, Remove, RemoveAll, Mark, MarkAll, Probe, Pair, Extend` |
| `group(p, 2)`, `group(p, None)` | `Group(p, 2)`, `Ungroup(p)` |
| `path(name, pts, closed, state)`, `fill=True` | `Path(name, pts, closed, state)` with `pts` a `[][2]float64` and `state` a string or nil; `FilledPath(name, pts, state)` |
| plot `add(series, x, y)`, `reference(name, y)`, `reference(name, None)` | `Add(series, x, y)`, `Reference(name, y)`, `ClearReference(name)` |
| net `set_weights, activate, error, clear` | `SetWeights(layer, [][]float64, []float64)`, `Activate`, `Error`, `Clear` |
| text `size, get, peek, to_string, equal, align, append` | `Len, Get, Peek, String, Equal, Align, Append` (characters are `byte`s) |
| `splice(i, n, s)`, `set(i, c)`, `insert(i, s)`, `remove(i)`, `remove(i, n)`, `clear()` | `Splice(i, n, s)`, `Set(i, c)`, `Insert(i, s)`, `Remove(i, 1)`, `Remove(i, n)`, `Clear()` |
| pegs `count, height, top, move` | `Count, Height, Top, Move` |
| queue `push, pop, front, size, empty` | `Push, Pop, Front, Len, Empty` |
| stack `push, pop, top`; list `append, get, to_list` | `Push, Pop, Top`; `Append, Get, Values` |
| priority queue `push(v, p), pop, min_priority` | `Push(v, p), Pop, MinPriority` (and `Front`) |

The sequences are generic: `t.Queue` returns a `*algoviz.Queue[int]` and `t.SymbolQueue` a
`*algoviz.Queue[string]`, with the same methods; likewise `Stack`, `List` and `PriorityQueue`.
The priority queue breaks ties by smaller value, then earlier push, as in every language.

### Prng and fmath

| Python | Go |
|---|---|
| `Prng(seed)` | `algoviz.NewPrng(uint64(input.Get("seed").Int()))` |
| `next_u64, next_int(n), next_double, next_gaussian` | `NextU64, NextInt(n), NextDouble, NextGaussian` |
| `prng.shuffle(items)` | `algoviz.Shuffle(prng, items)` for a slice, or `prng.Shuffle(n, swap)` |
| `fmath.exp`, `log`, `sin`, `cos`, `tanh`, `sigmoid`, `PI` | `fmath.Exp`, `Log`, `Sin`, `Cos`, `Tanh`, `Sigmoid`, `Pi` (`import "algoviz/fmath"`) |

## What the Go tracer writes

- **Lines.** Each event's `line` is found by walking up the call stack (`runtime.Callers`) to the
  first function outside package `algoviz`: the topic's own call. Inspections from `Neighbors`
  carry the line of the `for` statement, which `Neighbors` notes when it is called (Go attributes
  an iterator's frame to the loop body instead).
- **Keys** come in the same order as Python's (the order of the trace specification's tables),
  then `line`. The header is `{"trace":1,"topic":...,"input":...,"lang":"go"}`.
- **Integers** (`int`, and integers from the input) are written as integers.
- **Reals** (`float64`) are written in the shortest form that reads back as the same number. A
  whole number below 10^16 is written as an integer (`3`, `0`, `-0`), as C++ and JavaScript write
  it; this matches the golden traces wherever Python holds the value as an int (counts, plot x
  values, distances). Other numbers are written as Python's `repr` writes them: `0.25`,
  `0.30000000000000004`, `1e-05`, `2.6881171418161356e+43`. NaN and infinities panic: a trace
  holds only finite numbers. Numbers echoed from the input (graph weights, grid values, node
  positions) keep the input's form.
- **Strings** are written as UTF-8, with `"`, `\`, `\n`, `\r`, `\t`, `\b`, `\f` escaped and other
  control characters as `\u00XX`, as Python's `json.dumps(ensure_ascii=False)` writes them.
- **Lists**: a nil slice is written `[]`, never `null`; only a nil interface (or `nil` given for a
  nullable argument) is `null`. `t.Net` is the exception that follows Python: nil names are `null`.
- **Maps** given to `Set` are written with their keys sorted. Use `algoviz.Object` to choose the order.

The comparison in `tools/algoviz.py check` is numeric, so `3` and `3.0` agree; with the rules above
most Go traces are byte for byte the golden trace after canonicalisation.

## Porting pitfalls

Most of these do not fail: the port runs and writes a trace whose numbers, or whose order of
events, quietly differ from Python's. Check every port for constant folding, fused multiply-add,
`/` and `%` on negative numbers, map iteration, and ties in a minimum, a maximum or a sort.

**Floating point: no fused multiply-add.** Go may compile `x*y + z` into one FMA instruction, which
rounds once instead of twice and changes the last digit. It does so on arm64 (Apple silicon),
ppc64le and s390x, and on amd64 built with `GOAMD64=v3`. `tools/algoviz.py` builds with
`-gcflags=algoviz/...=-d=fmahash=n`, which turns fusion off in our packages on every platform, so
topics are written naturally. If you build otherwise (an IDE, a benchmark), the fusion can come
back; `fmath` itself is written with explicit `float64(x*y) + z` conversions, which forbid fusion,
so its vectors pass however it is built. Never use `math.Exp`, `math.Log`, `math.Sin`, `math.Cos`,
`math.Tanh`, `math.Pow` or `math.Hypot` in anything that feeds a trace: use `fmath`, or write `x*x`.
`math.Sqrt`, `math.Floor`, `math.Ceil`, `math.Abs`, `min` and `max` are exact.

**Constant expressions are computed exactly.** Go evaluates arithmetic on untyped constants at
compile time with exact arithmetic and rounds only the result; Python, C++ and Java, and Go
itself at run time, round after every operation. Nothing fails, but the last digit moves:

```go
const damping = 0.85
x := 1 - damping          // 0.15; Python's 1 - 0.85 is 0.15000000000000002
y := fmath.Pi * 5 / 6 * r // fmath.Pi*5/6 is folded to 2.617993877991494; Python: 2.6179938779914944
```

Declare a real constant that takes part in arithmetic as a variable (`var damping = 0.85`, or a
local `pi := fmath.Pi`) so that each operation rounds at run time, or order the expression so that
a variable comes first (`r * fmath.Pi * 5 / 6` multiplies `r` first, as Python does). Integer
constants are exact in every language and need nothing.

**Integer division and remainder truncate toward zero** in Go (and C++, C#, Java); Python's `//`
and `%` floor. `-7 / 2` is `-3` in Go and `-7 // 2` is `-4` in Python; `-7 % 3` is `-1` against `2`.
Where an operand can be negative, port from the C++ or Java version, which already deals with it;
Python's `-n % w`, for example, is `(w - n%w) % w` when `n` is not negative.

**`int` is 64 bits.** C++, C# and Java use 32-bit `int`, Python is unbounded. A topic that relies
on wrapping (hashes, checksums, linear congruential generators) must say so with a sized unsigned
type: `uint32` (C++ `uint32_t`, Python `& 0xFFFFFFFF`) or `uint64`. Shifts of signed integers are
arithmetic, of unsigned ones logical. A constant expression that overflows is a compile error, so
write `h = h*16777619` on a `uint32` variable, not on a constant. `int(f)` truncates toward zero,
as Python's `int()` and C++'s cast do; for floor use `math.Floor`.

**Rounding.** Round as the other ports do, usually `math.Floor(x + 0.5)`. Go's `math.Round` rounds
halves away from zero and Python's `round` rounds them to even (`math.RoundToEven`).

**Map iteration order is random** in Go, deliberately different on every run. Never range over a
map to produce events, notes or any order the trace depends on. Keep a slice in insertion order
(as Python's dicts are ordered), or sort the keys. Maps are fine for lookups.

**Sorting.** `sort.Slice` and `slices.SortFunc` are not stable; Python's `sorted` and `list.sort`
are. Use `slices.SortStableFunc` (or `sort.SliceStable`) with the same key as the Python, and the
same tie-breaking as the other ports (`slices.SortStableFunc(xs, func(a, b T) int { return
cmp.Compare(a.cost, b.cost) })` for Java's `Comparator.comparingDouble`). Strings compare by bytes,
which for ASCII (and for UTF-8 in general) is the order of character codes, as in Python.

**Ties in a minimum or maximum.** Python's `min` and `max`, with or without `key=`, return the
first of several equal extremes, as `slices.MinFunc` and `slices.MaxFunc` do. In a hand-written
loop, replace the best only on a strict improvement (`<` for a minimum, `>` for a maximum); `<=`
picks the last one and changes the trace.

**Text in notes must match Python's character for character.** `fmt.Sprint` is not Python's `str`:
a float prints `3` or `1.234567e+06` where Python prints `3.0` or `1234567.0`, a bool `true` where
Python prints `True`, a slice `[1 2]` where Python prints `[1, 2]`. Build notes from integers with
`strconv.Itoa` or `%d`, format reals with the same fixed precision as the Python (`%.2f`), as
the other ports do, and write lists with a small helper that joins the items with `", "`.

**Strings are bytes.** `len(s)` and `s[i]` count bytes, which is right for the printable ASCII that
texts, labels and symbols use. Non-ASCII captions (`∞`, `→`, `·`) are fine to pass and concatenate;
do not index into them. `Text.Get` and `Peek` return a `byte`: compare with `'a'`, and convert with
`string(c)` or `s[i:i+1]`.

**Slices share their backing arrays.** `kids := stack[len(stack)-k:]` followed by an `append` to
`stack` can overwrite `kids`; take `slices.Clone` where the Python makes a copy (`list(x)`,
`x[:]`, `x.copy()`, slicing) and where C++ copies a vector by assigning it (`seen = loads`). A Go
assignment of a slice copies nothing.

**Evaluation order.** Go evaluates calls in an expression left to right, so
`max(dp.Get(i-1, j), dp.Get(i, j-1))` is well defined; keep one traced call per statement anyway,
as the C++ must, so that the lines highlighted in each language correspond.

**Errors are panics.** A topic signals an impossible input with `panic("...")`, as the others
throw; the runner reports it with the topic and input and exits non-zero. Go has no exceptions to
catch, so a topic never recovers from the tracer's own panics (misuse of the API). Where the
Python catches its own exception (a parser that backtracks on a syntax error), panic with a value
of a topic-local type and recover only that type in a small helper, panicking again with anything
else.

**Prng and randomness.** Only `algoviz.Prng`; never `math/rand`. `NextInt(bound)` is
`next_u64 % bound`, and `bound` must be at least 1. Convert the seed with
`uint64(input.Get("seed").Int())`.

**Neighbour loops.** `for v := range g.Neighbors(u)` records each inspection as the loop reaches
it, so a `break` stops the inspections, as in the other languages. Do not collect the neighbours
first (that would record them all up front).

**Untraced reads are explicit.** `Peek`, `Value` (grid), `RealValue`, `Values`, `Label`, `Weight`
and `Edges` record nothing; `Get`, `Less`, `Key`, `Value()` on a node record a read. Use the same
one as the reference implementation, or the trace gains or loses events.

**gofmt.** CI fails on unformatted files: run `gofmt -w impl/go` before committing.

## Porting notes

Smaller points found while porting the catalogue, by theme. Many topics were ported from the Java
or C++ version, so some notes say how a Java or C++ idiom maps to Go; Python stays the reference.

### Numbers

- 32-bit hash mixing (Java's `h >>> 16`, `h *= 0x85EBCA6B`, `x + 0x9E3779B9`) is `uint32`
  arithmetic throughout, converted with `int(h)` at the end, which gives the non-negative value that
  Python's `& 0xFFFFFFFF` gives. Java's `>>>` is Go's `>>` on an unsigned type. A Java hex literal
  such as `0x9E3779B9` is a negative `int` there; in Go it is simply a `uint32` constant.
- Java's `long` is Go's `int`. Where Java casts a value to `(int)` and Python keeps it unbounded,
  keep Go's 64-bit `int`: it matches Python.
- `PriorityQueue.Push` priorities, `MinPriority`, `SetFieldScale` bounds and plane coordinates are
  `float64`: an `int` variable needs `float64(n)` (an untyped constant converts by itself).

### Slices and maps

- A slice that a helper appends to or deletes from must be passed as `*[]T` (or returned): the
  caller's slice keeps its old length, and an `append` may move the data elsewhere. The same holds
  for a list that two structures share by reference (the `npl` vector of a leftist heap, timsort's
  run stack): hold a `*[]int`, or keep it in one struct field.
- Python and Java list operations: `xs.insert(0, x)` is `slices.Insert(xs, 0, x)`;
  `del xs[i]` is `slices.Delete(xs, i, i+1)`; `xs.remove(x)` is `slices.Index` then
  `slices.Delete`, keeping the branch for "not found"; reversing a sub-range in place is
  `slices.Reverse(xs[i:j])`; growing a list on demand (C++ `resize(id + 1)`) is an `append` loop.
- Sorted distinct values (Python's `sorted(set(xs))`, Java's `TreeSet`): `slices.Sort(xs)` then
  `xs = slices.Compact(xs)`. For the characters of a string, do the same on `[]byte(s)`.
- Slices are not comparable, so they cannot be map keys. Key by a comparable struct or array
  (`[2]int`), or by a string such as `fmt.Sprint(path)`. Such maps are for lookups only; never
  range over them (the order is random).

### Missing values

- A nullable number (Python `None`, Java `Integer`) is a value and a flag: return `(int, bool)`, or
  keep `nextBound int` beside `hasNextBound bool`; a nullable cache of reals is a `[]float64` with
  a `[]bool` beside it.
- A result that may be `None` as distinct from an empty list returns `([]int, bool)`.
- A label that is a string or `None` is a `var label any`, set to the string in an `if`; a
  structure that may be absent is a nil `*algoviz.Plane` or `*algoviz.Grid`.

### Strings and characters

- `go vet` rejects `string(n)` for an integer `n`: write `string(rune(n))`. A one-character string
  from a byte is `s[i:i+1]`.
- Python's `ord(ch)` over a text is `for _, ch := range text` with `uint32(ch)` (or `int(ch)`),
  which iterates over code points; iterating bytes matches only for ASCII. To find a position in
  a sequence of non-ASCII symbols (arrows, `·`), keep it as a `[]string` and use `slices.Index`.
- Python's `s.split()` is `strings.Fields(s)`; `s.split(" ")` is `strings.Split(s, " ")`, which
  keeps empty strings as Python does (Java's `split` drops trailing ones).

### Traced calls

- Default arguments of the C++ or Java API are explicit in Go: `plane.path(name, pts)` is
  `Path(name, pts, false, nil)`; `plane.add(x, y, label)` is `AddPoint(x, y, label, "dot")`. An
  empty path, which removes the line, is `Path(name, nil, false, nil)`: it writes `[]`.
- A plane or grid spec that the topic builds itself (rather than reading from the input) can be
  written as JSON text and parsed with `algoviz.MustParseJSON`, formatting reals with
  `strconv.FormatFloat(x, 'g', -1, 64)`.
- A traced read whose result is not used (`directory.Get(d, 0)`) stays as a bare call: removing it
  removes an event.
- Go has no conditional expression. Where a ternary chooses a traced call's argument, compute the
  argument in an `if` first, then make the call once.

### Names and types

- Go keywords (`select`, `type`, `range`, `func`, `map`, `go`, `default`) cannot be identifiers:
  rename the function (`selectKth`), but keep the traced name (`t.Enter("select", ...)`).
- Do not shadow builtins such as `error`, `clear`, `close`, `real`, `min`, `max`, `len` or `new`:
  rename the local (`errorTerm`, `clearMarks`).
- Unexported constants share the package's namespace with locals: a local `start` hides a
  constant `start` ported from Java's `START`. Give one of them a fuller name (`startCol`).
- Java records and pairs returned from a method are Go multiple return values. An abstract base
  class is an interface, with an embedded struct for shared fields; `instanceof` is a type switch
  or a type assertion (`m.(*leaf)`). Nested classes become unexported types with distinct names.

### Linting

`go vet` runs in CI. `golangci-lint` is not part of CI and the tree is not clean under it, but its
findings in new code are worth fixing: use a tagged `switch x` instead of an `if x == a ... else
if x == b` chain (QF1003), write `!a || !b` for `!(a && b)` (QF1001), and leave out unexported
helpers that nothing calls (`unused`), such as accessors the Java version keeps but no topic code
uses. By default it shows three findings of a kind; `--max-same-issues 0
--max-issues-per-linter 0` shows them all.
