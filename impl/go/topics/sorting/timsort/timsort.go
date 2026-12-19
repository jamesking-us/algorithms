// Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced.
package timsort

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// run is a run: where it starts, and its length.
type run struct {
	start, length int
}

// sort sorts a. Stable: equal values keep their order. Runs shorter than minRun are extended to it.
// CPython and Java choose minRun between 32 and 64 from the length of the array.
func sort(a *algoviz.Array, t *algoviz.Tracer, minRun int) {
	n := a.Len()
	buffer := t.Array("buffer", make([]int, n)) // scratch space for merging, empty between merges
	buffer.Extent(0, n)
	// The stack: runs[0] is at the bottom and starts at index 0, each run starts where the one below ends.
	var runs []run
	lo := 0
	if n > 0 {
		a.Range("rest", 0, n-1) // the part of the input that is not in a run yet
	}
	for lo < n {
		length := countRun(a, t, lo)
		a.Range(runName(len(runs)), lo, lo+length-1)
		forced := min(minRun, n-lo)
		if length < forced {
			t.Note("Only " + strconv.Itoa(length) + " in order: extend the run to " + strconv.Itoa(forced) + " values by insertion sort")
			a.Range(runName(len(runs)), lo, lo+forced-1)
			insertionSort(a, lo, lo+forced-1, lo+length)
			length = forced
		}
		runs = append(runs, run{lo, length})
		lo += length
		a.Range("rest", lo, n-1)
		t.Set("run lengths", lengths(runs))
		mergeCollapse(a, buffer, t, &runs)
	}
	if len(runs) > 1 {
		t.Note("The input is used up: merge the runs that are left, from the top of the stack down")
	}
	for len(runs) > 1 {
		k := len(runs) - 2
		if k > 0 && runs[k-1].length < runs[k+1].length {
			k--
		}
		mergeAt(a, buffer, t, &runs, k)
	}
	if n > 0 {
		a.Range(runName(0), 0, -1)
	}
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

// countRun returns the length of the run that starts at lo. A strictly falling run is reversed, so every run
// ends up rising.
func countRun(a *algoviz.Array, t *algoviz.Tracer, lo int) int {
	n := a.Len()
	hi := lo + 1
	if hi == n {
		return 1
	}
	if a.Less(hi, lo) {
		// Falling. It must fall strictly: reversing a run that held equal values would swap their order.
		for hi+1 < n && a.Less(hi+1, hi) {
			hi++
		}
		t.Note("Positions " + strconv.Itoa(lo) + " to " + strconv.Itoa(hi) + " fall strictly: reverse them to make a rising run")
		for i, j := lo, hi; i < j; i, j = i+1, j-1 {
			a.Swap(i, j)
		}
	} else {
		for hi+1 < n && !a.Less(hi+1, hi) {
			hi++
		}
	}
	return hi - lo + 1
}

// insertionSort sorts a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place
// by binary search.)
func insertionSort(a *algoviz.Array, lo, hi, start int) {
	for i := start; i <= hi; i++ {
		j := i
		for j > lo && a.Less(j, j-1) {
			a.Swap(j-1, j)
			j--
		}
	}
}

// mergeCollapse merges until, reading down the stack, each run is longer than the one above it
// and longer than the two above it together.
func mergeCollapse(a, buffer *algoviz.Array, t *algoviz.Tracer, runs *[]run) {
	for len(*runs) > 1 {
		r := *runs
		k := len(r) - 2 // r[k] and r[k + 1] are the top two
		x := r[k].length
		y := r[k+1].length
		var reason string
		if k > 0 && r[k-1].length <= x+y {
			w := r[k-1].length
			reason = "Lengths " + strconv.Itoa(w) + ", " + strconv.Itoa(x) + ", " + strconv.Itoa(y) + ": " +
				strconv.Itoa(w) + " is not more than " + strconv.Itoa(x) + " + " + strconv.Itoa(y)
			if w < y {
				k-- // merge the middle run into the shorter of its neighbours
			}
		} else if k > 1 && r[k-2].length <= r[k-1].length+x {
			v := r[k-2].length
			w := r[k-1].length
			reason = "Lengths " + strconv.Itoa(v) + ", " + strconv.Itoa(w) + ", " + strconv.Itoa(x) + ": " +
				strconv.Itoa(v) + " is not more than " + strconv.Itoa(w) + " + " + strconv.Itoa(x)
			if w < y {
				k--
			}
		} else if x <= y {
			reason = "Lengths " + strconv.Itoa(x) + ", " + strconv.Itoa(y) + ": " + strconv.Itoa(x) + " is not more than " + strconv.Itoa(y)
		} else {
			break
		}
		t.Note(reason + ". Merge the " + runName(k) + " with the " + runName(k+1))
		mergeAt(a, buffer, t, runs, k)
	}
}

// mergeAt merges runs[k] with runs[k + 1], the run that follows it in the array, and closes the gap in the stack.
func mergeAt(a, buffer *algoviz.Array, t *algoviz.Tracer, runs *[]run, k int) {
	left := (*runs)[k]
	right := (*runs)[k+1]
	merge(a, buffer, left.start, right.start, right.start+right.length-1)
	(*runs)[k] = run{left.start, left.length + right.length}
	*runs = slices.Delete(*runs, k+1, k+2)
	r := *runs
	a.Range(runName(len(r)), 0, -1)
	for i := k; i < len(r); i++ {
		a.Range(runName(i), r[i].start, r[i].start+r[i].length-1)
	}
	t.Set("run lengths", lengths(r))
}

// merge merges the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order.
func merge(a, buffer *algoviz.Array, lo, mid, hi int) {
	left := mid - lo
	count := hi - lo + 1
	buffer.Range("left run", 0, left-1)
	buffer.Range("right run", left, count-1)
	for c := 0; c < count; c++ {
		buffer.Set(c, a.Get(lo+c))
	}
	i := 0
	j := left
	k := lo
	for i < left { // once the left run is used up, what remains of the right run is already in place
		// Take from the right run only if its value is strictly smaller, so equal values keep their order.
		if j < count && buffer.Less(j, i) {
			a.Set(k, buffer.Get(j))
			j++
		} else {
			a.Set(k, buffer.Get(i))
			i++
		}
		k++
	}
	buffer.Range("left run", 0, -1)
	buffer.Range("right run", 0, -1)
	buffer.Extent(0, buffer.Len())
}

// runName is what the run at this height of the stack is called on screen: "1st run" is the bottom one.
func runName(depth int) string {
	suffixes := []string{"st", "nd", "rd"}
	suffix := "th"
	if depth < 3 {
		suffix = suffixes[depth]
	}
	return strconv.Itoa(depth+1) + suffix + " run"
}

func lengths(runs []run) string {
	parts := make([]string, len(runs))
	for i, r := range runs {
		parts[i] = strconv.Itoa(r.length)
	}
	return strings.Join(parts, ", ")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t, input.Get("min_run").Int())
}
