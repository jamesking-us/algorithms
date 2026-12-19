// Boyer-Moore majority vote: one candidate and one counter find the value held by more than half.
package boyermooremajorityvote

import "algoviz"

// majority returns the value that fills more than half of a, or -1 if there is none. Values are
// >= 0.
func majority(a *algoviz.Array, t *algoviz.Tracer) int {
	// Pass 1: each value votes for the candidate or against it; a new candidate starts at zero votes.
	candidate := -1
	count := 0
	held := -1
	for i := 0; i < a.Len(); i++ {
		a.Pointer("i", i)
		value := a.Get(i)
		if count == 0 {
			if held >= 0 {
				a.Mark(held, "idle")
			}
			candidate = value
			held = i
			a.Mark(held, "pivot")
			t.Set("candidate", candidate)
		}
		if value == candidate {
			count++
		} else {
			count--
		}
		t.Set("count", count)
	}
	a.Pointer("i", -1)

	// Pass 2: the survivor is the only possible majority. Count it to be sure.
	occurrences := 0
	for i := 0; i < a.Len(); i++ {
		a.Pointer("i", i)
		if a.Get(i) == candidate {
			occurrences++
			a.Mark(i, "target")
			t.Set("occurrences", occurrences)
		} else {
			a.Mark(i, "rejected")
		}
	}
	a.Pointer("i", -1)
	if 2*occurrences > a.Len() {
		t.Set("majority", candidate)
		return candidate
	}
	t.Note("The candidate fills only half or less: there is no majority")
	return -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	majority(t.Array("a", input.Get("values").Ints()), t)
}
