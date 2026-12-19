// Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
// to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
// chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
// finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
// certain elements in a certain order.
package deltadebugging

import (
	"slices"
	"strconv"

	"algoviz"
)

// fails is a stand-in for running the program: it fails when the elements of `trigger` all occur in the
// input, in that order, with anything in between.
func fails(candidate, trigger []string) bool {
	matched := 0
	for _, element := range candidate {
		if matched < len(trigger) && element == trigger[matched] {
			matched++
		}
	}
	return matched == len(trigger)
}

type reducer struct {
	elements []string
	trigger  []string
	t        *algoviz.Tracer
	table    *algoviz.Grid
	verdict  int // the column that says whether the program failed
	tests    int
	passed   [][]int // the inputs already seen to pass, which need no second run
	smallest int     // the row of the smallest failing input so far
}

func newReducer(elements, trigger []string, t *algoviz.Tracer) *reducer {
	columns := []string{}
	for i := 0; i < len(elements); i++ {
		columns = append(columns, strconv.Itoa(i+1))
	}
	columns = append(columns, "fails?")
	return &reducer{elements: elements, trigger: trigger, t: t, table: t.Table("tests", []string{}, columns),
		verdict: len(elements), smallest: -1}
}

// markSmallest marks the smallest failing input: the latest test that failed.
func (r *reducer) markSmallest(kept []int) {
	for _, i := range kept {
		r.table.Mark(r.smallest, i, "done")
	}
	r.table.Mark(r.smallest, r.verdict, "done")
}

// test runs the program on the elements numbered in `kept`, a part of the `current` input, and adds the
// test to the table. Return true if the program still fails. An input that has passed before is not run
// again.
func (r *reducer) test(label string, kept, current []int) bool {
	for _, p := range r.passed {
		if slices.Equal(p, kept) {
			return false
		}
	}
	row := r.table.AddRow(label)
	at := 0
	candidate := []string{}
	for _, i := range current {
		if at < len(kept) && kept[at] == i {
			r.table.SetText(row, i, r.elements[i])
			candidate = append(candidate, r.elements[i])
			at++
		} else {
			r.table.Mark(row, i, "rejected")
		}
	}
	failed := fails(candidate, r.trigger)
	r.tests++
	r.t.Set("tests run", r.tests)
	if failed {
		r.table.SetText(row, r.verdict, "yes")
		r.table.Mark(row, r.verdict, "target")
	} else {
		r.table.SetText(row, r.verdict, "no")
		r.table.Mark(row, r.verdict, "visited")
	}
	if failed {
		r.smallest = row
		r.t.Set("smallest failing", len(kept))
	} else {
		r.passed = append(r.passed, kept)
	}
	return failed
}

// ddmin reduces the input to elements that are all needed. Return their numbers; removing any one of
// them makes the failure go away.
func (r *reducer) ddmin() []int {
	current := []int{}
	for i := 0; i < len(r.elements); i++ {
		current = append(current, i)
	}
	pieces := 2 // how many chunks the input is cut into
	for len(current) >= 2 {
		size := len(current)
		chunks := [][]int{}
		for k := 0; k < pieces; k++ {
			chunks = append(chunks, slices.Clone(current[k*size/pieces:(k+1)*size/pieces]))
		}
		reduced := false
		for k := 0; k < pieces; k++ { // does one chunk fail alone?
			if r.test("only "+strconv.Itoa(k+1)+" of "+strconv.Itoa(pieces), chunks[k], current) {
				current = chunks[k]
				pieces = 2
				reduced = true
				break
			}
		}
		if !reduced && pieces > 2 { // does the input fail without one chunk? (With two chunks that is the other chunk.)
			for k := 0; k < pieces; k++ {
				rest := []int{}
				for _, i := range current {
					if !slices.Contains(chunks[k], i) {
						rest = append(rest, i)
					}
				}
				if r.test("drop "+strconv.Itoa(k+1)+" of "+strconv.Itoa(pieces), rest, current) {
					current = rest
					pieces--
					reduced = true
					break
				}
			}
		}
		if !reduced {
			if pieces >= len(current) {
				break // every chunk is one element, and none can go
			}
			pieces = min(2*pieces, len(current))
		}
	}
	return current
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Left out of this test")
	t.Legend("target", "Still fails: keep this input")
	t.Legend("visited", "Passes: put it back")
	t.Legend("done", "Smallest failing input")
	elements := input.Get("elements").Strs()
	r := newReducer(elements, input.Get("trigger").Strs(), t)
	everything := []int{}
	for i := 0; i < len(elements); i++ {
		everything = append(everything, i)
	}
	if !r.test("input", everything, everything) {
		t.Note("The program passes on this input: there is no failure to reduce")
		return
	}
	smallest := r.ddmin()
	r.markSmallest(smallest)
	t.Note("Reduced from " + strconv.Itoa(len(elements)) + " elements to " + strconv.Itoa(len(smallest)) +
		": the program passes if any one more is removed. That took " + strconv.Itoa(r.tests) + " tests")
}
