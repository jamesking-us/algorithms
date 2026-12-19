// Heapsort: build a max-heap in the array, then repeatedly move its largest value to the end.
package heapsort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	t.Note("Build a max-heap: sift down every parent, from the last one back to the root")
	a.Range("heap", 0, n-1)
	for i := n/2 - 1; i >= 0; i-- {
		siftDown(a, i, n)
	}
	t.Note("Repeat: swap the largest value to the end of the heap, shrink the heap, repair it")
	for end := n - 1; end > 0; end-- {
		a.Swap(0, end)
		a.Mark(end, "done")
		a.Range("heap", 0, end-1)
		siftDown(a, 0, end)
	}
	a.Range("heap", 0, -1)
	if n > 0 {
		a.Mark(0, "done")
	}
}

// siftDown lets a[i] sink until neither child is larger. The heap is a[0..n-1]; i's children are 2i+1 and 2i+2.
func siftDown(a *algoviz.Array, i, n int) {
	for 2*i+1 < n {
		child := 2*i + 1
		if child+1 < n && a.Less(child, child+1) {
			child++ // the larger of the two children
		}
		if !a.Less(i, child) {
			break
		}
		a.Swap(i, child)
		i = child
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints(), "heap"), t)
}
