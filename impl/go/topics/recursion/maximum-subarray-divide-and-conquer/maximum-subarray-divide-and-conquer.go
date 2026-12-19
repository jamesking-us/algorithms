// Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle.
package maximumsubarraydivideandconquer

import "algoviz"

// run is a run a[start..end] and its sum.
type run struct {
	start, end, sum int
}

// maxSubarray returns the run of a with the largest sum of any non-empty run.
func maxSubarray(a *algoviz.Array, t *algoviz.Tracer) run {
	best := bestIn(a, t, 0, a.Len()-1)
	a.Range("subarray", 0, -1)
	a.Range("crossing", 0, -1)
	a.Range("best", best.start, best.end)
	for i := best.start; i <= best.end; i++ {
		a.Mark(i, "path")
	}
	t.Set("best sum", best.sum)
	return best
}

// bestIn is the run with the largest sum inside a[lo..hi].
func bestIn(a *algoviz.Array, t *algoviz.Tracer, lo, hi int) run {
	t.Enter("best", "lo", lo, "hi", hi)
	a.Range("subarray", lo, hi)
	if lo == hi {
		single := run{lo, lo, a.Get(lo)} // one value: the only run there is
		t.Exit()
		return single
	}
	mid := (lo + hi) / 2
	left := bestIn(a, t, lo, mid)
	right := bestIn(a, t, mid+1, hi)
	a.Range("subarray", lo, hi)
	crossing := bestCrossing(a, lo, mid, hi)
	t.Set("left best", left.sum)
	t.Set("crossing best", crossing.sum)
	t.Set("right best", right.sum)
	answer := left // on a tie, left beats crossing and crossing beats right
	if crossing.sum > answer.sum {
		answer = crossing
	}
	if right.sum > answer.sum {
		answer = right
	}
	a.Range("crossing", 0, -1)
	t.Exit()
	return answer
}

// bestCrossing is the best run that contains both a[mid] and a[mid + 1]: the best end leftwards
// plus the best end rightwards.
func bestCrossing(a *algoviz.Array, lo, mid, hi int) run {
	a.Pointer("mid", mid)
	total := 0
	leftSum := 0
	start := mid
	for i := mid; i >= lo; i-- {
		total += a.Get(i)
		if i == mid || total > leftSum { // the run must hold a[mid], so its first sum always counts
			leftSum = total
			start = i
			a.Range("crossing", start, mid)
		}
	}
	total = 0
	rightSum := 0
	end := mid + 1
	for j := mid + 1; j <= hi; j++ {
		total += a.Get(j)
		if j == mid+1 || total > rightSum {
			rightSum = total
			end = j
			a.Range("crossing", start, end)
		}
	}
	a.Pointer("mid", -1)
	return run{start, end, leftSum + rightSum}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	maxSubarray(t.Array("values", input.Get("values").Ints()), t)
}
