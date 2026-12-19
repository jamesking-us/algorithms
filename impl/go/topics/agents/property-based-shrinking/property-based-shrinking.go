// Property-based testing and shrinking: instead of hand-picked examples, state a property that must
// hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
// variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
// left is a small counterexample that shows the bug with nothing else in the way.
package propertybasedshrinking

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// largestSkippingLast is meant to return the largest element. The loop stops one short, so it never looks
// at the last.
func largestSkippingLast(xs []int) int {
	best := xs[0]
	for i := 1; i < len(xs)-1; i++ {
		if xs[i] > best {
			best = xs[i]
		}
	}
	return best
}

// sumOfFirstThree is meant to return the sum. It copies the list into a buffer with room for three numbers
// first, so anything after the third is left out.
func sumOfFirstThree(xs []int) int {
	buffer := xs[:min(3, len(xs))]
	total := 0
	for _, x := range buffer {
		total += x
	}
	return total
}

// sortDroppingRepeats is meant to sort. It builds the answer by inserting each new value in place, and skips
// a value it has already placed, so repeated values are lost.
func sortDroppingRepeats(xs []int) []int {
	var out []int
	for _, x := range xs {
		at := 0
		for at < len(out) && out[at] < x {
			at++
		}
		if at == len(out) || out[at] != x {
			out = slices.Insert(out, at, x)
		}
	}
	return out
}

// holds is the property of each function under test. True if it holds for this input.
func holds(function string, xs []int) bool {
	switch function {
	case "largest":
		result := largestSkippingLast(xs)
		for _, x := range xs {
			if result < x {
				return false // the largest is at least every element
			}
		}
		return true
	case "sum":
		reversed := slices.Clone(xs)
		slices.Reverse(reversed)
		return sumOfFirstThree(xs) == sumOfFirstThree(reversed) // a sum does not depend on the order
	}
	return len(sortDroppingRepeats(xs)) == len(xs) // sorting keeps every element
}

// show writes a list as Java and Python do: [1, 2, 3].
func show(xs []int) string {
	var parts []string
	for _, x := range xs {
		parts = append(parts, strconv.Itoa(x))
	}
	return "[" + strings.Join(parts, ", ") + "]"
}

type search struct {
	function    string
	t           *algoviz.Tracer
	table       *algoviz.Grid
	verdict     int // the column that says whether the property held
	tried       int
	lastFailing int // the row of the latest candidate that failed
}

func newSearch(function string, width int, t *algoviz.Tracer) *search {
	var columns []string
	for c := 0; c < width; c++ {
		columns = append(columns, strconv.Itoa(c))
	}
	columns = append(columns, "holds?")
	return &search{function: function, t: t, table: t.Table("candidates", []string{}, columns), verdict: width,
		lastFailing: -1}
}

// markSmallest marks the latest candidate that failed: nothing smaller was found.
func (s *search) markSmallest() {
	s.table.Mark(s.lastFailing, s.verdict, "done")
}

// fails runs the property on a candidate and adds it to the table. Return true if the property FAILS.
func (s *search) fails(label string, xs []int) bool {
	s.tried++
	row := s.table.AddRow(label)
	for c := 0; c < len(xs); c++ {
		s.table.Set(row, c, xs[c])
	}
	ok := holds(s.function, xs)
	if ok {
		s.table.SetText(row, s.verdict, "yes")
		s.table.Mark(row, s.verdict, "visited")
	} else {
		s.table.SetText(row, s.verdict, "no")
		s.table.Mark(row, s.verdict, "target")
	}
	if !ok {
		s.lastFailing = row
	}
	return !ok
}

// generate tries random lists until one breaks the property. Return it, or false if tests lists all pass.
func (s *search) generate(tests, maxLength, maxValue int, prng *algoviz.Prng) ([]int, bool) {
	for test := 1; test <= tests; test++ {
		length := 1 + prng.NextInt(maxLength)
		var xs []int
		for k := 0; k < length; k++ {
			xs = append(xs, prng.NextInt(maxValue+1))
		}
		if s.fails("test "+strconv.Itoa(test), xs) {
			return xs, true
		}
	}
	return nil, false
}

// shrink makes a failing input smaller, one accepted step at a time, until no step keeps it failing.
func (s *search) shrink(xs []int) []int {
	step := 0
	improved := true
	for improved {
		improved = false
		i := 0
		for i < len(xs) && len(xs) > 1 { // first try leaving each element out
			step++
			candidate := slices.Delete(slices.Clone(xs), i, i+1)
			if s.fails("drop "+strconv.Itoa(step), candidate) {
				xs = candidate
				improved = true
				s.t.Set("smallest failing", show(xs))
			} else {
				i++
			}
		}
		for i = 0; i < len(xs); i++ { // then try halving each number, for as long as that keeps failing
			for xs[i] > 0 {
				step++
				candidate := slices.Clone(xs)
				candidate[i] = xs[i] / 2
				if !s.fails("halve "+strconv.Itoa(step), candidate) {
					break
				}
				xs = candidate
				improved = true
				s.t.Set("smallest failing", show(xs))
			}
		}
	}
	return xs
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Fails: kept")
	t.Legend("visited", "Holds: discarded")
	t.Legend("done", "Smallest found")
	maxLength := input.Get("max_length").Int()
	tests := input.Get("tests").Int()
	s := newSearch(input.Get("function").Str(), maxLength, t)
	failing, found := s.generate(tests, maxLength, input.Get("max_value").Int(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())))
	if !found {
		t.Note("All " + strconv.Itoa(tests) + " random lists satisfy the property. That is no proof: " +
			"the generator may never produce the input that breaks it")
		return
	}
	t.Set("smallest failing", show(failing))
	t.Note("Test " + strconv.Itoa(s.tried) + " breaks the property with " + show(failing) +
		". Now shrink it: keep any smaller list that still fails")
	smallest := s.shrink(failing)
	s.markSmallest()
	t.Note("No smaller variant of " + show(smallest) + " fails: it is the counterexample to report, after " +
		strconv.Itoa(s.tried) + " lists tried")
}
