// Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n).
package smoothsort

import (
	"strconv"

	"algoviz"
)

// leonardo holds the Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds
// L(k) values.
var leonardo = leonardoNumbers()

func leonardoNumbers() []int {
	l := []int{1, 1}
	for l[len(l)-1] < 1<<30 {
		l = append(l, l[len(l)-1]+l[len(l)-2]+1)
	}
	return l
}

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	// The array is a row of heaps, left to right, of strictly decreasing orders (except that the
	// last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
	// heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
	var orders []int
	shown := newRanges()
	t.Note("Grow: add each value as a new heap, or as the root over the last two heaps")
	for end := 0; end < n; end++ {
		m := len(orders)
		if m >= 2 && orders[m-2] == orders[m-1]+1 {
			k := orders[m-1]
			orders = orders[:m-1]
			orders[m-2] = k + 2 // the two last heaps and the new value make one heap
		} else if m >= 1 && orders[m-1] == 1 {
			orders = append(orders, 0)
		} else {
			orders = append(orders, 1)
		}
		shown.update(a, orders, end)
		rectify(a, orders, len(orders)-1, end)
	}
	t.Note("Shrink: the largest root is at the end; take it off and expose its two subheaps")
	for end := n - 1; end >= 0; end-- {
		k := orders[len(orders)-1]
		orders = orders[:len(orders)-1]
		a.Mark(end, "done")
		if k >= 2 {
			orders = append(orders, k-1, k-2)
			shown.update(a, orders, end-1)
			rectify(a, orders, len(orders)-2, end-1-leonardo[k-2])
			rectify(a, orders, len(orders)-1, end-1)
		} else {
			shown.update(a, orders, end-1)
		}
	}
}

// rectify: heap h (root at `root`) has a new root. Move it left along the roots until the roots
// increase from left to right, then let it sink into the heap where it stops.
func rectify(a *algoviz.Array, orders []int, h, root int) {
	for h > 0 {
		previous := root - leonardo[orders[h]] // the root of the heap to the left
		k := orders[h]
		largest := root // the largest of this root and its two children
		if k >= 2 {
			right := root - 1
			left := right - leonardo[k-2]
			if a.Less(largest, left) {
				largest = left
			}
			if a.Less(largest, right) {
				largest = right
			}
		}
		if !a.Less(largest, previous) {
			break
		}
		a.Swap(previous, root)
		root = previous
		h--
	}
	siftDown(a, root, orders[h])
}

// siftDown lets a[root] sink into its heap of order k until neither child is larger.
func siftDown(a *algoviz.Array, root, k int) {
	for k >= 2 {
		right := root - 1
		left := right - leonardo[k-2]
		child := left
		childOrder := k - 1
		if a.Less(left, right) {
			child = right
			childOrder = k - 2
		}
		if !a.Less(root, child) {
			break
		}
		a.Swap(root, child)
		root = child
		k = childOrder
	}
}

// ranges are the brackets under the array, one per heap, named by the heap's order: L3 holds 5 values.
type ranges struct {
	lo, hi []int
}

func filled() []int {
	a := make([]int, len(leonardo))
	for i := range a {
		a[i] = -1
	}
	return a
}

func newRanges() *ranges {
	return &ranges{lo: filled(), hi: filled()}
}

// update shows the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded.
func (r *ranges) update(a *algoviz.Array, orders []int, end int) {
	newLo := filled()
	newHi := filled()
	start := end + 1
	for h := len(orders) - 1; h >= 0; h-- {
		k := orders[h]
		newHi[k] = start - 1
		start -= leonardo[k]
		newLo[k] = start
	}
	for k := 0; k < len(leonardo); k++ { // first remove the brackets of heaps that are gone
		if r.hi[k] >= 0 && newHi[k] < 0 {
			a.Range("L"+strconv.Itoa(k), 0, -1)
		}
	}
	for _, k := range orders { // then draw new or moved ones, left to right
		if newLo[k] != r.lo[k] || newHi[k] != r.hi[k] {
			a.Range("L"+strconv.Itoa(k), newLo[k], newHi[k])
		}
	}
	r.lo = newLo
	r.hi = newHi
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
