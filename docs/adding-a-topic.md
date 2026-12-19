# Adding a topic

A topic is one algorithm or data structure. It is finished when it meets the definition of
done in the [roadmap](../ROADMAP.md#8-definition-of-done-for-a-topic). This page is the
procedure and the rules.

## Steps

1. **Scaffold.** `tools/new_topic.py sorting/bubble-sort "Bubble sort" --module D --tier 1`
   creates the catalog entry, with all eight languages in its `sources`, and a stub in Python, C++,
   C#, Java, TypeScript, Go, Rust and C. Use the id listed for the topic in `catalog/modules.json`.
2. **Write the Python implementation first.** It is the reference.
3. **Write inputs.** Each `catalog/<id>/inputs/<name>.json` is one preset, listed in
   `topic.json`. Choose inputs that teach: a typical case, the worst case, an awkward case.
   Keep them small enough to watch (roughly 8 to 24 elements, up to a few hundred events).
4. **Test Python against an oracle** in `impl/python/tests/`: the standard library, or a
   deliberately different, obviously correct implementation. Use Hypothesis.
5. **Add a fuzz generator** in `impl/python/fuzzing/<module>.py`.
6. **Record the golden traces:** `tools/algoviz.py record <id>`. Read one. Does the sequence
   of events tell the story of the algorithm?
7. **Port to the other seven languages**, keeping the traced operations in the same order as
   the Python: C++, C# and Java, then TypeScript, Go, Rust and C, each by its own page
   ([TypeScript](lang-typescript.md), [Go](lang-go.md), [Rust](lang-rust.md), [C](lang-c.md)).
   A topic is not finished until all eight are written; see [Porting a topic](#porting-a-topic).
8. **Check:** `tools/algoviz.py check <id>` and `tools/algoviz.py fuzz <id>` must pass for
   all eight languages.
9. **Write the lesson** in `catalog/<id>/lesson.md`: the idea, why it works (the invariant),
   cost, pitfalls, in practice. Refer to what the reader can see on screen.
10. **Watch it.** Build the site and play every input in every language tab.

## Rules for implementations

**It is teaching code.** A reader should be able to follow it with the textbook open.
Prefer clear names and the standard formulation over cleverness.

**Every version must do the same traced operations in the same order.** Everything
between traced operations is free: write each language idiomatically.

**Traced calls are made from the topic's own file.** The tracer records the line number of
the call, and the code panel highlights that line.

**One traced call per expression in C++.** C++ does not fix the order in which function
arguments and operands are evaluated, so `std::max(dp.get(i - 1, j), dp.get(i, j - 1))` may
record its two reads in either order. Read into named locals first, one statement each, and
do the same in the other languages so the lines correspond.

**Be deterministic.**

- Randomness comes only from the tracer library's `Prng`.
- Never iterate over a hash map or hash set in traced code.
- Graph neighbours come in input order; do not sort or reorder them.
- Break ties explicitly and identically in every language.

**Keep instrumentation light.** Reads, writes, comparisons, swaps, pushes and pops are
recorded by the traced structures themselves. Add `mark`, `range`, `pointer`, `enter`/`exit`
and `note` only where they make the picture clearer. If a line exists only to annotate, it
should be a single call.

**The entry point is `run(input, tracer)`.** It builds the traced structures from the input
and calls the algorithm. Keep it at the bottom of the file.

## The tracer API

The same operations exist in every language, named in that language's style. The tables below give
Python, C++, C# and Java. TypeScript, Go, Rust and C have the same operations; each has its own page
with the complete API (see [The newer languages](#the-newer-languages)).

### Tracer

| Python | C++ | C# | Java |
|---|---|---|---|
| `t.array("a", values)` | `t.array("a", json)` | `t.Array("a", json)` | `t.array("a", json)` |
| `t.graph("g", spec)` | `t.graph("g", json)` | `t.Graph("g", json)` | `t.graph("g", json)` |
| `t.queue("q", of="g")` | `t.queue("q", "g")` | `t.Queue("q", of: "g")` | `t.queue("q", "g")` |
| `t.stack("s")` | `t.stack("s")` | `t.Stack("s")` | `t.stack("s")` |
| `t.symbol_stack("ops")` | `t.symbol_stack("ops")` | `t.SymbolStack("ops")` | `t.symbolStack("ops")` |
| `t.symbol_queue("ready")` | `t.symbol_queue("ready")` | `t.SymbolQueue("ready")` | `t.symbolQueue("ready")` |
| `t.symbol_list("words")` | `t.symbol_list("words")` | `t.SymbolList("words")` | `t.symbolList("words")` |
| `t.symbol_priority_queue("jobs")` | `t.symbol_priority_queue("jobs")` | `t.SymbolPriorityQueue("jobs")` | `t.symbolPriorityQueue("jobs")` |
| `t.priority_queue("pq")` | `t.priority_queue("pq")` | `t.PriorityQueue("pq")` | `t.priorityQueue("pq")` |
| `t.list("order", of="g")` | `t.list("order", "g")` | `t.List("order", of: "g")` | `t.list("order", "g")` |
| `t.enter("sort", lo=lo, hi=hi)` | `t.enter("sort", {{"lo", lo}, {"hi", hi}})` | `t.Enter("sort", [("lo", lo), ("hi", hi)])` | `t.enter("sort", "lo", lo, "hi", hi)` |
| `t.exit()` | `t.exit()` | `t.Exit()` | `t.exit()` |
| `t.set("target", 7)` | `t.set("target", 7)` | `t.Set("target", 7)` | `t.set("target", 7)` |
| `t.note("text")` | `t.note("text")` | `t.Note("text")` | `t.note("text")` |
| `t.legend("done", "Alive")` | `t.legend("done", "Alive")` | `t.Legend("done", "Alive")` | `t.legend("done", "Alive")` |

`legend` gives a mark state a name of the topic's own: the legend then says "Alive" where it
would say "Final", and captions read "Cell (2, 3): alive". Call it at the start of `run`, once
per state, when the standard names (Being examined, Discovered, Processed, Final, Answer, In
the tree, Pivot, Target, Ruled out) would mislead, as in a simulation or a cache. A state used
only to colour plane paths appears in the legend once it has been named this way.
`of` names the graph whose node labels a queue's values refer to, so the panel shows `B`
rather than `1`. Queues, stacks and lists hold integers; the `symbol_` kinds hold short strings
instead: `symbol_stack` the operators of an expression parser or the open brackets of a matcher,
`symbol_queue` the names of processes waiting to run, `symbol_list` words in the order they were
found, `symbol_priority_queue` jobs by deadline. They have the same methods as their integer
counterparts (below), taking and returning strings. A priority queue of strings breaks ties by
character code (ordinal order), so keep the strings to printable ASCII. In Python the ordinary
`queue`, `list` and `priority_queue` also take strings; the `symbol_` names exist so the
languages read alike. `Tracer.none()` (`Tracer.None()` in C#) records nothing; use it in tests.

### Array

An array of integers. Methods, in Python spelling; C# capitalizes them, and uses `Length`
for the size.

| Method | Records | Returns |
|---|---|---|
| `a.size()` | nothing | the length |
| `a.get(i)` | a read | the value |
| `a.set(i, value)` | a write | |
| `a.less(i, j)` | a comparison | whether `a[i] < a[j]` |
| `a.swap(i, j)` | a swap | |
| `a.mark(i, state)` | a persistent mark | |
| `a.range(name, lo, hi)` | a named inclusive range; `lo > hi` removes it | |
| `a.pointer(name, i)` | a named index pointer; `-1` removes it | |
| `a.extent(size, capacity)` | how much is in use: slots from `size` on are drawn empty, slots from `capacity` on not at all; a `set` into the first empty slot fills it | |
| `a.peek(i)` | nothing | the value |

`t.labelled_array("counts", values, labels)` (C# `LabelledArray`, Java `labelledArray`, with a
list of strings; C++ `t.labelled_array("counts", values, {"a", "b"})`) gives each element a short
name, drawn under its bar in place of the index: a histogram's bins, the letters counted by a
counting sort, a list of words. Captions give both, as `counts[2] (c) = 5`. A name belongs to its
element: `swap` carries it along and `set` keeps it.

`t.array("a", values, "heap")` (`layout="heap"` in Python) also draws the array as the
binary tree a heap stores in it: element `i` over elements `2i+1` and `2i+2`. Keep a range
named `heap` over the part of the array that is the heap, and only that part is in the tree
(`sorting/heapsort` does this).

Bars outside every named range are dimmed, so a range is the way to show "the part being
worked on". Create a second array (for example a merge buffer) with another call to
`t.array` and a different id; it appears below the first.

### Graph

Built from the standard input shape (see the trace specification). Nodes are numbered from 0.
An edge may join a node to itself, as in an automaton that stays in a state on some letter: it
is drawn as a small ring on the side of the node away from the middle of the graph.

| Method | Records | Returns |
|---|---|---|
| `g.size()` | nothing | the number of nodes |
| `g.neighbors(u)` | an edge inspection as each neighbour is produced | neighbours in input order |
| `g.inspect(u, v)` | an edge inspection, for algorithms that walk the edge list | |
| `g.weight(u, v)` | nothing | the edge weight (1 if the input gives none) |
| `g.edges()` | nothing | all edges in input order: `(u, v, weight)` tuples in Python and C#, `Edge` with `u`, `v`, `weight` in C++ and Java |
| `g.label(u)` | nothing | the node's label |
| `g.mark_node(u, state)` | a persistent mark | |
| `g.mark_edge(u, v, state)` | a persistent mark | |
| `g.set_value(u, x)` | the number shown beside the node | |
| `g.set_weight(u, v, w)` | a new weight, which `weight()` and `edges()` then return (both ways if undirected) | |
| `g.label_edge(u, v, text)` | text such as `"3/5"` shown on the edge in place of its weight; `None` clears it (C++: `g.clear_edge_label(u, v)`) | |

C# uses `g.Size`, `g.Edges`, `MarkNode`, `MarkEdge`, `SetValue`; Java uses `markNode`,
`markEdge`, `setValue`.

**A graph that grows.** A graph can start with some nodes, or with none, and gain nodes and edges
as the algorithm runs, as a commit history, an object store or a build graph does. Do not draw the
future in advance and grey it out: add it when it is made.

| Operation | Python | C++ | C# | Java |
|---|---|---|---|---|
| An empty graph | `t.empty_graph("g", True)` | `t.empty_graph("g", true)` | `t.EmptyGraph("g", true)` | `t.emptyGraph("g", true)` |
| Add a node, get its number | `g.add_node("C")`, `g.add_node("C", x, y)` | `g.add_node("C")`, `g.add_node("C", x, y)` | `g.AddNode("C")`, `g.AddNode("C", x, y)` | `g.addNode("C")`, `g.addNode("C", x, y)` |
| Add an edge | `g.add_edge(u, v)`, `g.add_edge(u, v, 2.5)` | `g.add_edge(u, v)`, `g.add_edge(u, v, 2.5)` | `g.AddEdge(u, v)`, `g.AddEdge(u, v, 2.5)` | `g.addEdge(u, v)`, `g.addEdge(u, v, 2.5)` |
| Remove an edge | `g.remove_edge(u, v)` | `g.remove_edge(u, v)` | `g.RemoveEdge(u, v)` | `g.removeEdge(u, v)` |

New nodes are numbered on from the last; a new edge comes after all the others in `neighbors`
and `edges()`. The player lays the graph out once, as it ends up, so nothing on screen moves when
a node arrives: each node and edge appears when it is added, and an edge shrinks away when it is
removed. `x` and `y` are optional hints, as in the input shape.

**Layers.** A directed graph that flows one way, such as a commit history, a build graph or a
data-flow graph, reads best in layers: pass a layout, `t.graph("g", spec, layout="layers")` in
Python, `t.graph("g", spec, "layers")` in C++, C# and Java, or as the last argument of
`empty_graph` (`EmptyGraph("g", true, "layers")`, `emptyGraph("g", true, "layers")`). The value
says which way the edges point: `"layers"` left to right, `"layers-down"` top to bottom,
`"layers-left"` right to left, `"layers-up"` bottom to top. A commit points to its parent, so a
history with time running left to right is `"layers-left"`. Each node goes in a layer after
every node that points to it, the order within a layer is chosen to avoid crossings, and nodes
that carry `x` and `y` keep them.

### Grid

A rectangle of integer cells. `t.grid("grid", spec)` builds one from the standard input shape:
a map (`{"cells": ["..#.", "...."]}`, `#` is a wall) or a table (`{"values": [[...]]}`).
`t.table("dp", row_labels, col_labels)` makes an empty table with one row and column per
label; cells show nothing until they are set.

| Method | Records | Returns |
|---|---|---|
| `g.rows()`, `g.cols()`, `g.size()` | nothing | dimensions; `size` is the number of cells |
| `g.cell(r, c)`, `g.row(cell)`, `g.col(cell)` | nothing | a cell as one number (`r * cols + c`) and back |
| `g.is_wall(r, c)` | nothing | |
| `g.neighbors(cell)` | an inspection as each neighbour is produced | open cells above, right, below, left, in that order, as cell numbers |
| `g.get(r, c)` | a read | the value (0 if never set) |
| `g.value(r, c)` | nothing | the value |
| `g.set(r, c, value)` | a write | |
| `g.mark(r, c, state)` | a persistent mark | |
| `g.set_cell(cell, value)`, `g.mark_cell(cell, state)` | as `set` and `mark` | |
| `g.get_real(r, c)`, `g.real_value(r, c)`, `g.set_real(r, c, value)` | as `get`, `value`, `set` | for cells that hold real numbers; a cell shows two or three significant figures and the caption the full value |
| `g.clear(r, c)` | a write that leaves the cell empty | the value then reads as 0 |
| `g.set_text(r, c, text)` | a write that shows a short text in the cell, such as `∞`, `T`, `F` or an arrow | the value then reads as 0; keep the topic's own record of what the text means |
| `g.add_row(label)` / `g.add_row()` | adds an empty row at the bottom and returns its index; a table made with `row_labels` (which may be `[]`) takes a label, one without row labels takes none | lets a log, an output table or a parser chart grow instead of being sized in advance; C# `AddRow`, Java `addRow` |

C# uses properties `Rows`, `Cols`, `Size` and `GetReal`, `RealValue`, `SetReal`, `SetText`; Java uses `isWall`,
`setCell`, `markCell`, `getReal`, `realValue`, `setReal`, `setText`. Floyd-Warshall fills the cells
it has no route for yet with `∞`. A table's initial `values` may hold real
numbers; read them with `get_real`. Pass
`of="grid"` to a queue or priority queue of cell numbers and its panel shows `(r, c)`.

### Linked nodes

Separately allocated nodes joined by named links, for linked lists and trees.
`t.nodes("list", "list")` draws them in a row following `next`; `t.nodes("tree", "tree")`
draws children below their parent.

| Operation | Python | C++ | C# | Java | Records |
|---|---|---|---|---|---|
| New node | `nodes.create(5)` | `nodes.create(5)` | `nodes.Create(5)` | `nodes.create(5)` | the node appearing |
| Read the value | `n.value` | `n->value()` | `n.Value()` | `n.value()` | a read (the node flashes) |
| Write the value | `n.value = 7` | `n->set_value(7)` | `n.SetValue(7)` | `n.setValue(7)` | a write |
| Value, untraced | `n.peek()` | `n->peek()` | `n.Peek()` | `n.peek()` | nothing |
| Follow a link | `n.next` | `n->next()` | `n.Next` | `n.next()` | nothing |
| Change a link | `n.next = m` | `n->set_next(m)` | `n.SetNext(m)` | `n.setNext(m)` | the link moving |
| Mark | `n.mark("done")` | `n->mark("done")` | `n.Mark("done")` | `n.mark("done")` | a persistent mark |
| Note | `n.note("h=2")` | `n->note("h=2")` | `n.Note("h=2")` | `n.note("h=2")` | a few characters beside the node; `""` removes them |
| Node of keys | `nodes.create_keys([10, 20])` | `nodes.create_keys({10, 20})` | `nodes.CreateKeys([10, 20])` | `nodes.createKeys(List.of(10, 20))` | a B-tree node: a box with a cell for each key |
| Keys | `n.key(i)`, `n.set_keys(list)` | `n->key(i)`, `n->set_keys(v)` | `n.Key(i)`, `n.SetKeys(list)` | `n.key(i)`, `n.setKeys(list)` | `key` is a traced read; untraced: `key_count()`, `peek_key(i)`, `keys()` |
| Ordered children | `n.set_children(list)` | `n->set_children(v)` | `n.SetChildren(list)` | `n.setChildren(list)` | replaces them all; untraced: `child_count()`, `child_at(i)`, `children()` |
| Colour | `n.colour("red")` | `n->colour("red")` | `n.Colour("red")` | `n.colour("red")` | paints the node `"red"` or `"black"`; `""` removes the paint |
| Release | `nodes.free(n)` | `nodes.free(n)` | `nodes.Free(n)` | `nodes.free(n)` | the node disappearing |
| Show a variable | `nodes.pointer("cur", n)` | same | `nodes.Pointer("cur", n)` | same | a tag under the node |
| Stop showing it | `nodes.drop("cur")` | same | `nodes.Drop("cur")` | same | the tag disappearing |

The built-in links are `next`, `prev`, `left`, `right` and `parent`, each with the getter and
setter shown for `next`. Any other link is `n.child("a")` and `n.set_child("a", m)`
(`Child`, `SetChild`, `setChild`): use it for tries and other nodes with many children,
which are drawn in order of field name. `create(value, label)` shows a string in the node
instead of the number.

Following a link records nothing, so a walk is shown by reading values or by moving a
pointer tag. Call `nodes.free` in every language, including the garbage-collected ones: it
is what removes the node from the picture. In C++ the pool owns the nodes and algorithms
hold plain `TracedNode*`.

### Buckets

The storage of a hash table: `t.buckets("table", 8)` makes eight empty buckets, drawn in a
row with each bucket's entries stacked beneath it. An entry has an integer key, an optional
integer value and an optional label shown in place of the key. Separate chaining puts
several entries in a bucket; open addressing puts at most one. Buckets are numbered 0, 1, 2, …
unless a third argument names them: `t.buckets("holes", 5, ["30", "31", "32", "33", "34"])`
heads each bucket with the value it stands for, in the picture and in captions (a resize goes
back to numbers).

| Method | Records | Returns |
|---|---|---|
| `b.count()` | nothing | the number of buckets (`Count` in C#) |
| `b.size(bucket)` | nothing | the number of entries in a bucket |
| `b.probe(bucket)` | the bucket being examined | |
| `b.key(bucket, i)` | a comparison with entry `i` | its key |
| `b.peek_key(bucket, i)`, `b.value(bucket, i)` | nothing | its key, its value |
| `b.put(bucket, key)`, `b.put(bucket, key, value)` | an entry added at the end of the bucket | |
| `b.set_value(bucket, i, value)` | a write | |
| `b.remove(bucket, i)` | the entry leaving | |
| `b.mark(bucket, state)` | a persistent mark on the bucket (`rejected` for a tombstone) | |
| `b.resize(count)` | the table replaced by `count` empty buckets | |

`put` takes a label as a last argument in every language (`label=` in Python and C#). The
hash function is ordinary code in the topic; show its result with `t.set`, as
`hashing/hash-table-chaining` does.

### Plane and plot

Points in two dimensions, for topics that search or fit over continuous space.
`t.plane("landscape", spec)` takes the standard plane shape (`x_min`, `x_max`, `y_min`,
`y_max`, optional axis labels). Points are numbered from 0 as they are added.

| Method | Records | Returns |
|---|---|---|
| `p.x_min()`, `p.x_max()`, `p.y_min()`, `p.y_max()` | nothing | the bounds (`XMin` and so on in C#) |
| `p.set_field(cols, rows, f, relief)` | the function `f(x, y)` sampled over the plane | |
| `p.add(x, y)` | a new point | its number |
| `p.x(point)`, `p.y(point)` | nothing | where the point is |
| `p.move(point, x, y)` | the point moving | |
| `p.remove(point)`, `p.remove_all(points)` | points leaving, in one step | |
| `p.mark(point, state)`, `p.mark_all(points, state)` | a persistent mark, in one step | |
| `p.group(point, group)` | the point joining a numbered group, shown as a colour | |
| `p.probe(point)` | an evaluation of the function at the point | |
| `p.pair(a, b)` | two points compared, measured or combined | |
| `p.path(name, points, closed, state)` | a named line through `(x, y)` positions | |
| `p.path(name, points, closed, state, fill)` | the same, with the region it encloses shaded in its colour (`fill=True` in Python, `fill: true` in C#) | |
| `p.extend(name, x, y)` | one more position on a named line | |

With `relief` true the field is drawn as a landscape and points sit on its surface;
otherwise it colours a flat chart. Colours are fitted to each field's own range, so a topic that
redraws its field (a density being estimated, a value function being learnt) should fix the
scale, so that a colour means the same thing in every frame: `p.set_field(cols, rows, f, relief,
lo=-1, hi=1)` in Python, `SetField(cols, rows, f, relief, lo: -1, hi: 1)` in C#, and two more
arguments, `lo` and `hi`, in C++ and Java.

A filled path shades a region: a circle of radius r around a point, a bounding box, a feasible
region. It is drawn faintly in its state's colour under the points, on a flat plane. When the
stage holds anything besides the plane (and its queues), the plane's id is shown above it, as a
table's is: name it for what it shows. `add` also takes a label and a shape (`"dot"` or
`"diamond"`). Use the batch forms when several points change for one reason, such as a
generation being replaced: the viewer should see one step, not twelve.

`t.plot("fitness", ["best", "mean"], "generation", "fitness")` makes a line chart, and
`chart.add("best", x, y)` adds a point to a series. The vertical axis fits the data, unless the
chart is made with options:

| Option | Python | C++ | C# | Java |
|---|---|---|---|---|
| Logarithmic | `log_y=True` | `{.log_y = true}` | `logY: true` | `new PlotOptions().logY()` |
| Fixed range | `y_range=(0, 1)` | `{.y_min = 0, .y_max = 1}` | `yMin: 0, yMax: 1` | `new PlotOptions().yRange(0, 1)` |
| Step functions | `steps=["queue"]` | `{.steps = {"queue"}}` | `steps: ["queue"]` | `new PlotOptions().steps("queue")` |

In C++ the options are a `PlotOptions` given after the two labels; in Java a `PlotOptions` is the
fifth argument; in Python and C# they are named arguments. A step series stays level until its
next point, as a queue length or a count does. `chart.reference("target", 0.9)` draws a named
horizontal line across the chart, such as a threshold or a target, and moves it if it is called
again; `chart.reference("target", None)` removes it (C# `Reference(name, null)`, C++ and Java
`clear_reference(name)`, `clearReference(name)`). Do not fake one with a two-point series.

Anything that feeds a trace must be computed identically in every language. Use `fmath`
for `exp`, `log`, `sin`, `cos`, `tanh` and `sigmoid`, write sums and products in the same
order everywhere, and take random numbers only from `Prng`.

### Text

`t.text("text", "ABRACADABRA")` is a string, drawn as a row of character tiles. Use only
printable ASCII, so that positions mean the same in every language.

| Method | Records | Returns |
|---|---|---|
| `s.size()` | nothing | the length |
| `s.get(i)` | a read | the character |
| `s.peek(i)` | nothing | the character |
| `s.equal(i, other, j)` | a comparison of `s[i]` with `other[j]`; `other` may be `s` itself | whether they are the same |
| `s.align(under, offset)` | this text slides to sit under `under`, its first character below position `offset` | |
| `s.append(text)` | characters added at the end | |
| `s.splice(i, count, text)` | a write: `count` characters from `i` are replaced by `text` | |
| `s.set(i, ch)`, `s.insert(i, text)`, `s.remove(i, count=1)`, `s.clear()` | a splice that replaces one character, inserts, removes or empties | |
| `s.mark(i, state)` | a persistent mark | |
| `s.range(name, lo, hi)` | a named inclusive range; `lo > hi` removes it | |
| `s.pointer(name, i)` | a named index pointer; `-1` removes it | |

A pattern that is searched for in a text is a second text, aligned under the first
(`strings/naive-pattern-matching`). For a table of numbers that belongs to a string, such
as a failure function, use a one-row table whose column labels are the characters.

A text that is edited as the algorithm runs, such as an output being built, a buffer or a
string being rewritten, uses the splice methods. Inserted characters arrive unmarked, the
marks of the others move with them, and the view keeps room for the longest the text ever is.
C# names these `Splice`, `Set`, `Insert`, `Remove` and `Clear`; Java's `remove` has a one- and
a two-argument form.
C# spells the length `s.Length`; C++ has `s.str()` and C# and Java `ToString()` for the
whole string, untraced (`to_string()` in Python).

### Pegs

`t.pegs("towers", ["A", "B", "C"], 4)` is three pegs with four discs on the first.
`p.move(source, target)` moves a top disc and refuses a move that puts a disc on a smaller
one; `p.top(peg)` is the size of a peg's top disc (0 if it is empty), `p.height(peg)` its
number of discs and `p.count()` the number of pegs. None of the three reads is recorded.

### Network

`t.net("network", [2, 4, 1], inputs, outputs)` draws a layered, fully connected neural
network. Unlike the other structures it holds nothing: the weights live in the topic's own
arrays, and the topic shows them.

| Method | Records |
|---|---|
| `n.set_weights(layer, weights, biases)` | the connections into `layer`; `weights[j][i]` runs from neuron `i` of the layer before to neuron `j` |
| `n.activate(layer, values)` | the outputs of a layer; pulses run forward along the weights |
| `n.error(layer, values)` | the error signal at a layer; pulses run backward |
| `n.clear()` | outputs and errors no longer shown |

### Skipping ahead

Training repeats the same steps thousands of times. `t.pause()` stops recording and
`t.resume()` starts it again; the algorithm runs on in between. Show the first repetition
in full, say in a `t.note` that the trace is skipping ahead, and after that record only a
summary every so often (`machine-learning/multilayer-perceptron` does this in `train`).
After a `resume`, show again anything that changed while nothing was recorded.

### Queue, stack, priority queue

| Method | Queue | Stack | Priority queue |
|---|---|---|---|
| `push(value)` | to the back | on top | `push(value, priority)` |
| `pop()` | from the front | from the top | the smallest priority |
| `empty()` (`IsEmpty`, `isEmpty()`) | yes | yes | yes |
| `size()` (`Count`) | yes | yes | yes |
| peek | `front()` | `top()` | `min_priority()` |

A list also has `get(i)` and, untraced, all its contents: `to_list()` in Python, `to_vector()` in C++,
`ToArray()` in C#, `toArray()` in Java (`toList()` for a list of strings).

The priority queue breaks ties by smaller value, then earlier push. That order is part of
the trace specification, so do not substitute a language's own heap in traced code.

A **list** (`t.list`) only grows: `append(value)`, `get(i)`, `size()`. Use it to show output
that accumulates, such as a visiting order or a topological order.

### States

`mark` calls take one of: `idle` (clear), `active`, `frontier`, `visited`, `done`, `path`,
`tree`, `pivot`, `target`, `rejected`. Their meanings are in the trace specification. Do not invent
new ones in a topic; propose an addition to the specification instead.

## Where things go

| What | Where |
|---|---|
| Catalog entry, inputs, golden traces, lesson | `catalog/<module>/<topic>/` |
| Python | `impl/python/topics/<module>/<topic>.py` |
| C++ | `impl/cpp/topics/<module>/<topic>.cpp` |
| C# | `impl/csharp/Topics/<Module>/<Topic>.cs` |
| Java | `impl/java/src/main/java/topics/<module>/<Topic>.java` |
| TypeScript | `impl/typescript/topics/<module>/<topic>.ts` (the id exactly, hyphens included) |
| Go, Rust, C | as their pages say: [Go](lang-go.md), [Rust](lang-rust.md), [C](lang-c.md) |
| Python oracle tests | `impl/python/tests/test_<module>.py` |
| Fuzz generators | `impl/python/fuzzing/<module>.py` |

Runners find topics by name, so no registry needs editing. In C++ the file registers itself
with `ALGOVIZ_TOPIC("<id>", run)`; in TypeScript the runner imports the file whose path is the id.
In every language adding a topic is adding its one file (and its line in `sources`): no shared
list is edited, so many topics can be added in parallel without conflicts.

## The newer languages

TypeScript, Go, Rust and C came after the first four languages, and every topic is in them too.
Each has a page with its tracer API, where a topic's file goes, how the runner finds it, and the
pitfalls of porting from Python:

| Language | Page | Library | Its own tests |
|---|---|---|---|
| TypeScript | [lang-typescript.md](lang-typescript.md) | `impl/typescript/algoviz/` | `cd impl/typescript && npm ci && npm test` |
| Go | [lang-go.md](lang-go.md) | `impl/go/` | see its page |
| Rust | [lang-rust.md](lang-rust.md) | `impl/rust/` | see its page |
| C | [lang-c.md](lang-c.md) | `impl/c/` | see its page |

In TypeScript the API is the Java one, in camelCase, with optional arguments as trailing
parameters and `null` for Python's `None`: `t.enter("sort", { lo, hi })`, `t.labelledArray(...)`,
`g.neighbors(u)` as a generator, `n.value` and `n.next` as properties as in Python, and plot options
as an object, `t.plot("c", series, "x", null, { logY: true, yRange: [0, 1], steps: ["q"] })`.

## Porting a topic

A port is one implementation of a topic in a language other than Python (step 7 above). The Python
is the reference and the golden traces are already recorded: never re-record them for a port.

1. **Read the Python, its golden trace and one other port.** The C++, C# or Java version shows how
   Python's conveniences (unbounded ints, `//`, tuples, `sorted` with a key) were made explicit.
2. **Write the file** where the language's page says, keeping the Python's functions, their order,
   their names (in the language's style) and the order of every traced call and every `Prng`
   draw. Put each traced call in its own statement, as in C++.
3. **Check its line in `sources`** in `catalog/<id>/topic.json`: `tools/new_topic.py` writes all
   eight, in the order python, cpp, csharp, java, typescript, go, rust, c.
4. **Check and fuzz:** `tools/algoviz.py check <id> --langs <language>` against the golden traces,
   then `tools/algoviz.py fuzz <id> --runs 100 --langs <language>` against Python on random inputs.
   Fix the port, never the golden trace.
5. **Read the source panel** on the topic's page: the highlighted line should be the one doing
   what the caption says.

The usual causes of a mismatch, in every language:

- **Integer overflow and signedness.** Python's ints are unbounded. Where Python multiplies or
  hashes, check the largest intermediate value: use 64-bit integers (C `int64_t`, Go `int64`,
  Rust `i64`), and `bigint` in TypeScript beyond 2^53. Unsigned arithmetic (C `unsigned`, Rust
  `u64`, Go `uint64`) wraps silently, and `a - b` of two unsigned values below zero is huge.
  Rust panics on overflow in debug builds: use `wrapping_*` where wrapping is meant.
- **Division and remainder of negative numbers.** Python floors (`-7 // 2 == -4`, `-7 % 3 == 2`);
  C, Go, Rust, Java and TypeScript truncate (`-3`, `-1`).
- **Float printing in strings.** A real formatted into a note or a label must read as Python's
  does: port the topic's own formatting function rather than `printf("%g")`, `{}` or `toFixed`.
  Traced numbers themselves are compared as numbers and may be printed in any exact form.
- **String escaping and encoding.** Traces are UTF-8 JSON: escape `"`, `\` and control
  characters, and write `∞` or `→` as UTF-8 (or `\u` escapes), not as bytes of another encoding.
  Strings are compared by character code, never by locale.
- **Map iteration order.** Go randomises map iteration on purpose, Rust's `HashMap` and C hash
  tables have no order, and TypeScript objects put integer-like keys first. Iterate over a slice
  or vector of keys in the order Python would, or use an ordered map.
- **Sorting.** Use a stable sort (Go `sort.SliceStable` or `slices.SortStableFunc`, Rust `sort_by`,
  TypeScript `Array.prototype.sort`) or, in C, which has none, break ties explicitly (`qsort` is
  not stable); with the same key and the same tie-break as the Python.
- **`Prng` and `fmath`.** Draw random numbers in the same order, one draw per statement, and use
  the library's `fmath` for `exp`, `log`, `sin`, `cos`, `tanh` and `sigmoid`. Never let the
  compiler fuse a multiply and an add (C is built with `-ffp-contract=off`; Go fuses `x*y + z` on
  some platforms unless the product is converted explicitly, `float64(x*y) + z`).
- **Evaluation order.** C, like C++, may evaluate function arguments and operands in either
  order: read each traced value into a local first. Go, Rust, Java, C# and TypeScript evaluate left
  to right, but keep one traced call per statement anyway, so that the lines correspond.

## Extending the trace vocabulary

If a topic needs a kind of event that does not exist: add it to `spec/trace-v1.md`, implement
it in every tracer library, teach the player's model (`web/player/src/model.ts`), the
narration (`narrate.ts`) and a scene or panel to draw it, and add a tracer test in each
language. Do this in a separate change from the topic that needs it.
