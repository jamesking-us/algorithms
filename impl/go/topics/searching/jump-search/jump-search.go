// Jump search: jump ahead in blocks of about the square root of n, then scan one block.
package jumpsearch

import "algoviz"

// integerSqrt returns the largest r with r * r <= n, counted up exactly so every language agrees.
func integerSqrt(n int) int {
	r := 0
	for (r+1)*(r+1) <= n {
		r++
	}
	return r
}

// binarySearchProbes returns how many elements binary search would read to find target, untraced, for
// comparison.
func binarySearchProbes(a *algoviz.Array, target int) int {
	lo := 0
	hi := a.Len() - 1
	probes := 0
	for lo <= hi {
		mid := lo + (hi-lo)/2
		probes++
		if a.Peek(mid) == target {
			break
		}
		if a.Peek(mid) < target {
			lo = mid + 1
		} else {
			hi = mid - 1
		}
	}
	return probes
}

// search returns an index of target in the sorted array a, or -1 if it is absent.
func search(a *algoviz.Array, t *algoviz.Tracer, target int) int {
	t.Set("target", target)
	t.Set("binary search probes", binarySearchProbes(a, target))
	n := a.Len()
	if n == 0 {
		return -1
	}
	step := max(integerSqrt(n), 1)
	t.Set("step", step)
	probes := 0

	// Jump: look at the last element of each block until it is not less than the target.
	start := 0
	end := min(step, n)
	a.Range("block", start, end-1)
	a.Pointer("jump", end-1)
	probes++
	t.Set("probes", probes)
	for a.Get(end-1) < target {
		a.Mark(end-1, "rejected") // the whole block is smaller than the target
		start = end
		if start >= n {
			a.Pointer("jump", -1)
			a.Range("block", 1, 0)
			t.Note("Every block ends below the target: it is not in the array")
			return -1
		}
		end = min(start+step, n)
		a.Range("block", start, end-1)
		a.Pointer("jump", end-1)
		probes++
		t.Set("probes", probes)
	}
	a.Pointer("jump", -1)

	// Scan: the target, if present, is in this block.
	for i := start; i < end; i++ {
		a.Pointer("scan", i)
		probes++
		t.Set("probes", probes)
		value := a.Get(i)
		if value == target {
			a.Mark(i, "path")
			return i
		}
		if value > target {
			break
		}
		a.Mark(i, "rejected")
	}
	a.Pointer("scan", -1)
	t.Note("The scan passed the target's place: it is not in the array")
	return -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Array("a", input.Get("values").Ints()), t, input.Get("target").Int())
}
