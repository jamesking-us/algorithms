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
from typing import Any, Iterator, TextIO


class Tracer:
    def __init__(self, out: TextIO | None) -> None:
        self._out = out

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

    def array(self, id: str, values: list[int]) -> "TracedArray":
        return TracedArray(self, id, values)

    def graph(self, id: str, spec: dict) -> "TracedGraph":
        return TracedGraph(self, id, spec)

    def queue(self, id: str, of: str | None = None) -> "TracedQueue":
        return TracedQueue(self, id, of)

    def stack(self, id: str, of: str | None = None) -> "TracedStack":
        return TracedStack(self, id, of)

    def priority_queue(self, id: str, of: str | None = None) -> "TracedPriorityQueue":
        return TracedPriorityQueue(self, id, of)

    def list(self, id: str, of: str | None = None) -> "TracedList":
        return TracedList(self, id, of)

    # -- plumbing ------------------------------------------------------------------

    def header(self, topic: str, input: str) -> None:
        if self._out is not None:
            header = {"trace": 1, "topic": topic, "input": input, "lang": "python"}
            self._out.write(json.dumps(header) + "\n")

    def emit(self, op: str, **fields: Any) -> None:
        if self._out is None:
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

    def __init__(self, tracer: Tracer, id: str, values: list[int]) -> None:
        self._t = tracer
        self._id = id
        self._a = list(values)
        tracer.emit("array.new", id=id, values=list(values))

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

    def to_list(self) -> list[int]:
        """The current contents, untraced."""
        return list(self._a)

    __getitem__ = get
    __setitem__ = set


class TracedGraph:
    """A graph with nodes numbered from 0, built from the standard graph input shape."""

    def __init__(self, tracer: Tracer, id: str, spec: dict) -> None:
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
        tracer.emit(
            "graph.new",
            id=id,
            directed=self.directed,
            nodes=[{"label": n["label"], "x": n.get("x"), "y": n.get("y")} for n in nodes],
            edges=[[u, v, w] for u, v, w in self._edges],
        )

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


class _TracedSeq:
    _kind = "list"

    def __init__(self, tracer: Tracer, id: str, of: str | None) -> None:
        self._t = tracer
        self._id = id
        self._items: list[int] = []
        tracer.emit("seq.new", id=id, kind=self._kind, of=of)

    def size(self) -> int:
        return len(self._items)

    def empty(self) -> bool:
        return not self._items


class TracedQueue(_TracedSeq):
    """A first-in, first-out queue of integers."""

    _kind = "queue"

    def push(self, value: int) -> None:
        self._items.append(value)
        self._t.emit("seq.push_back", id=self._id, value=value)

    def pop(self) -> int:
        value = self._items.pop(0)
        self._t.emit("seq.pop_front", id=self._id)
        return value

    def front(self) -> int:
        return self._items[0]


class TracedList(_TracedSeq):
    """A growing list of integers, for showing output such as a visiting order."""

    _kind = "list"

    def append(self, value: int) -> None:
        self._items.append(value)
        self._t.emit("seq.push_back", id=self._id, value=value)

    def get(self, i: int) -> int:
        return self._items[i]

    def to_list(self) -> list[int]:
        return list(self._items)


class TracedPriorityQueue(_TracedSeq):
    """A queue that always pops the value with the smallest priority.

    Ties go to the smaller value, then to the earlier push, in every language.
    """

    _kind = "priority"

    def __init__(self, tracer: Tracer, id: str, of: str | None) -> None:
        super().__init__(tracer, id, of)
        self._priorities: list[float] = []

    def push(self, value: int, priority: float) -> None:
        i = 0
        while i < len(self._items) and (self._priorities[i], self._items[i]) <= (priority, value):
            i += 1
        self._items.insert(i, value)
        self._priorities.insert(i, priority)
        self._t.emit("seq.insert", id=self._id, i=i, value=value, priority=priority)

    def pop(self) -> int:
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
