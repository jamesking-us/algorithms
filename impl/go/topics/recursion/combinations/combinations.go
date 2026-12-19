// Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k.
package combinations

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// find returns every k-element subset of the values, each in the order the values appear.
func find(a *algoviz.Array, t *algoviz.Tracer, k int) [][]int {
	chosen := t.Stack("chosen")
	var found [][]int
	var picked []int
	choose(a, t, chosen, k, 0, &picked, &found)
	a.Range("candidates", 0, -1)
	return found
}

// choose: the values in picked are chosen. Choose the rest from positions start and later.
func choose(a *algoviz.Array, t *algoviz.Tracer, chosen *algoviz.Stack[int], k, start int, picked *[]int, found *[][]int) {
	need := k - len(*picked)
	t.Enter("choose", "start", start, "need", need)
	if need == 0 {
		*found = append(*found, slices.Clone(*picked)) // k values chosen: one combination
		t.Set("combinations", len(*found))
		var texts []string
		for _, v := range *picked {
			texts = append(texts, strconv.Itoa(v))
		}
		t.Set("latest", strings.Join(texts, ", "))
		t.Exit()
		return
	}
	n := a.Len()
	a.Range("candidates", start, n-1)
	for i := start; i < n; i++ {
		if n-i < need {
			// Prune: fewer values are left than are still needed, so no choice from here can succeed.
			a.Range("too few left", i, n-1)
			a.Range("too few left", 0, -1)
			break
		}
		value := a.Get(i)
		*picked = append(*picked, value)
		chosen.Push(value)
		a.Mark(i, "path")
		choose(a, t, chosen, k, i+1, picked, found)
		a.Range("candidates", start, n-1)
		*picked = (*picked)[:len(*picked)-1] // undo the choice, so the next value takes its place
		chosen.Pop()
		a.Mark(i, "idle")
	}
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	a := t.Array("values", input.Get("values").Ints())
	t.Legend("path", "Chosen")
	find(a, t, input.Get("k").Int())
}
