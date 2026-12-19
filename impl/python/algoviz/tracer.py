"""The Python tracer library.

A `Tracer` writes trace events (spec/trace-v1.md) to a stream. Algorithms never build
events by hand: they use the traced structures created by `Tracer.array`, `Tracer.graph`,
`Tracer.queue` and `Tracer.stack`, which behave like ordinary containers and record what is
done to them.

`Tracer.none()` records nothing, so the same algorithm code runs untraced in tests.
"""

from __future__ import annotations

import json
import sys
from typing import Any, Callable, Iterator, TextIO


class Tracer:
    def __init__(self, out: TextIO | None) -> None:
        self._paused = False
        self._out = out
        self._kinds: dict[str, str] = {}

    @staticmethod
    def none() -> "Tracer":
        return Tracer(None)

    @property
    def enabled(self) -> bool:
        return self._out is not None

    # -- general events ------------------------------------------------------------

    def note(self, text: str) -> None:
        """Show a caption."""
        self.emit("note", text=text)

    def legend(self, state: str, name: str) -> None:
        """Call a mark state by another name in the legend and captions, e.g. "done" -> "Alive"."""
        self.emit("legend", state=state, name=name)

    def set(self, name: str, value: Any) -> None:
        """Show a named variable. `None` removes it."""
        self.emit("var", name=name, value=value)

    def enter(self, name: str, **args: Any) -> None:
        """Push a frame on the displayed call stack."""
        self.emit("call", name=name, args=args)

    def exit(self) -> None:
        """Pop the top frame of the displayed call stack."""
        self.emit("return")

    # -- structures ----------------------------------------------------------------

    def array(self, id: str, values: list[int], layout: str = "bars") -> "TracedArray":
        """An array. `layout="heap"` also draws it as the binary tree a heap stores in it."""
        return TracedArray(self, id, values, layout)

    def labelled_array(self, id: str, values: list[int], labels: list[str]) -> "TracedArray":
        """An array whose elements carry short names, drawn under the bars in place of the index."""
        if len(labels) != len(values):
            raise ValueError("an array needs exactly one label per element")
        return TracedArray(self, id, values, "bars", labels)

    def graph(self, id: str, spec: dict, layout: str | None = None) -> "TracedGraph":
        """A graph from the standard input shape. `layout="layers"` (left to right) or
        `"layers-down"` (top to bottom) draws a directed acyclic graph in layers."""
        return TracedGraph(self, id, spec, layout)

    def empty_graph(self, id: str, directed: bool, layout: str | None = None) -> "TracedGraph":
        """A graph with no nodes yet, to be grown with `add_node` and `add_edge`."""
        return TracedGraph(self, id, {"directed": directed, "nodes": [], "edges": []}, layout)

    def grid(self, id: str, spec: dict) -> "TracedGrid":
        """A grid from the standard input shape: a map (`cells`) or a table (`values`)."""
        return TracedGrid(self, id, spec)

    def table(self, id: str, row_labels: list[str], col_labels: list[str]) -> "TracedGrid":
        """An empty table with one row and one column per label."""
        return TracedGrid(self, id, {"row_labels": row_labels, "col_labels": col_labels})

    def nodes(self, id: str, layout: str) -> "TracedNodes":
        """A pool of linked nodes drawn as a `list` or as a `tree`."""
        return TracedNodes(self, id, layout)

    def buckets(self, id: str, count: int, labels: list[str] | None = None) -> "TracedBuckets":
        """A hash table of `count` empty buckets, headed by `labels` if given rather than 0, 1, 2, ..."""
        return TracedBuckets(self, id, count, labels)

    def plane(self, id: str, spec: dict) -> "TracedPlane":
        """Points in two dimensions. `spec` gives x_min, x_max, y_min and y_max."""
        return TracedPlane(self, id, spec)

    def pegs(self, id: str, names: list[str], discs: int) -> "TracedPegs":
        """Pegs with `discs` discs of sizes 1 to `discs` stacked on the first, largest at the bottom."""
        return TracedPegs(self, id, names, discs)

    def text(self, id: str, text: str) -> "TracedText":
        """A string, drawn as a row of character tiles."""
        return TracedText(self, id, text)

    def plot(
        self,
        id: str,
        series: list[str],
        x_label: str | None = None,
        y_label: str | None = None,
        *,
        log_y: bool = False,
        y_range: tuple[float, float] | None = None,
        steps: list[str] | None = None,
    ) -> "TracedPlot":
        """A line chart with the named series. `log_y` draws the vertical axis on a logarithmic
        scale, `y_range=(lo, hi)` fixes it instead of fitting it to the data, and the series named
        in `steps` are drawn as step functions."""
        return TracedPlot(self, id, series, x_label, y_label, log_y, y_range, steps)

    def net(self, id: str, layers: list[int], inputs: list[str] | None = None, outputs: list[str] | None = None) -> "TracedNet":
        """A picture of a layered neural network. `layers` gives the number of neurons in each layer."""
        return TracedNet(self, id, layers, inputs, outputs)

    def queue(self, id: str, of: str | None = None) -> "TracedQueue":
        return TracedQueue(self, id, of)

    def stack(self, id: str, of: str | None = None) -> "TracedStack":
        return TracedStack(self, id, of)

    def symbol_stack(self, id: str) -> "TracedSymbolStack":
        """A stack of short strings, such as operators or brackets."""
        return TracedSymbolStack(self, id)

    def priority_queue(self, id: str, of: str | None = None) -> "TracedPriorityQueue":
        return TracedPriorityQueue(self, id, of)

    def list(self, id: str, of: str | None = None) -> "TracedList":
        return TracedList(self, id, of)

    def symbol_queue(self, id: str) -> "TracedQueue":
        """A queue of short strings, such as process names or words."""
        return TracedQueue(self, id, None)

    def symbol_list(self, id: str) -> "TracedList":
        """A growing list of short strings."""
        return TracedList(self, id, None)

    def symbol_priority_queue(self, id: str) -> "TracedPriorityQueue":
        """A priority queue of short strings. Ties go to the string that comes first by character code."""
        return TracedPriorityQueue(self, id, None)

    # -- plumbing ------------------------------------------------------------------

    def header(self, topic: str, input: str) -> None:
        if self._out is not None:
            header = {"trace": 1, "topic": topic, "input": input, "lang": "python"}
            self._out.write(json.dumps(header) + "\n")

    def pause(self) -> None:
        """Stop recording until `resume`. The algorithm runs on; its steps are just not shown."""
        self._paused = True

    def resume(self) -> None:
        self._paused = False

    def emit(self, op: str, **fields: Any) -> None:
        if self._out is None:
            return
        if op.endswith(".new") and "id" in fields:
            # The player draws one view per id: a second kind of structure under the same id
            # would replace the first on screen.
            kind = op[: -len(".new")]
            if self._kinds.setdefault(fields["id"], kind) != kind:
                raise ValueError(f"id {fields['id']!r} is already used by a {self._kinds[fields['id']]}")
        if self._paused:
            return
        event = {"op": op, **fields, "line": _caller_line()}
        self._out.write(json.dumps(event, allow_nan=False) + "\n")


def _caller_line() -> int:
    """Line number of the nearest caller outside this library."""
    frame = sys._getframe(1)
    while frame is not None and frame.f_globals.get("__name__", "").startswith("algoviz"):
        frame = frame.f_back
    return frame.f_lineno if frame is not None else 0


class TracedArray:
    """A fixed-length array of integers."""

    def __init__(
        self, tracer: Tracer, id: str, values: list[int], layout: str = "bars", labels: list[str] | None = None
    ) -> None:
        self._t = tracer
        self._id = id
        self._a = list(values)
        if labels is not None:
            tracer.emit("array.new", id=id, values=list(values), labels=[str(label) for label in labels])
        elif layout == "bars":
            tracer.emit("array.new", id=id, values=list(values))
        else:
            tracer.emit("array.new", id=id, values=list(values), layout=layout)

    def size(self) -> int:
        return len(self._a)

    def __len__(self) -> int:
        return len(self._a)

    def get(self, i: int) -> int:
        self._t.emit("array.get", id=self._id, i=i)
        return self._a[i]

    def set(self, i: int, value: int) -> None:
        self._a[i] = value
        self._t.emit("array.set", id=self._id, i=i, value=value)

    def less(self, i: int, j: int) -> bool:
        """Is a[i] < a[j]?"""
        self._t.emit("array.compare", id=self._id, i=i, j=j)
        return self._a[i] < self._a[j]

    def swap(self, i: int, j: int) -> None:
        self._a[i], self._a[j] = self._a[j], self._a[i]
        self._t.emit("array.swap", id=self._id, i=i, j=j)

    def mark(self, i: int, state: str) -> None:
        self._t.emit("array.mark", id=self._id, i=i, state=state)

    def range(self, name: str, lo: int, hi: int) -> None:
        """Highlight the inclusive range lo..hi. lo > hi removes it."""
        self._t.emit("array.range", id=self._id, name=name, lo=lo, hi=hi)

    def pointer(self, name: str, i: int) -> None:
        """Show a named index pointer. -1 removes it."""
        self._t.emit("array.pointer", id=self._id, name=name, i=i)

    def extent(self, size: int, capacity: int) -> None:
        """Say how much of the array is in use: slots from `size` on are empty, and slots from `capacity` on do not exist."""
        self._t.emit("array.extent", id=self._id, size=size, capacity=capacity)

    def peek(self, i: int) -> int:
        """Element `i`, untraced."""
        return self._a[i]

    def to_list(self) -> list[int]:
        """The current contents, untraced."""
        return list(self._a)

    __getitem__ = get
    __setitem__ = set


class TracedGraph:
    """A graph with nodes numbered from 0, built from the standard graph input shape."""

    def __init__(self, tracer: Tracer, id: str, spec: dict, layout: str | None = None) -> None:
        self._t = tracer
        self._id = id
        self.directed = bool(spec.get("directed", False))
        nodes = spec["nodes"]
        self._labels = [str(node["label"]) for node in nodes]
        self._adj: list[list[int]] = [[] for _ in nodes]
        self._weight: dict[tuple[int, int], float] = {}
        self._edges: list[tuple[int, int, float]] = []
        for edge in spec["edges"]:
            u, v = int(edge[0]), int(edge[1])
            w = edge[2] if len(edge) > 2 else 1
            self._edges.append((u, v, w))
            self._adj[u].append(v)
            self._weight[(u, v)] = w
            if not self.directed:
                self._adj[v].append(u)
                self._weight[(v, u)] = w
        fields: dict[str, Any] = {
            "directed": self.directed,
            "nodes": [{"label": n["label"], "x": n.get("x"), "y": n.get("y")} for n in nodes],
            "edges": [[u, v, w] for u, v, w in self._edges],
        }
        if layout is not None:
            fields["layout"] = layout
        tracer.emit("graph.new", id=id, **fields)

    def size(self) -> int:
        return len(self._labels)

    def label(self, node: int) -> str:
        return self._labels[node]

    def neighbors(self, u: int) -> Iterator[int]:
        """Yield each neighbour of u in input order, recording the edge inspection."""
        for v in self._adj[u]:
            self._t.emit("graph.inspect", id=self._id, u=u, v=v)
            yield v

    def inspect(self, u: int, v: int) -> None:
        """Record that edge u-v is being examined, for algorithms that walk the edge list."""
        self._t.emit("graph.inspect", id=self._id, u=u, v=v)

    def weight(self, u: int, v: int) -> float:
        return self._weight[(u, v)]

    def edges(self) -> list[tuple[int, int, float]]:
        """All edges as (u, v, weight), in input order, untraced."""
        return list(self._edges)

    def mark_node(self, node: int, state: str) -> None:
        self._t.emit("graph.node", id=self._id, node=node, state=state)

    def mark_edge(self, u: int, v: int, state: str) -> None:
        self._t.emit("graph.edge", id=self._id, u=u, v=v, state=state)

    def set_value(self, node: int, value: float | None) -> None:
        """Show a number beside a node. `None` clears it."""
        self._t.emit("graph.value", id=self._id, node=node, value=value)

    def set_weight(self, u: int, v: int, weight: float) -> None:
        """Change the weight of edge u-v (both ways if undirected), as weight() and edges() see it."""
        self._weight[(u, v)] = weight
        if not self.directed:
            self._weight[(v, u)] = weight
        for k, (a, b, _) in enumerate(self._edges):
            if (a, b) == (u, v) or (not self.directed and (a, b) == (v, u)):
                self._edges[k] = (a, b, weight)
                break
        self._t.emit("graph.weight", id=self._id, u=u, v=v, weight=weight)

    def label_edge(self, u: int, v: int, text: str | None) -> None:
        """Show text such as "3/5" on edge u-v in place of its weight. `None` clears it."""
        self._t.emit("graph.label", id=self._id, u=u, v=v, text=text)

    def add_node(self, label: str, x: float | None = None, y: float | None = None) -> int:
        """Add a node and return its number. `x` and `y` (0..1) are optional layout hints."""
        self._labels.append(str(label))
        self._adj.append([])
        node = len(self._labels) - 1
        self._t.emit("graph.add_node", id=self._id, node=node, label=str(label), x=x, y=y)
        return node

    def add_edge(self, u: int, v: int, weight: float = 1) -> None:
        """Add edge u-v. It comes after every existing edge in `edges()` and in the neighbour lists."""
        self._edges.append((u, v, weight))
        self._adj[u].append(v)
        self._weight[(u, v)] = weight
        if not self.directed:
            self._adj[v].append(u)
            self._weight[(v, u)] = weight
        self._t.emit("graph.add_edge", id=self._id, u=u, v=v, weight=weight)

    def remove_edge(self, u: int, v: int) -> None:
        """Remove edge u-v (the first one, if there are several)."""
        for k, (a, b, _) in enumerate(self._edges):
            if (a, b) == (u, v) or (not self.directed and (a, b) == (v, u)):
                del self._edges[k]
                self._adj[a].remove(b)
                if not self.directed:
                    self._adj[b].remove(a)
                break
        else:
            raise ValueError(f"there is no edge {u}-{v}")
        if not any((a, b) == (u, v) or (not self.directed and (a, b) == (v, u)) for a, b, _ in self._edges):
            self._weight.pop((u, v), None)
            if not self.directed:
                self._weight.pop((v, u), None)
        self._t.emit("graph.remove_edge", id=self._id, u=u, v=v)


class TracedGrid:
    """A rectangle of cells, used as a map with walls or as a table.

    Cells hold integers through `get` and `set`, and real numbers through `get_real` and `set_real`.
    """

    def __init__(self, tracer: Tracer, id: str, spec: dict) -> None:
        self._t = tracer
        self._id = id
        row_labels = spec.get("row_labels")
        col_labels = spec.get("col_labels")
        values = spec.get("values")
        cells = spec.get("cells")
        if cells is not None:
            self._rows, self._cols = len(cells), len(cells[0])
        elif values is not None:
            self._rows, self._cols = len(values), len(values[0])
        else:
            self._rows, self._cols = len(row_labels), len(col_labels)
        self._labelled_rows = row_labels is not None
        self._wall = [[cells is not None and cells[r][c] == "#" for c in range(self._cols)] for r in range(self._rows)]
        self._v = [[(values[r][c] or 0) if values is not None else 0 for c in range(self._cols)] for r in range(self._rows)]
        tracer.emit(
            "grid.new",
            id=id,
            rows=self._rows,
            cols=self._cols,
            walls=[[r, c] for r in range(self._rows) for c in range(self._cols) if self._wall[r][c]],
            values=values,
            row_labels=row_labels,
            col_labels=col_labels,
        )

    def rows(self) -> int:
        return self._rows

    def add_row(self, label: str | None = None) -> int:
        """Add an empty row at the bottom and return its index. A table made with `row_labels`
        needs a label for it; a table without them takes none. A table can start with no rows."""
        if (label is not None) != self._labelled_rows:
            raise ValueError("a new row needs a label exactly when the table has row labels")
        self._wall.append([False] * self._cols)
        self._v.append([0] * self._cols)
        self._rows += 1
        self._t.emit("grid.add_row", id=self._id, label=label)
        return self._rows - 1

    def cols(self) -> int:
        return self._cols

    def size(self) -> int:
        """The number of cells."""
        return self._rows * self._cols

    def cell(self, r: int, c: int) -> int:
        """The single number that names cell (r, c)."""
        return r * self._cols + c

    def row(self, cell: int) -> int:
        return cell // self._cols

    def col(self, cell: int) -> int:
        return cell % self._cols

    def is_wall(self, r: int, c: int) -> bool:
        return self._wall[r][c]

    def neighbors(self, cell: int) -> Iterator[int]:
        """Yield the open cells above, right of, below and left of `cell`, recording each."""
        r, c = self.row(cell), self.col(cell)
        for nr, nc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)):
            if 0 <= nr < self._rows and 0 <= nc < self._cols and not self._wall[nr][nc]:
                self._t.emit("grid.inspect", id=self._id, r=nr, c=nc)
                yield self.cell(nr, nc)

    def get(self, r: int, c: int) -> int:
        self._t.emit("grid.get", id=self._id, r=r, c=c)
        return self._v[r][c]

    def value(self, r: int, c: int) -> int:
        """The cell's value, untraced."""
        return self._v[r][c]

    def set(self, r: int, c: int, value: int) -> None:
        self._v[r][c] = value
        self._t.emit("grid.set", id=self._id, r=r, c=c, value=value)

    def clear(self, r: int, c: int) -> None:
        """Show the cell empty again. Its value reads as 0."""
        self._v[r][c] = 0
        self._t.emit("grid.set", id=self._id, r=r, c=c, value=None)

    def set_text(self, r: int, c: int, text: str) -> None:
        """Show a short text in a cell, such as "∞", "T" or an arrow. Its value reads as 0."""
        self._v[r][c] = 0
        self._t.emit("grid.text", id=self._id, r=r, c=c, text=text)

    def get_real(self, r: int, c: int) -> float:
        """Read a cell that holds a real number."""
        self._t.emit("grid.get", id=self._id, r=r, c=c)
        return float(self._v[r][c])

    def real_value(self, r: int, c: int) -> float:
        """The cell's real value, untraced."""
        return float(self._v[r][c])

    def set_real(self, r: int, c: int, value: float) -> None:
        """Write a real number into a cell."""
        self._v[r][c] = float(value)
        self._t.emit("grid.set", id=self._id, r=r, c=c, value=float(value))

    def mark(self, r: int, c: int, state: str) -> None:
        self._t.emit("grid.mark", id=self._id, r=r, c=c, state=state)

    def set_cell(self, cell: int, value: int) -> None:
        self.set(self.row(cell), self.col(cell), value)

    def mark_cell(self, cell: int, state: str) -> None:
        self.mark(self.row(cell), self.col(cell), state)


class TracedNode:
    """One node of a linked structure. Create nodes with `TracedNodes.create`."""

    def __init__(self, pool: "TracedNodes", id: int, value: int) -> None:
        self._pool = pool
        self._id = id
        self._value = value
        self._links: dict[str, TracedNode | None] = {}
        self._keys: list[int] = []
        self._children: list[TracedNode] = []

    @property
    def id(self) -> int:
        """The node's number, in order of creation."""
        return self._id

    @property
    def value(self) -> int:
        self._pool._emit("nodes.read", node=self._id)
        return self._value

    @value.setter
    def value(self, value: int) -> None:
        self._value = value
        self._pool._emit("nodes.value", node=self._id, value=value)

    def peek(self) -> int:
        """The node's value, untraced."""
        return self._value

    def child(self, field: str) -> "TracedNode | None":
        """The node that link `field` points to, or None."""
        return self._links.get(field)

    def set_child(self, field: str, node: "TracedNode | None") -> None:
        self._links[field] = node
        self._pool._emit("nodes.link", node=self._id, field=field, to=None if node is None else node._id)

    next = property(lambda self: self.child("next"), lambda self, node: self.set_child("next", node))
    prev = property(lambda self: self.child("prev"), lambda self, node: self.set_child("prev", node))
    left = property(lambda self: self.child("left"), lambda self, node: self.set_child("left", node))
    right = property(lambda self: self.child("right"), lambda self, node: self.set_child("right", node))
    parent = property(lambda self: self.child("parent"), lambda self, node: self.set_child("parent", node))

    def mark(self, state: str) -> None:
        self._pool._emit("nodes.mark", node=self._id, state=state)

    def note(self, text: str) -> None:
        """Show a few characters beside the node: a height, a bound, a count. An empty string removes them."""
        self._pool._emit("nodes.note", node=self._id, text=text)

    # A node that holds several keys in order, and a child between each two of them: a B-tree node.

    def key_count(self) -> int:
        return len(self._keys)

    def key(self, i: int) -> int:
        """Read key `i` of a node created with `create_keys`."""
        self._pool._emit("nodes.read", node=self._id, i=i)
        return self._keys[i]

    def peek_key(self, i: int) -> int:
        """Key `i`, untraced."""
        return self._keys[i]

    def keys(self) -> list[int]:
        """A copy of the node's keys, untraced."""
        return list(self._keys)

    def set_keys(self, keys: list[int]) -> None:
        """Replace the node's keys."""
        self._keys = list(keys)
        self._pool._emit("nodes.keys", node=self._id, keys=list(keys))

    def child_count(self) -> int:
        return len(self._children)

    def child_at(self, i: int) -> "TracedNode":
        """Child `i` in order. Following a link is not recorded."""
        return self._children[i]

    def children(self) -> "list[TracedNode]":
        """A copy of the node's ordered children, untraced."""
        return list(self._children)

    def set_children(self, children: "list[TracedNode]") -> None:
        """Replace the node's ordered children. An empty list makes it a leaf."""
        self._children = list(children)
        self._pool._emit("nodes.children", node=self._id, children=[child._id for child in children])

    def colour(self, colour: str) -> None:
        """Paint the node "red" or "black", as a red-black tree does. An empty string removes the paint."""
        self._pool._emit("nodes.colour", node=self._id, colour=colour)


class TracedNodes:
    """A pool of separately allocated nodes joined by links: a linked list or a tree."""

    def __init__(self, tracer: Tracer, id: str, layout: str) -> None:
        self._t = tracer
        self._id = id
        self._count = 0
        tracer.emit("nodes.new", id=id, layout=layout)

    def _emit(self, op: str, **fields: Any) -> None:
        self._t.emit(op, id=self._id, **fields)

    def create(self, value: int, label: str | None = None) -> TracedNode:
        """Allocate a node. `label` is shown instead of the value if given."""
        node = TracedNode(self, self._count, value)
        self._count += 1
        self._emit("nodes.add", node=node._id, value=value, label=label)
        return node

    def create_keys(self, keys: list[int]) -> TracedNode:
        """Allocate a node that holds several keys in order, as a B-tree node does."""
        node = TracedNode(self, self._count, 0)
        self._count += 1
        node._keys = list(keys)
        self._emit("nodes.add", node=node._id, keys=list(keys))
        return node

    def free(self, node: TracedNode) -> None:
        """Release a node that nothing links to any more."""
        self._emit("nodes.free", node=node._id)

    def pointer(self, name: str, node: TracedNode | None) -> None:
        """Show a named reference to a node. None shows it pointing at nothing."""
        self._emit("nodes.pointer", name=name, node=None if node is None else node._id)

    def drop(self, name: str) -> None:
        """Stop showing a named reference."""
        self._emit("nodes.drop", name=name)


class TracedPegs:
    """Pegs holding discs of different sizes, as in the Tower of Hanoi."""

    def __init__(self, tracer: Tracer, id: str, names: list[str], discs: int) -> None:
        self._t = tracer
        self._id = id
        self._p: list[list[int]] = [list(range(discs, 0, -1))] + [[] for _ in names[1:]]
        tracer.emit("pegs.new", id=id, pegs=list(names), discs=discs)

    def count(self) -> int:
        """The number of pegs."""
        return len(self._p)

    def height(self, peg: int) -> int:
        """The number of discs on a peg."""
        return len(self._p[peg])

    def top(self, peg: int) -> int:
        """The size of the top disc on a peg, or 0 if the peg is empty."""
        return self._p[peg][-1] if self._p[peg] else 0

    def move(self, source: int, target: int) -> None:
        """Move the top disc of one peg to the top of another. A disc may not go on a smaller one."""
        if not self._p[source]:
            raise ValueError("there is no disc to move")
        disc = self._p[source][-1]
        if self._p[target] and self._p[target][-1] < disc:
            raise ValueError("a disc may not go on a smaller one")
        self._p[source].pop()
        self._p[target].append(disc)
        self._t.emit("pegs.move", id=self._id, **{"from": source, "to": target})


class TracedText:
    """A string of printable ASCII characters, drawn as a row of tiles."""

    def __init__(self, tracer: Tracer, id: str, text: str) -> None:
        self._t = tracer
        self._id = id
        self._s = text
        tracer.emit("text.new", id=id, text=text)

    def size(self) -> int:
        return len(self._s)

    def __len__(self) -> int:
        return len(self._s)

    def get(self, i: int) -> str:
        """Character `i`, recorded as a read."""
        self._t.emit("text.get", id=self._id, i=i)
        return self._s[i]

    def peek(self, i: int) -> str:
        """Character `i`, untraced."""
        return self._s[i]

    def to_string(self) -> str:
        """The whole string, untraced."""
        return self._s

    def equal(self, i: int, other: "TracedText", j: int) -> bool:
        """Is character `i` the same as character `j` of `other`? `other` may be this text."""
        self._t.emit("text.compare", id=self._id, i=i, other=other._id, j=j)
        return self._s[i] == other._s[j]

    def align(self, under: "TracedText", offset: int) -> None:
        """Draw this text under `under`, with its first character below position `offset`."""
        self._t.emit("text.align", id=self._id, under=under._id, offset=offset)

    def append(self, text: str) -> None:
        """Add characters at the end."""
        self._s += text
        self._t.emit("text.append", id=self._id, text=text)

    def splice(self, i: int, count: int, text: str) -> None:
        """Remove `count` characters starting at `i` and put `text` in their place."""
        self._s = self._s[:i] + text + self._s[i + count:]
        self._t.emit("text.splice", id=self._id, i=i, count=count, text=text)

    def set(self, i: int, char: str) -> None:
        """Replace character `i`."""
        self.splice(i, 1, char)

    def insert(self, i: int, text: str) -> None:
        """Insert characters before position `i`."""
        self.splice(i, 0, text)

    def remove(self, i: int, count: int = 1) -> None:
        """Remove `count` characters starting at `i`."""
        self.splice(i, count, "")

    def clear(self) -> None:
        """Remove every character."""
        self.splice(0, len(self._s), "")

    def mark(self, i: int, state: str) -> None:
        self._t.emit("text.mark", id=self._id, i=i, state=state)

    def range(self, name: str, lo: int, hi: int) -> None:
        """Highlight the inclusive range lo..hi. lo > hi removes it."""
        self._t.emit("text.range", id=self._id, name=name, lo=lo, hi=hi)

    def pointer(self, name: str, i: int) -> None:
        """Show a named index pointer. -1 removes it."""
        self._t.emit("text.pointer", id=self._id, name=name, i=i)


class TracedBuckets:
    """The storage of a hash table: numbered buckets, each a list of (key, value) entries."""

    def __init__(self, tracer: Tracer, id: str, count: int, labels: list[str] | None = None) -> None:
        self._t = tracer
        self._id = id
        self._b: list[list[list]] = [[] for _ in range(count)]
        if labels is None:
            tracer.emit("buckets.new", id=id, count=count)
        else:
            tracer.emit("buckets.new", id=id, count=count, labels=list(labels))

    def count(self) -> int:
        """The number of buckets."""
        return len(self._b)

    def size(self, bucket: int) -> int:
        """The number of entries in a bucket."""
        return len(self._b[bucket])

    def probe(self, bucket: int) -> None:
        """Record that the bucket is being examined."""
        self._t.emit("buckets.probe", id=self._id, bucket=bucket)

    def key(self, bucket: int, i: int) -> int:
        """The key of entry `i` in the bucket, recorded as a read."""
        self._t.emit("buckets.read", id=self._id, bucket=bucket, i=i)
        return self._b[bucket][i][0]

    def peek_key(self, bucket: int, i: int) -> int:
        """The key of entry `i` in the bucket, untraced."""
        return self._b[bucket][i][0]

    def value(self, bucket: int, i: int) -> int:
        """The value of entry `i` in the bucket, untraced."""
        return self._b[bucket][i][1]

    def put(self, bucket: int, key: int, value: int | None = None, label: str | None = None) -> None:
        """Add an entry at the end of the bucket. `label` is shown in place of the key."""
        self._b[bucket].append([key, value, label])
        self._t.emit("buckets.put", id=self._id, bucket=bucket, key=key, value=value, label=label)

    def set_value(self, bucket: int, i: int, value: int) -> None:
        self._b[bucket][i][1] = value
        self._t.emit("buckets.value", id=self._id, bucket=bucket, i=i, value=value)

    def remove(self, bucket: int, i: int) -> None:
        del self._b[bucket][i]
        self._t.emit("buckets.remove", id=self._id, bucket=bucket, i=i)

    def mark(self, bucket: int, state: str) -> None:
        self._t.emit("buckets.mark", id=self._id, bucket=bucket, state=state)

    def resize(self, count: int) -> None:
        """Replace the table with `count` empty buckets. Save the entries first."""
        self._b = [[] for _ in range(count)]
        self._t.emit("buckets.resize", id=self._id, count=count)


class TracedPlane:
    """Points in two dimensions, optionally over a scalar field such as a fitness landscape."""

    def __init__(self, tracer: Tracer, id: str, spec: dict) -> None:
        self._t = tracer
        self._id = id
        self._x_min = float(spec["x_min"])
        self._x_max = float(spec["x_max"])
        self._y_min = float(spec["y_min"])
        self._y_max = float(spec["y_max"])
        self._x: list[float] = []
        self._y: list[float] = []
        tracer.emit(
            "plane.new", id=id, x_min=self._x_min, x_max=self._x_max, y_min=self._y_min, y_max=self._y_max,
            x_label=spec.get("x_label"), y_label=spec.get("y_label"),
        )

    def x_min(self) -> float:
        return self._x_min

    def x_max(self) -> float:
        return self._x_max

    def y_min(self) -> float:
        return self._y_min

    def y_max(self) -> float:
        return self._y_max

    def set_field(
        self,
        cols: int,
        rows: int,
        f: Callable[[float, float], float],
        relief: bool = False,
        lo: float | None = None,
        hi: float | None = None,
    ) -> None:
        """Show the function f(x, y) over the plane, sampled on a cols-by-rows lattice. Given `lo`
        and `hi`, colours (and heights) run over that fixed scale, so they mean the same in every
        field drawn, instead of being fitted to each field's own smallest and largest values."""
        if (lo is None) != (hi is None):
            raise ValueError("a fixed scale needs both lo and hi")
        values = []
        for r in range(rows):
            y = self._y_min + (self._y_max - self._y_min) * r / (rows - 1)
            for c in range(cols):
                x = self._x_min + (self._x_max - self._x_min) * c / (cols - 1)
                values.append(f(x, y))
        if lo is None:
            self._t.emit("plane.field", id=self._id, cols=cols, rows=rows, values=values, relief=relief)
        else:
            self._t.emit("plane.field", id=self._id, cols=cols, rows=rows, values=values, relief=relief, lo=lo, hi=hi)

    def add(self, x: float, y: float, label: str | None = None, shape: str = "dot") -> int:
        """Add a point and return its number."""
        self._x.append(x)
        self._y.append(y)
        point = len(self._x) - 1
        self._t.emit("plane.add", id=self._id, point=point, x=x, y=y, label=label, shape=shape)
        return point

    def x(self, point: int) -> float:
        return self._x[point]

    def y(self, point: int) -> float:
        return self._y[point]

    def move(self, point: int, x: float, y: float) -> None:
        self._x[point] = x
        self._y[point] = y
        self._t.emit("plane.move", id=self._id, point=point, x=x, y=y)

    def remove(self, point: int) -> None:
        self._t.emit("plane.remove", id=self._id, points=[point])

    def remove_all(self, points: list[int]) -> None:
        """Remove several points in one step."""
        self._t.emit("plane.remove", id=self._id, points=list(points))

    def mark(self, point: int, state: str) -> None:
        self._t.emit("plane.mark", id=self._id, points=[point], state=state)

    def mark_all(self, points: list[int], state: str) -> None:
        """Give several points the same state in one step."""
        self._t.emit("plane.mark", id=self._id, points=list(points), state=state)

    def group(self, point: int, group: int | None) -> None:
        self._t.emit("plane.group", id=self._id, point=point, group=group)

    def probe(self, point: int) -> None:
        """Record that the function being optimised was evaluated at the point."""
        self._t.emit("plane.probe", id=self._id, point=point)

    def pair(self, a: int, b: int) -> None:
        """Record that two points are being compared, measured or combined."""
        self._t.emit("plane.pair", id=self._id, a=a, b=b)

    def path(
        self,
        name: str,
        points: list[tuple[float, float]],
        closed: bool = False,
        state: str | None = None,
        fill: bool = False,
    ) -> None:
        """Draw a named line through the positions, replacing any earlier one of that name. With
        `fill` the region it encloses is shaded in its colour; a filled path is always closed."""
        positions = [[x, y] for x, y in points]
        if fill:
            self._t.emit("plane.path", id=self._id, name=name, points=positions, closed=True, state=state, fill=True)
        else:
            self._t.emit("plane.path", id=self._id, name=name, points=positions, closed=closed, state=state)

    def extend(self, name: str, x: float, y: float) -> None:
        """Add one more position to the end of a named line."""
        self._t.emit("plane.extend", id=self._id, name=name, x=x, y=y)


class TracedPlot:
    """A line chart of numbers the algorithm produces as it runs."""

    def __init__(
        self,
        tracer: Tracer,
        id: str,
        series: list[str],
        x_label: str | None,
        y_label: str | None,
        log_y: bool = False,
        y_range: tuple[float, float] | None = None,
        steps: list[str] | None = None,
    ) -> None:
        self._t = tracer
        self._id = id
        fields: dict[str, Any] = {"series": list(series), "x_label": x_label, "y_label": y_label}
        if log_y:
            fields["y_scale"] = "log"
        if y_range is not None:
            fields["y_min"], fields["y_max"] = y_range
        if steps:
            unknown = [name for name in steps if name not in series]
            if unknown:
                raise ValueError(f"no series named {unknown[0]!r}")
            fields["styles"] = ["step" if name in steps else "line" for name in series]
        tracer.emit("plot.new", id=id, **fields)

    def add(self, series: str, x: float, y: float) -> None:
        self._t.emit("plot.add", id=self._id, series=series, x=x, y=y)

    def reference(self, name: str, y: float | None) -> None:
        """Draw a named horizontal line at height `y`, such as a threshold or a target, replacing
        any earlier one of that name. `None` removes it."""
        self._t.emit("plot.reference", id=self._id, name=name, y=y)


class TracedNet:
    """A picture of a layered, fully connected neural network.

    The network's numbers live in the algorithm's own arrays; this shows them. Layer 0 is the
    inputs. `weights[j][i]` is the weight from neuron i of the layer before to neuron j.
    """

    def __init__(self, tracer: Tracer, id: str, layers: list[int], inputs: list[str] | None, outputs: list[str] | None) -> None:
        self._t = tracer
        self._id = id
        tracer.emit("net.new", id=id, layers=list(layers), inputs=inputs, outputs=outputs)

    def set_weights(self, layer: int, weights: list[list[float]], biases: list[float]) -> None:
        """Show the weights and biases of the connections into `layer`."""
        self._t.emit("net.weights", id=self._id, layer=layer, weights=[list(row) for row in weights], biases=list(biases))

    def activate(self, layer: int, values: list[float]) -> None:
        """Show the outputs of the neurons in `layer`."""
        self._t.emit("net.activate", id=self._id, layer=layer, values=list(values))

    def error(self, layer: int, values: list[float]) -> None:
        """Show the error signal at the neurons in `layer`."""
        self._t.emit("net.error", id=self._id, layer=layer, values=list(values))

    def clear(self) -> None:
        """Stop showing outputs and error signals, ready for the next example."""
        self._t.emit("net.clear", id=self._id)


class _TracedSeq:
    _kind = "list"

    def __init__(self, tracer: Tracer, id: str, of: str | None) -> None:
        self._t = tracer
        self._id = id
        self._items: list[Any] = []
        tracer.emit("seq.new", id=id, kind=self._kind, of=of)

    def size(self) -> int:
        return len(self._items)

    def empty(self) -> bool:
        return not self._items


class TracedQueue(_TracedSeq):
    """A first-in, first-out queue of integers (or of short strings, made with `symbol_queue`)."""

    _kind = "queue"

    def push(self, value: int | str) -> None:
        self._items.append(value)
        self._t.emit("seq.push_back", id=self._id, value=value)

    def pop(self) -> int | str:
        value = self._items.pop(0)
        self._t.emit("seq.pop_front", id=self._id)
        return value

    def front(self) -> int | str:
        return self._items[0]


class TracedList(_TracedSeq):
    """A growing list of integers, for showing output such as a visiting order."""

    _kind = "list"

    def append(self, value: int | str) -> None:
        self._items.append(value)
        self._t.emit("seq.push_back", id=self._id, value=value)

    def get(self, i: int) -> int | str:
        return self._items[i]

    def to_list(self) -> list[int | str]:
        return list(self._items)


class TracedPriorityQueue(_TracedSeq):
    """A queue that always pops the value with the smallest priority.

    Ties go to the smaller value, then to the earlier push, in every language.
    """

    _kind = "priority"

    def __init__(self, tracer: Tracer, id: str, of: str | None) -> None:
        super().__init__(tracer, id, of)
        self._priorities: list[float] = []

    def push(self, value: int | str, priority: float) -> None:
        i = 0
        while i < len(self._items) and (self._priorities[i], self._items[i]) <= (priority, value):
            i += 1
        self._items.insert(i, value)
        self._priorities.insert(i, priority)
        self._t.emit("seq.insert", id=self._id, i=i, value=value, priority=priority)

    def pop(self) -> int | str:
        self._priorities.pop(0)
        value = self._items.pop(0)
        self._t.emit("seq.pop_front", id=self._id)
        return value

    def min_priority(self) -> float:
        return self._priorities[0]


class TracedStack(_TracedSeq):
    """A last-in, first-out stack of integers."""

    _kind = "stack"

    def push(self, value: int) -> None:
        self._items.append(value)
        self._t.emit("seq.push_back", id=self._id, value=value)

    def pop(self) -> int:
        value = self._items.pop()
        self._t.emit("seq.pop_back", id=self._id)
        return value

    def top(self) -> int:
        return self._items[-1]


class TracedSymbolStack:
    """A last-in, first-out stack of short strings, such as operators or brackets."""

    def __init__(self, tracer: Tracer, id: str) -> None:
        self._t = tracer
        self._id = id
        self._items: list[str] = []
        tracer.emit("seq.new", id=id, kind="stack", of=None)

    def size(self) -> int:
        return len(self._items)

    def empty(self) -> bool:
        return not self._items

    def push(self, value: str) -> None:
        self._items.append(value)
        self._t.emit("seq.push_back", id=self._id, value=value)

    def pop(self) -> str:
        value = self._items.pop()
        self._t.emit("seq.pop_back", id=self._id)
        return value

    def top(self) -> str:
        return self._items[-1]
