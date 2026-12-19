// Merge queue: branches written side by side by different agents are merged into main one at a time.
// The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
// line that main changed after the branch was cut), runs the tests on the rebased result, and merges
// it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
// and its test outcome is given by the input.
package mergequeue

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	baseCol  = 0 // the columns of the branches table
	triesCol = 1
	stateCol = 2
)

// change is one range of lines a branch changes, lines counted from 1.
type change struct {
	file int
	lo   int
	hi   int
}

// process works the queue until it is empty. Branches are numbered from 1; changes[b - 1] lists what
// branch b changes. tests[b - 1] is "pass" or "fail" for the branch on its own, and breaksWith[b - 1]
// names a branch whose presence on main makes this branch's tests fail the first time (0 for none). A
// branch that is sent back returns to the end of the queue once if resubmit is set. It returns the
// branches in the order they were merged, and the final state of every branch: "main" or "out".
func process(main, board *algoviz.Grid, queue *algoviz.Queue[int], merged *algoviz.List[int], t *algoviz.Tracer,
	files []string, changes [][]change, tests []string, breaksWith []int, resubmit bool) ([]int, []string) {
	n := len(changes)
	version := 0                 // the number of merges main has had
	mergedAt := make([]int, n+1) // the version of main each branch made, 0 while it is not merged
	base := make([]int, n+1)     // the version of main each branch was cut from
	tries := make([]int, n+1)
	state := make([]string, n)
	for b := range state {
		state[b] = "wait"
	}
	runs := 0
	t.Set("main version", version)
	for b := 1; b <= n; b++ {
		queue.Push(b)
		board.Set(b-1, baseCol, 0)
		board.SetText(b-1, stateCol, "wait")
	}
	for !queue.Empty() {
		b := queue.Pop()
		tries[b]++
		board.Set(b-1, triesCol, tries[b])
		board.Mark(b-1, stateCol, "active")
		// Rebase on main: every line the branch changes must be as it was when the branch was cut.
		clash := 0
		for _, ch := range changes[b-1] {
			line := ch.lo
			for line <= ch.hi && clash == 0 {
				owner := main.Get(ch.file, line-1)
				if owner != 0 && mergedAt[owner] > base[b] {
					clash = owner
					t.Note("Merge conflict: B" + strconv.Itoa(b) + " changes line " + strconv.Itoa(line) + " of " +
						files[ch.file] + ", which B" + strconv.Itoa(owner) + " changed on main after B" + strconv.Itoa(b) +
						" was cut")
				}
				line++
			}
			if clash != 0 {
				break
			}
		}
		passed := false
		if clash == 0 { // the quality gate: the tests run on the branch as rebased, not as written
			runs++
			t.Set("test runs", runs)
			other := breaksWith[b-1]
			if tests[b-1] != "pass" {
				t.Note("The tests of B" + strconv.Itoa(b) + " fail")
			} else if other != 0 && mergedAt[other] > 0 && tries[b] == 1 {
				t.Note("B" + strconv.Itoa(b) + " passed its tests on its own, but on top of B" + strconv.Itoa(other) +
					" they fail: only testing the rebased result shows it")
			} else {
				passed = true
			}
		}
		if passed {
			version++
			mergedAt[b] = version
			for _, ch := range changes[b-1] {
				for line := ch.lo; line <= ch.hi; line++ {
					main.Set(ch.file, line-1, b)
				}
			}
			merged.Append(b)
			t.Set("main version", version)
			state[b-1] = "main"
			board.SetText(b-1, stateCol, "main")
			board.Mark(b-1, stateCol, "done")
		} else if resubmit && tries[b] == 1 { // back to its agent, which redoes the work on today's main
			base[b] = version
			board.Set(b-1, baseCol, version)
			board.SetText(b-1, stateCol, "back")
			board.Mark(b-1, stateCol, "frontier")
			queue.Push(b)
		} else {
			state[b-1] = "out"
			board.SetText(b-1, stateCol, "out")
			board.Mark(b-1, stateCol, "rejected")
		}
	}
	return merged.Values(), state
}

// describe is a branch and what it changes, as a row heading: "B2: api.py 4-7".
func describe(b int, changes []change, files []string) string {
	var parts []string
	for _, ch := range changes {
		parts = append(parts, files[ch.file]+" "+strconv.Itoa(ch.lo)+"-"+strconv.Itoa(ch.hi))
	}
	return "B" + strconv.Itoa(b) + ": " + strings.Join(parts, ", ")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "At the head of the queue")
	t.Legend("done", "Merged")
	t.Legend("frontier", "Sent back")
	t.Legend("rejected", "Dropped")
	files := input.Get("files").Strs()
	var changes [][]change
	var tests []string
	var breaksWith []int
	var headings []string
	for _, branch := range input.Get("branches").Items() {
		var ranges []change
		for _, ch := range branch.Get("changes").Items() {
			ranges = append(ranges, change{ch.At(0).Int(), ch.At(1).Int(), ch.At(2).Int()})
		}
		headings = append(headings, describe(len(changes)+1, ranges, files))
		changes = append(changes, ranges)
		tests = append(tests, branch.Get("tests").Str())
		breaksWith = append(breaksWith, branch.Get("breaks_with").Int())
	}
	n := len(changes)
	var numbers []string
	for line := 1; line <= input.Get("lines").Int(); line++ {
		numbers = append(numbers, strconv.Itoa(line))
	}
	main := t.Table("main", files, numbers)
	board := t.Table("branches", headings, []string{"base", "tries", "state"})
	queue := t.Queue("queue")
	merged := t.List("merged")
	order, _ := process(main, board, queue, merged, t, files, changes, tests, breaksWith, input.Get("resubmit").Bool())
	turns := 0
	for b := 0; b < n; b++ {
		turns += board.Value(b, triesCol)
	}
	t.Note(strconv.Itoa(len(order)) + " of " + strconv.Itoa(n) + " branches are on main, after " + strconv.Itoa(turns) +
		" turns at the head of the queue")
}
