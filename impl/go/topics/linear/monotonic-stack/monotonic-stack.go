// Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
// for every position, the next greater value to its right, or the largest rectangle under a histogram.
package monotonicstack

import (
	"algoviz"
	"strconv"
)

// nextGreater writes into answer the first value to the right of each position that is greater
// than it, or -1 if there is none.
//
// The stack holds the positions still waiting for their answer. Their values never increase from
// the bottom to the top, so a new value that beats the top has found the answer for it, and may
// go on to beat the positions below it too.
func nextGreater(values, answer *algoviz.Array, stack *algoviz.Stack[int]) {
	for i := 0; i < values.Len(); i++ {
		values.Pointer("i", i)
		for !stack.Empty() && values.Less(stack.Top(), i) {
			j := stack.Pop()
			value := values.Get(i)
			answer.Set(j, value)
			values.Mark(j, "done")
		}
		stack.Push(i)
		values.Mark(i, "frontier")
	}
	values.Pointer("i", -1)
	// Whatever is left on the stack has nothing greater to its right: its answer stays -1.
	for !stack.Empty() {
		j := stack.Pop()
		values.Mark(j, "rejected")
	}
}

// largestRectangle returns the largest area of a rectangle that fits under the bars of a
// histogram, each one unit wide.
//
// The stack holds positions whose heights never decrease from the bottom to the top. When a
// lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
// from just after the bar below it on the stack to just before i: that is as far as it reaches.
func largestRectangle(heights *algoviz.Array, stack *algoviz.Stack[int], t *algoviz.Tracer) int {
	n := heights.Len()
	best := 0
	bestLo := 0
	bestHi := -1
	for i := 0; i <= n; i++ {
		if i < n {
			heights.Pointer("i", i)
		} else {
			heights.Pointer("i", -1)
		}
		// Past the last bar comes an imaginary bar of height 0, lower than all of them.
		for !stack.Empty() && (i == n || heights.Less(i, stack.Top())) {
			top := stack.Pop()
			height := heights.Get(top)
			left := 0
			if !stack.Empty() {
				left = stack.Top() + 1
			}
			area := height * (i - left)
			heights.Mark(top, "done")
			heights.Range("rectangle", left, i-1)
			t.Set("area", strconv.Itoa(height)+" x "+strconv.Itoa(i-left)+" = "+strconv.Itoa(area))
			if area > best {
				best = area
				bestLo = left
				bestHi = i - 1
				t.Set("best", best)
			}
		}
		if i < n {
			stack.Push(i)
			heights.Mark(i, "frontier")
		}
	}
	heights.Range("rectangle", bestLo, bestHi)
	t.Set("area", nil)
	return best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	values := input.Get("values").Ints()
	if input.Get("problem").Str() == "histogram" {
		t.Legend("frontier", "On the stack")
		t.Legend("done", "Measured")
		heights := t.Array("heights", values)
		stack := t.Stack("stack")
		t.Set("best", 0)
		best := largestRectangle(heights, stack, t)
		t.Note("The largest rectangle has area " + strconv.Itoa(best))
	} else {
		t.Legend("frontier", "Waiting")
		t.Legend("done", "Answered")
		t.Legend("rejected", "Nothing greater")
		array := t.Array("values", values)
		none := make([]int, len(values))
		for i := range none {
			none[i] = -1
		}
		answer := t.Array("next greater", none)
		stack := t.Stack("stack")
		nextGreater(array, answer, stack)
	}
}
