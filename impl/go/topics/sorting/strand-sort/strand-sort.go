// Strand sort: pull an increasing strand out of the input, merge it into the output, and repeat.
package strandsort

import "algoviz"

// sort sorts a. Values not yet pulled stay packed at the front of a; the sorted output grows at its back.
func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	strand := t.Array("strand", make([]int, n))
	strand.Extent(0, n)
	remaining := n  // a[0..remaining-1] is still unsorted
	sortedFrom := n // a[sortedFrom..n-1] is sorted
	strands := 0
	t.Note("Pull an increasing strand out of the unsorted front of a, then merge it into the sorted back")
	for remaining > 0 {
		strands++
		t.Set("strands", strands)
		length := pullStrand(a, strand, remaining)
		remaining -= length
		merge(a, strand, length, sortedFrom)
		sortedFrom -= length
	}
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
	a.Range("sorted", 0, -1)
}

// pullStrand moves an increasing strand out of a[0..remaining-1] into `strand`: the first value, then every
// value at least as large as the last one taken. The rest close up at the front. It returns its length.
func pullStrand(a, strand *algoviz.Array, remaining int) int {
	a.Pointer("read", 0)
	first := a.Get(0)
	strand.Set(0, first)
	length := 1
	last := first
	keep := 0 // values that stay are packed into a[0..keep-1]
	for i := 1; i < remaining; i++ {
		a.Pointer("read", i)
		value := a.Get(i)
		if value >= last {
			strand.Set(length, value)
			length++
			last = value
		} else {
			if keep != i {
				a.Set(keep, value)
			}
			keep++
		}
	}
	a.Pointer("read", -1)
	a.Range("unsorted", 0, keep-1)
	return length
}

// merge merges the strand with the sorted a[sortedFrom..n-1] into a[sortedFrom-length..n-1], front to back.
// The slots just before the sorted part are free: exactly `length` values left the unsorted part.
func merge(a, strand *algoviz.Array, length, sortedFrom int) {
	n := a.Len()
	k := sortedFrom - length // next slot to fill
	i := sortedFrom          // next sorted value
	j := 0                   // next strand value
	a.Range("sorted", k, n-1)
	for j < length { // once the strand is used up, the rest of the sorted part is already in place
		take := strand.Get(j)
		if i < n {
			here := a.Get(i)
			if here <= take {
				take = here
				i++
			} else {
				j++
			}
		} else {
			j++
		}
		a.Set(k, take)
		k++
	}
	strand.Extent(0, strand.Len())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
