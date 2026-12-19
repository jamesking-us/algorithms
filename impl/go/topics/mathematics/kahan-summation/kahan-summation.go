// Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
// the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
// first and adding in pairs, against the exact sum.
//
// The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
// computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart.
package kahansummation

import (
	"slices"
	"strconv"

	"algoviz"
)

// pairwise is the sum of values[lo..hi), as the sum of its two halves.
func pairwise(values []float64, lo, hi int) float64 {
	if hi-lo == 1 {
		return values[lo]
	}
	mid := (lo + hi) / 2
	left := pairwise(values, lo, mid)
	right := pairwise(values, mid, hi)
	return left + right
}

func abs(x int64) int64 {
	if x < 0 {
		return -x
	}
	return x
}

// smallestFirst is the terms in order of size, smallest first, ties in their original order (insertion sort).
func smallestFirst(terms []int64) []int64 {
	order := slices.Clone(terms)
	for i := 1; i < len(order); i++ {
		k := i
		for k > 0 && abs(order[k-1]) > abs(order[k]) {
			order[k-1], order[k] = order[k], order[k-1]
			k--
		}
	}
	return order
}

// summation adds the terms four ways and returns the error of each (naive, smallest first, pairwise and Kahan), and
// last the error of the double nearest to the exact sum.
func summation(terms []int64, t *algoviz.Tracer) []int64 {
	n := len(terms)
	chart := t.Plot("running error", []string{"naive", "smallest first", "Kahan", "compensation"},
		"terms added", "computed - exact", algoviz.Steps("naive", "smallest first", "Kahan", "compensation"))
	table := t.Table("results", []string{"naive", "smallest first", "pairwise", "Kahan", "nearest double"}, []string{"error"})
	ordered := smallestFirst(terms)
	var exact int64 // the true running sum, in 64-bit integers
	var exactSorted int64
	naive := 0.0
	sortedSum := 0.0
	total := 0.0 // Kahan's running sum
	c := 0.0     // Kahan's compensation: minus the part of the sum that has been rounded away
	for i := 0; i < n; i++ {
		x := float64(terms[i])
		exact += terms[i]
		exactSorted += ordered[i]
		naive = naive + x
		sortedSum = sortedSum + float64(ordered[i])
		y := x - c          // the term, corrected by what the last addition lost
		s := total + y      // big + small: the low bits of y are lost here
		c = (s - total) - y // (what was really added) - (what we meant to add)
		total = s
		chart.Add("naive", float64(i+1), float64(int64(naive)-exact))
		chart.Add("smallest first", float64(i+1), float64(int64(sortedSum)-exactSorted))
		chart.Add("Kahan", float64(i+1), float64(int64(total)-exact))
		chart.Add("compensation", float64(i+1), float64(-int64(c)))
	}
	values := make([]float64, n)
	for i := 0; i < n; i++ {
		values[i] = float64(terms[i])
	}
	inPairs := pairwise(values, 0, n)
	results := []int64{int64(naive), int64(sortedSum), int64(inPairs), int64(total)}
	errors := make([]int64, 5)
	for row := 0; row < 4; row++ {
		e := results[row] - exact
		errors[row] = e
		table.Set(row, 0, int(e))
		if e == 0 {
			table.Mark(row, 0, "done")
		} else {
			table.Mark(row, 0, "rejected")
		}
	}
	nearest := int64(float64(exact)) // the exact sum rounded once: the best any sum of doubles can return
	table.Set(4, 0, int(nearest-exact))
	t.Set("exact sum", strconv.FormatInt(exact, 10))
	errors[4] = nearest - exact
	return errors
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Exact")
	t.Legend("rejected", "Off")
	items := input.Get("terms").Items()
	terms := make([]int64, len(items))
	for i := range terms {
		terms[i] = int64(items[i].Int())
	}
	t.Note("Add " + strconv.Itoa(len(terms)) + " whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it " +
		"2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one")
	errors := summation(terms, t)
	t.Set("naive error", int(errors[0]))
	t.Set("Kahan error", int(errors[3]))
	text := func(v int64) string { return strconv.FormatInt(v, 10) }
	t.Note("Off by: naive " + text(errors[0]) + ", smallest first " + text(errors[1]) + ", pairwise " + text(errors[2]) + ", Kahan " +
		text(errors[3]))
	if errors[4] == 0 {
		t.Note("The exact sum is itself a double, so a perfect method would be off by 0")
	} else {
		t.Note("The exact sum falls between two doubles: the nearer is off by " + text(errors[4]) +
			", and no method can do better")
	}
	if errors[3] != errors[4] {
		var size int64
		for _, v := range terms {
			size += abs(v)
		}
		t.Note("Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, " + text(size) +
			" here, not of the sum itself: when terms cancel, the compensation is rounded away too")
	}
}
