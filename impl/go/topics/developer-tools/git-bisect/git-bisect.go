// Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
// in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
// and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
// the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on.
package gitbisect

import (
	"slices"
	"strconv"

	"algoviz"
)

const verdictRow = 0 // the rows of the history: what the test said, and which test it was
const orderRow = 1

// runTest is a stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when
// the commit does not build. On a commit listed as flaky the test gives the wrong verdict.
func runTest(commit, firstBad int, untestable, flaky []int) string {
	if slices.Contains(untestable, commit) {
		return "skip"
	}
	broken := commit >= firstBad
	if slices.Contains(flaky, commit) {
		broken = !broken
	}
	if broken {
		return "fail"
	}
	return "pass"
}

// pick is the commit to test next: the one nearest the middle of the range that has not been skipped,
// or -1 if every commit strictly between `good` and `bad` has been.
func pick(good, bad int, skipped []bool) int {
	middle := (good + bad) / 2
	for step := 0; step < bad-good; step++ {
		for _, commit := range []int{middle - step, middle + step} {
			if good < commit && commit < bad && !skipped[commit] {
				return commit
			}
		}
	}
	return -1
}

// bisect searches between commit 0, known to be good, and the last commit, known to be bad. It returns
// where the search ended (the first bad commit is one of good + 1 .. bad) and the number of tests.
func bisect(history *algoviz.Grid, commits, firstBad int, untestable, flaky []int, t *algoviz.Tracer) (int, int, int) {
	good := 0
	bad := commits - 1
	skipped := make([]bool, commits)
	tests := 0
	history.SetText(verdictRow, good, "pass")
	history.Mark(verdictRow, good, "done")
	history.SetText(verdictRow, bad, "fail")
	history.Mark(verdictRow, bad, "path")
	t.Set("in doubt", bad-good)
	for {
		commit := pick(good, bad, skipped)
		if commit == -1 {
			break
		}
		history.Mark(verdictRow, commit, "active")
		verdict := runTest(commit, firstBad, untestable, flaky)
		tests++
		t.Set("tests run", tests)
		history.Set(orderRow, commit, tests)
		history.SetText(verdictRow, commit, verdict)
		switch verdict {
		case "skip":
			skipped[commit] = true
			history.Mark(verdictRow, commit, "visited")
		case "pass": // everything up to here is good
			for c := good + 1; c <= commit; c++ {
				history.Mark(verdictRow, c, "done")
			}
			good = commit
		default: // everything from here on is bad
			for c := commit; c < bad; c++ {
				history.Mark(verdictRow, c, "path")
			}
			bad = commit
		}
		t.Set("in doubt", bad-good)
	}
	return good, bad, tests
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Good")
	t.Legend("path", "Bad")
	t.Legend("active", "Being tested")
	t.Legend("visited", "Cannot be tested")
	t.Legend("target", "First bad commit")
	t.Legend("pivot", "The commit that really broke it")
	commits := input.Get("commits").Int()
	firstBad := input.Get("first_bad").Int()
	labels := []string{}
	for c := 0; c < commits; c++ {
		labels = append(labels, "c"+strconv.Itoa(c+1))
	}
	history := t.Table("history", []string{"verdict", "test number"}, labels)
	good, bad, tests := bisect(history, commits, firstBad, input.Get("untestable").Ints(),
		input.Get("flaky").Ints(), t)
	for c := good + 1; c <= bad; c++ {
		history.Mark(verdictRow, c, "target")
	}
	if bad-good > 1 {
		t.Note("The first bad commit is one of c" + strconv.Itoa(good+2) + " to c" + strconv.Itoa(bad+1) +
			". The others in that range cannot be tested, so " + strconv.Itoa(tests) +
			" tests narrow the search to " + strconv.Itoa(bad-good) + " commits and no further")
	} else if bad == firstBad {
		t.Note("c" + strconv.Itoa(bad+1) + " is the first bad commit, found with " + strconv.Itoa(tests) +
			" tests. Testing the commits one at a time from c2 would have taken " + strconv.Itoa(firstBad))
	} else {
		history.Mark(verdictRow, firstBad, "pivot")
		t.Note("The search reports c" + strconv.Itoa(bad+1) + ", but the change that broke the test is in c" +
			strconv.Itoa(firstBad+1) +
			". One wrong verdict threw away the half that held it, and no later test looks there again")
	}
}
