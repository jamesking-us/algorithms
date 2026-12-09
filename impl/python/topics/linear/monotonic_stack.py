"""Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
for every position, the next greater value to its right, or the largest rectangle under a histogram."""

from algoviz import TracedArray, TracedStack, Tracer


def next_greater(values: TracedArray, answer: TracedArray, stack: TracedStack) -> None:
    """Write into `answer` the first value to the right of each position that is greater than it,
    or -1 if there is none.

    The stack holds the positions still waiting for their answer. Their values never increase from
    the bottom to the top, so a new value that beats the top has found the answer for it, and may
    go on to beat the positions below it too.
    """
    for i in range(values.size()):
        values.pointer("i", i)
        while not stack.empty() and values.less(stack.top(), i):
            j = stack.pop()
            value = values.get(i)
            answer.set(j, value)
            values.mark(j, "done")
        stack.push(i)
        values.mark(i, "frontier")
    values.pointer("i", -1)
    # Whatever is left on the stack has nothing greater to its right: its answer stays -1.
    while not stack.empty():
        j = stack.pop()
        values.mark(j, "rejected")


def largest_rectangle(heights: TracedArray, stack: TracedStack, t: Tracer) -> int:
    """The largest area of a rectangle that fits under the bars of a histogram, each one unit wide.

    The stack holds positions whose heights never decrease from the bottom to the top. When a
    lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
    from just after the bar below it on the stack to just before i: that is as far as it reaches.
    """
    n = heights.size()
    best = 0
    best_lo, best_hi = 0, -1
    for i in range(n + 1):
        heights.pointer("i", i if i < n else -1)
        # Past the last bar comes an imaginary bar of height 0, lower than all of them.
        while not stack.empty() and (i == n or heights.less(i, stack.top())):
            top = stack.pop()
            height = heights.get(top)
            left = 0 if stack.empty() else stack.top() + 1
            area = height * (i - left)
            heights.mark(top, "done")
            heights.range("rectangle", left, i - 1)
            t.set("area", f"{height} x {i - left} = {area}")
            if area > best:
                best = area
                best_lo, best_hi = left, i - 1
                t.set("best", best)
        if i < n:
            stack.push(i)
            heights.mark(i, "frontier")
    heights.range("rectangle", best_lo, best_hi)
    t.set("area", None)
    return best


def run(input: dict, t: Tracer) -> None:
    values = input["values"]
    if input["problem"] == "histogram":
        t.legend("frontier", "On the stack")
        t.legend("done", "Measured")
        heights = t.array("heights", values)
        stack = t.stack("stack")
        t.set("best", 0)
        best = largest_rectangle(heights, stack, t)
        t.note(f"The largest rectangle has area {best}")
    else:
        t.legend("frontier", "Waiting")
        t.legend("done", "Answered")
        t.legend("rejected", "Nothing greater")
        array = t.array("values", values)
        answer = t.array("next greater", [-1] * len(values))
        stack = t.stack("stack")
        next_greater(array, answer, stack)
