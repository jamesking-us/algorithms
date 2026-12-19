# Trace format, version 1

A trace records what one run of one implementation did. Every implementation, in every
language, emits the same format, and the web player renders it. The machine-readable
schema is [`trace-v1.schema.json`](trace-v1.schema.json).

## File layout

A trace is a [JSON Lines](https://jsonlines.org) file: one JSON object per line, UTF-8.

1. The first line is the **header**: `{"trace": 1, "topic": "...", "input": "...", "lang": "..."}`.
2. Every following line is an **event**: `{"op": "...", ..., "line": N}`.

`line` is the 1-based source line of the call that produced the event, in the topic's own
source file. It is captured automatically by the tracer library.

## Conformance

Two traces are **equivalent** when, after removing `lang` from the header and `line` from
every event, they have the same number of events and each pair of events is equal as JSON
values, with two relaxations:

- object key order is irrelevant;
- numbers compare equal when they differ by at most `1e-9` relative or absolute. `1` and
  `1.0` are the same number.

For a given topic and input, the implementations in all four languages must produce
equivalent traces. The reference trace is stored in `catalog/<topic>/golden/<input>.jsonl`.

## Determinism rules

- **Randomness** comes only from the tracer library's `Prng` (SplitMix64, below). Never
  from a language's own random number generator.
- **Ordering** must be explicit. Do not iterate over hash-based containers in traced code.
  Graph neighbours are visited in the order the edges appear in the input.
- **Integers** in events are signed and fit in 53 bits.
- **Floats** must be finite. Use `null` for "no value".

### Prng

SplitMix64 over unsigned 64-bit arithmetic:

```
state  = seed
next_u64():
    state = state + 0x9E3779B97F4A7C15
    z = state
    z = (z xor (z >> 30)) * 0xBF58476D1CE4E5B9
    z = (z xor (z >> 27)) * 0x94D049BB133111EB
    return z xor (z >> 31)
next_int(bound):   next_u64() mod bound            (unsigned; bound >= 1)
next_double():     (next_u64() >> 11) * 2^-53      (in [0, 1))
shuffle(list):     for i = n-1 down to 1: j = next_int(i + 1); swap(list[i], list[j])
```

Test vectors are in [`prng-vectors.json`](prng-vectors.json).

### Floating point

Topics that compute with real numbers must also agree, digit for digit, because one different
digit can change a random choice and with it the whole trace. Addition, subtraction,
multiplication, division and square root are defined exactly by IEEE 754 and may be used
freely. The library functions `exp`, `log`, `sin`, `cos` and `tanh` are not, so every tracer
library provides its own versions (`fmath`), built from the exact operations in the same
order. `spec/fmath-vectors.json` holds inputs and the exact results every library must
produce. `Prng.next_gaussian` is the sum of twelve `next_double` values minus six.

## States

Persistent marks use a fixed vocabulary so that a colour means the same thing everywhere.

| State | Meaning |
|---|---|
| `idle` | No mark (clears any previous mark). |
| `active` | Being examined right now. |
| `frontier` | Discovered and waiting to be processed. |
| `visited` | Processed. |
| `done` | Final: in its sorted position, settled, finished. |
| `path` | Part of the answer. |
| `tree` | Part of the search tree or spanning tree. |
| `pivot` | The reference element for the current step. |
| `target` | What the algorithm is looking for: a goal cell, a destination node. |
| `rejected` | Ruled out. |

## Events

Every structure has an `id`, unique within the trace. The player creates one visual for
each structure the first time it appears.

### General

| op | Fields | Meaning |
|---|---|---|
| `note` | `text` | A caption written by the implementation. |
| `var` | `name`, `value` | A named variable now has this value. `null` removes it. |
| `legend` | `state`, `name` | From here on, call mark state `state` by `name` in the legend and captions. |
| `call` | `name`, `args` (object) | A function was entered. Pushes a frame on the call stack. |
| `return` | — | The current function returned. Pops a frame. |

### Array (`array.*`)

An array of integers.

| op | Fields | Meaning |
|---|---|---|
| `array.new` | `id`, `values`, `layout`?, `labels`? | The array exists with these values. `layout` is absent (a row of bars) or `"heap"`. `labels`, if present, is one short string per element, such as a histogram's bin names or a list of words: each element's name, drawn under its bar in place of the index. |
| `array.get` | `id`, `i` | Element `i` was read. Transient highlight. |
| `array.set` | `id`, `i`, `value` | Element `i` was overwritten. |
| `array.compare` | `id`, `i`, `j` | Elements `i` and `j` were compared. Transient highlight. |
| `array.swap` | `id`, `i`, `j` | Elements `i` and `j` were exchanged. |
| `array.mark` | `id`, `i`, `state` | Element `i` has this state until marked again. |
| `array.range` | `id`, `name`, `lo`, `hi` | The named inclusive range is now `lo..hi`. `lo > hi` removes it. |
| `array.pointer` | `id`, `name`, `i` | The named index pointer is at `i`. `-1` removes it. |
| `array.extent` | `id`, `size`, `capacity` | Elements from `size` on hold nothing and are drawn as empty slots. Elements from `capacity` on do not exist and are not drawn. Until this event, both are the array's length. An `array.set` to slot `size` fills it: `size` grows by one. |

An element's label belongs to the element: `array.swap` carries it along with the value, and
`array.set` keeps it, so the label names whatever the slot means (a bin) or the value it travels
with (a word being sorted). Labels go with the row of bars, not with `layout: "heap"`.

An array with `layout: "heap"` is also drawn as a complete binary tree, in which element
`i` sits over elements `2i+1` and `2i+2`. A range named `heap` says which elements are in
the tree: those from 0 to its `hi`, or none once the range is removed. Until the range is
first set, every element is in the tree.

### Text (`text.*`)

A string of printable ASCII characters, drawn as a row of tiles. Positions count from 0.

| op | Fields | Meaning |
|---|---|---|
| `text.new` | `id`, `text` | The string exists. |
| `text.get` | `id`, `i` | Character `i` was read. Transient highlight. |
| `text.compare` | `id`, `i`, `other`, `j` | Character `i` was compared with character `j` of the text `other`, which may be this text. Transient highlight. |
| `text.align` | `id`, `under`, `offset` | This text is drawn under the text `under`, with its character 0 below character `offset`. It stays there until aligned again. |
| `text.append` | `id`, `text` | These characters were added at the end. |
| `text.splice` | `id`, `i`, `count`, `text` | The `count` characters from position `i` were replaced by `text`, which may be empty; `count` may be 0. New characters are unmarked; the others keep their marks. Counts as a write. |
| `text.mark` | `id`, `i`, `state` | Character `i` has this state until marked again. |
| `text.range` | `id`, `name`, `lo`, `hi` | The named inclusive range is now `lo..hi`. `lo > hi` removes it. |
| `text.pointer` | `id`, `name`, `i` | The named index pointer is at `i`. `-1` removes it. |

A text that is ever aligned under another is drawn in that text's picture from the start,
first at offset 0.

### Pegs (`pegs.*`)

Pegs holding discs of different sizes, as in the Tower of Hanoi. Pegs are numbered from 0.

| op | Fields | Meaning |
|---|---|---|
| `pegs.new` | `id`, `pegs`, `discs` | `pegs` is the list of peg names. Discs of sizes 1 to `discs` are stacked on peg 0, the largest at the bottom. |
| `pegs.move` | `id`, `from`, `to` | The top disc of peg `from` moved to the top of peg `to`. |

### Graph (`graph.*`)

Nodes are numbered from 0. An undirected edge `(u, v)` is the same edge as `(v, u)`.

| op | Fields | Meaning |
|---|---|---|
| `graph.new` | `id`, `directed`, `nodes`, `edges`, `layout`? | `nodes` is a list of `{label, x, y}` (`x`, `y` in 0..1, optional layout hints). `edges` is a list of `[u, v, weight]`; both lists may be empty. `layout`, if present, draws the graph in layers (see below). |
| `graph.add_node` | `id`, `node`, `label`, `x`, `y` | A node was added. `node` is its number, the next one: nodes are numbered in the order they were made. `x` and `y` are layout hints as in `graph.new`, or `null`. |
| `graph.add_edge` | `id`, `u`, `v`, `weight` | An edge was added. It comes after every existing edge: in the neighbour lists, in `edges()`, and in which edge `u`, `v` names. |
| `graph.remove_edge` | `id`, `u`, `v` | The edge `u`, `v` was removed (the first one, if there are several; either way round if the graph is undirected). Its marks and label go with it. |
| `graph.inspect` | `id`, `u`, `v` | Edge `u → v` is being examined. Transient highlight. |
| `graph.node` | `id`, `node`, `state` | Node has this state until marked again. |
| `graph.edge` | `id`, `u`, `v`, `state` | Edge has this state until marked again. |
| `graph.value` | `id`, `node`, `value` | The number shown beside the node (a distance, a cost). `null` clears it. |
| `graph.weight` | `id`, `u`, `v`, `weight` | The edge's weight changes (both ways if the graph is undirected). |
| `graph.label` | `id`, `u`, `v`, `text` | Text shown on the edge in place of its weight, such as a flow `"3/5"`. `null` clears it. |

A graph may start empty and grow. The player lays it out once, as it is at the end of the trace,
so that nodes already on screen never move when another arrives; a node or edge appears when it is
added and an edge disappears when it is removed.

**Layout.** Where every node has `x` and `y`, they are its position. Otherwise the player places the
nodes. `layout` asks for a layered drawing, for a directed graph that is (mostly) acyclic, such as a
commit history, a build graph or a data-flow graph: every edge points the same way, the nodes stand in
layers across that direction, a node after all the nodes that point to it, and each layer is ordered to
cross as few edges as possible. The value says which way the edges point:

| `layout` | Edges point |
|---|---|
| `"layers"` | left to right |
| `"layers-down"` | top to bottom |
| `"layers-left"` | right to left (as from a commit to its parent, with time running left to right) |
| `"layers-up"` | bottom to top |

An edge that closes a cycle is drawn against the flow. Nodes that do have `x` and `y` keep them. Without
`layout`, the player uses a spring layout, in which, for a graph that grows, the nodes that have
`x` and `y` keep them.

### Grid (`grid.*`)

A rectangle of cells addressed by row and column, both from 0. It serves as a map for
pathfinding (some cells are walls) and as a table for dynamic programming (cells hold
numbers, rows and columns have labels).

| op | Fields | Meaning |
|---|---|---|
| `grid.new` | `id`, `rows`, `cols`, `walls`, `values`, `row_labels`, `col_labels` | `walls` is a list of `[r, c]`. `values` is `null` for an empty grid, or rows of numbers and `null`s. The label lists are strings, or `null`. |
| `grid.inspect` | `id`, `r`, `c` | The cell is being examined as a neighbour. Transient highlight. |
| `grid.get` | `id`, `r`, `c` | The cell's value was read. Transient highlight. |
| `grid.set` | `id`, `r`, `c`, `value` | The cell now holds this number. |
| `grid.text` | `id`, `r`, `c`, `text` | The cell now shows this short text, such as `∞` or `T`, in place of a number. Counts as a write. |
| `grid.mark` | `id`, `r`, `c`, `state` | The cell has this state until marked again. |
| `grid.add_row` | `id`, `label` | An empty row is added at the bottom. `label` is its heading when the grid has `row_labels`, otherwise `null`. A grid may start with no rows and grow, so a log or a chart of results needs no size fixed in advance. |

A cell can also be named by a single number, `r * cols + c`, so that cells fit in queues.
A sequence whose `of` names a grid shows its values as `(r, c)`.

### Linked nodes (`nodes.*`)

Separately allocated nodes joined by named links: linked lists and trees. Nodes are numbered
from 0 in the order they are created, and a number is never reused.

| op | Fields | Meaning |
|---|---|---|
| `nodes.new` | `id`, `layout` | `layout` is `list` (nodes in a row, following `next`) or `tree` (children below their parent). |
| `nodes.add` | `id`, `node`, `value`, `label` | A node was created holding this integer. `label` is a string shown instead of the value, or `null`. |
| `nodes.read` | `id`, `node` | The node's value was read. Transient highlight. |
| `nodes.value` | `id`, `node`, `value` | The node now holds this integer. |
| `nodes.link` | `id`, `node`, `field`, `to` | The node's link `field` now points to node `to`, or nowhere if `to` is `null`. |
| `nodes.mark` | `id`, `node`, `state` | The node has this state until marked again. |
| `nodes.note` | `id`, `node`, `text` | A few characters shown beside the node (a height, a bound, a count). An empty string removes them. |
| `nodes.keys` | `id`, `node`, `keys` | The node now holds this list of integers in order, drawn as a row of cells. A node made with `nodes.add` carrying `keys` in place of `value` and `label` is such a node from the start. `nodes.read` on it carries `i`, the position of the key read. |
| `nodes.children` | `id`, `node`, `children` | The node's ordered children are now these nodes, replacing any it had. They are links named `0`, `1`, `2`…; under a node with keys, child `j` leaves from the gap before key `j`. An empty list makes the node a leaf. |
| `nodes.colour` | `id`, `node`, `colour` | The node is painted `"red"` or `"black"`, as in a red-black tree, until painted again. An empty string removes the paint. A state still shows, as the node's outline. |
| `nodes.pointer` | `id`, `name`, `node` | A named reference held by the algorithm (`head`, `cur`). `node` is `null` when it refers to nothing. |
| `nodes.drop` | `id`, `name` | The named reference went out of use and is no longer shown. |
| `nodes.free` | `id`, `node` | The node was released. Its links and any links to it disappear. |

Link fields with a fixed meaning are `next` and `prev` (lists), `left` and `right` (binary
trees) and `parent`. In a list, links named `L1`, `L2`… are express lanes over the row, as
in a skip list: all links of one level arch to the same height, higher levels higher. A
list known by a pointer named `tail` whose last node links back to its first is drawn
from the head round to the tail. Any other field name is a child, and children are ordered by name.
Reading a link is not recorded; an algorithm shows where it is by reading values or moving
a named pointer.

### Buckets (`buckets.*`)

A hash table: a row of numbered buckets, each holding a list of entries. With separate
chaining a bucket holds any number of entries; with open addressing it holds at most one.
An entry has an integer `key`, an optional integer `value` (for maps) and an optional
`label`, a string shown in place of the key.

| op | Fields | Meaning |
|---|---|---|
| `buckets.new` | `id`, `count` | A table of `count` empty buckets, numbered from 0. |
| `buckets.probe` | `id`, `bucket` | The bucket is being examined. Transient highlight. |
| `buckets.read` | `id`, `bucket`, `i` | The key of entry `i` in the bucket was read, to compare it. Transient highlight. |
| `buckets.put` | `id`, `bucket`, `key`, `value`, `label` | An entry was added at the end of the bucket. `value` and `label` may be `null`. |
| `buckets.value` | `id`, `bucket`, `i`, `value` | Entry `i` in the bucket now has this value. |
| `buckets.remove` | `id`, `bucket`, `i` | Entry `i` in the bucket was removed; later entries move up. |
| `buckets.mark` | `id`, `bucket`, `state` | The bucket has this state until marked again (`rejected` for a tombstone). |
| `buckets.resize` | `id`, `count` | The table was replaced by `count` empty buckets. Marks are cleared. |

### Plane (`plane.*`)

Points in two dimensions, for algorithms that search or fit over continuous space: a
population on a fitness landscape, data points and cluster centres, a line being fitted.
Points are numbered from 0 in the order they are added, and a number is never reused.

| op | Fields | Meaning |
|---|---|---|
| `plane.new` | `id`, `x_min`, `x_max`, `y_min`, `y_max`, `x_label`, `y_label` | An empty plane covering this rectangle. The labels name the axes, or are `null`. |
| `plane.field` | `id`, `cols`, `rows`, `values`, `relief`, `lo`?, `hi`? | A scalar field over the plane, sampled on a lattice of `cols` by `rows` points that includes the edges. `values` is row-major, starting at (`x_min`, `y_min`) with x varying fastest. With `relief` true the field is drawn as a landscape whose height is the value, and points sit on its surface; otherwise it is drawn as colour. A later `plane.field` replaces the earlier one. Colours (and heights) run from the field's smallest value to its largest, unless `lo` and `hi` are given (both, `lo < hi`): then they run over that fixed scale, so a colour means the same value in every field drawn; values beyond it take the colour of its ends. |
| `plane.add` | `id`, `point`, `x`, `y`, `label`, `shape` | A point was added. `label` is a string or `null`. `shape` is `dot`, or `diamond` for a point that stands for something computed, such as a cluster centre. |
| `plane.move` | `id`, `point`, `x`, `y` | The point moved. |
| `plane.remove` | `id`, `points` | The listed points were removed, in one step. |
| `plane.mark` | `id`, `points`, `state` | The listed points have this state until marked again. |
| `plane.group` | `id`, `point`, `group` | The point belongs to this group (a small integer drawn as a colour), or to none if `null`. |
| `plane.probe` | `id`, `point` | The function being optimised was evaluated at the point. Transient highlight. |
| `plane.pair` | `id`, `a`, `b` | Points `a` and `b` are being considered together: compared, measured or combined. Transient highlight. |
| `plane.path` | `id`, `name`, `points`, `closed`, `state`, `fill`? | A named line through the listed `[x, y]` positions: a fitted line, a tour, a trail. It replaces any earlier path of that name; an empty list removes it. `state` colours it, or is `null`. With `fill` true (then `closed` is true too) the region it encloses, such as a circle, a bounding box or a feasible region, is shaded in the same colour, faintly, under the points. |
| `plane.extend` | `id`, `name`, `x`, `y` | One more position was added to the end of the named path, creating it if need be. |

### Plot (`plot.*`)

A line chart of numbers the algorithm produces as it runs, such as the best fitness in each
generation or the error after each epoch.

| op | Fields | Meaning |
|---|---|---|
| `plot.new` | `id`, `series`, `x_label`, `y_label`, `y_scale`?, `y_min`?, `y_max`?, `styles`? | An empty chart with the named series. The labels are strings or `null`. The optional fields are described below. |
| `plot.add` | `id`, `series`, `x`, `y` | A point was added to the end of the series. |
| `plot.reference` | `id`, `name`, `y` | A named horizontal line at height `y` across the chart, such as a threshold or a target. It replaces any earlier line of that name; `null` removes it. |

The vertical axis fits the points and reference lines unless `plot.new` says otherwise:

- `y_scale: "log"` draws it on a logarithmic scale (values that are not positive sit at its foot).
- `y_min` and `y_max` (both, `y_min < y_max`) fix its ends instead of fitting them to the data.
- `styles` is a list with one entry per series, `"line"` (straight from point to point) or `"step"` (a
  step function: level until the next point's `x`, then straight up or down to its `y`).

### Network (`net.*`)

A layered, fully connected neural network. Layers are numbered from 0, the inputs. The
events show numbers the algorithm computed; nothing is derived by the player.

| op | Fields | Meaning |
|---|---|---|
| `net.new` | `id`, `layers`, `inputs`, `outputs` | A network with `layers[k]` neurons in layer `k`. `inputs` and `outputs` are lists of names for the first and last layers, or `null`. |
| `net.weights` | `id`, `layer`, `weights`, `biases` | The connections into `layer` (1 or more). `weights[j][i]` is the weight from neuron `i` of the layer before to neuron `j`; `biases[j]` is the bias of neuron `j`. |
| `net.activate` | `id`, `layer`, `values` | The outputs of the neurons in `layer`. For layer 0 these are the inputs. |
| `net.error` | `id`, `layer`, `values` | The error signal at the neurons in `layer`, as backpropagation computes it. |
| `net.clear` | `id` | Outputs and error signals are no longer shown. Weights stay. |

### Sequence (`seq.*`)

A queue, stack, priority queue or list, drawn as a side panel. Values are integers, or, in a sequence with
no `of`, short strings, such as operators, process names or words; they are shown as they are. One
sequence holds either numbers or strings, not both.

| op | Fields | Meaning |
|---|---|---|
| `seq.new` | `id`, `kind`, `of` | `kind` is `queue`, `stack`, `priority` or `list`. `of` is the id of a graph or grid whose nodes or cells the values refer to, or `null`. |
| `seq.push_back` | `id`, `value` | Appended at the back. |
| `seq.push_front` | `id`, `value` | Inserted at the front. |
| `seq.pop_back` | `id` | Removed from the back. |
| `seq.pop_front` | `id` | Removed from the front. |
| `seq.insert` | `id`, `i`, `value`, `priority` | Inserted so that it is now at position `i`. `priority` is a number or `null`. |
| `seq.remove` | `id`, `i` | The item at position `i` was removed. |

A **priority queue** is kept in order of increasing priority, so the next item to leave is
always at the front. Ties are broken by smaller value, then by earlier insertion. Strings are
compared by character code, one character at a time (ordinal order, not alphabetical by locale), so
keep them to printable ASCII. Every tracer library implements exactly this order, so all four
languages pop in the same sequence.

## Skipping ahead

A tracer library can be paused: between `pause` and `resume` the algorithm runs on and
nothing is recorded. This is for algorithms that repeat the same steps thousands of times,
such as training a network. A topic shows every step of the first repetition, says in a
`note` that it is skipping ahead, and from then on records only summaries. The trace itself
has no event for this.

## Standard input shapes

Inputs live in `catalog/<topic>/inputs/<name>.json`. Topics define their own fields, but
structures are always given in these shapes so every tracer library can build them directly.

- **Array:** `[5, 2, 9, 1]`
- **Graph:** `{"directed": false, "nodes": [{"label": "A", "x": 0.1, "y": 0.5}], "edges": [[0, 1, 1]]}`
- **Grid, as a map:** `{"cells": ["..#.", "....", ".#.."]}` where `#` is a wall and any other character is open.
- **Plane:** `{"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}` (plus `x_label` and `y_label`, optional).
- **Grid, as a table:** `{"values": [[0, 1], [2, null]], "row_labels": ["a", "b"], "col_labels": ["x", "y"]}` (labels optional).

Grid neighbours are the open cells above, to the right, below and to the left, in that order.

## Tracer vectors

`spec/tracer-vectors.json` holds the events (without `line`) that a fixed sequence of calls must
produce: the events and fields added within version 1 for growing graphs, chart and plane options,
sequences of strings and labelled arrays. Each tracer library's own tests make the same calls and
compare. Events that existing calls produce do not change: an optional field is written only when it
is given.

## Versioning

The header's `trace` number changes only for incompatible changes. New `op` values may be
added within a version; a player must ignore events it does not understand.
