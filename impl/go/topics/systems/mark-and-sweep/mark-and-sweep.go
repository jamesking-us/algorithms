// Mark and sweep: a garbage collector that first marks every object reachable from the roots,
// then sweeps the whole heap in address order, putting every object left unmarked on the free list.
package markandsweep

import (
	"strconv"

	"algoviz"
)

// mark sets the mark bit of every object reachable from the roots, depth first with an explicit
// stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order. It returns
// the number of objects marked.
func mark(heap *algoviz.Graph, roots int, marked []bool, stack *algoviz.Stack[int]) int {
	count := 0
	for root := 0; root < roots; root++ {
		heap.MarkNode(root, "pivot")
		for target := range heap.Neighbors(root) {
			count += push(heap, target, marked, stack)
		}
	}
	for !stack.Empty() {
		obj := stack.Pop()
		heap.MarkNode(obj, "done")
		for target := range heap.Neighbors(obj) {
			count += push(heap, target, marked, stack)
		}
	}
	return count
}

// push marks an object and pushes it so that its pointers are traced later. An object that is
// marked already is not pushed again, which is what stops a cycle. It returns 1 if newly marked.
func push(heap *algoviz.Graph, obj int, marked []bool, stack *algoviz.Stack[int]) int {
	if marked[obj] {
		return 0
	}
	marked[obj] = true
	heap.MarkNode(obj, "frontier")
	stack.Push(obj)
	return 1
}

// sweep visits every object in address order. A marked object survives and its mark bit is
// cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
// It returns the number of objects freed.
func sweep(heap *algoviz.Graph, roots int, marked []bool, freeList *algoviz.List[int]) int {
	freed := 0
	for obj := roots; obj < heap.Size(); obj++ {
		if marked[obj] {
			marked[obj] = false
			heap.MarkNode(obj, "idle")
		} else {
			heap.MarkNode(obj, "rejected")
			freeList.Append(obj)
			freed++
		}
	}
	return freed
}

// collect runs one full collection. It returns the free list: the freed objects in address order.
func collect(heap *algoviz.Graph, roots int, t *algoviz.Tracer) []int {
	marked := make([]bool, heap.Size())
	stack := t.Stack("mark stack", "heap")
	freeList := t.List("free list", "heap")
	live := mark(heap, roots, marked, stack)
	t.Set("live", live)
	t.Note("Marking is over: " + strconv.Itoa(live) + " objects are reachable. Now sweep the heap from the lowest address")
	freed := sweep(heap, roots, marked, freeList)
	t.Set("freed", freed)
	return freeList.Values()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Root")
	t.Legend("frontier", "Marked, on the stack")
	t.Legend("done", "Marked")
	t.Legend("rejected", "Free")
	heap := t.Graph("heap", input.Get("heap"))
	collect(heap, input.Get("roots").Int(), t)
}
