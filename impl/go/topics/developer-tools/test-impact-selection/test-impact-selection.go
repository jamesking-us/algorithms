// Test impact selection: after a change, run only the tests that the change can affect. The build
// knows which file imports which. From the changed file, follow those edges to everything that imports it,
// directly or through other files; the tests reached that way are selected and the rest are skipped. The
// answer is only as good as the graph: an import made while the program runs is on no list, and a test
// that depends on it is skipped although the change can break it.
package testimpactselection

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// importEdge is one import: file `user` imports file `used`.
type importEdge struct {
	used int
	user int
}

// usersOf is, for each file, the files that import it.
func usersOf(files int, edges []importEdge) [][]int {
	users := make([][]int, files)
	for f := range users {
		users[f] = []int{}
	}
	for _, edge := range edges {
		users[edge.used] = append(users[edge.used], edge.user)
	}
	return users
}

// reachedFrom is every file a change to `changed` can affect: the file itself and whatever imports it,
// through any number of files.
func reachedFrom(changed int, users [][]int) []bool {
	reached := make([]bool, len(users))
	reached[changed] = true
	waiting := []int{changed}
	for len(waiting) > 0 {
		u := waiting[len(waiting)-1]
		waiting = waiting[:len(waiting)-1]
		for _, v := range users[u] {
			if !reached[v] {
				reached[v] = true
				waiting = append(waiting, v)
			}
		}
	}
	return reached
}

// selectTests is the same walk over the edges the build has recorded, breadth first and shown: return
// which files the change can affect as far as the build knows.
func selectTests(g *algoviz.Graph, users [][]int, changed int, isTest []bool, worklist *algoviz.Queue[int]) []bool {
	reached := make([]bool, g.Size())
	reached[changed] = true
	g.MarkNode(changed, "pivot")
	worklist.Push(changed)
	for !worklist.Empty() {
		u := worklist.Pop()
		for _, v := range users[u] {
			g.Inspect(u, v)
			if reached[v] {
				continue
			}
			reached[v] = true
			g.MarkEdge(u, v, "visited")
			if isTest[v] {
				g.MarkNode(v, "path")
			} else {
				g.MarkNode(v, "visited")
			}
			worklist.Push(v)
		}
	}
	return reached
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Changed")
	t.Legend("visited", "Can be affected")
	t.Legend("path", "Test selected")
	t.Legend("done", "Test skipped")
	t.Legend("rejected", "Imported at run time: not in the build's graph")
	t.Legend("target", "Skipped, but the change reaches it")
	g := t.Graph("files", input.Get("graph"))
	files := g.Size()
	changed := input.Get("changed").Int()
	tests := input.Get("tests").Ints()
	seconds := input.Get("seconds").Ints()
	isTest := make([]bool, files)
	for k := 0; k < len(tests); k++ {
		isTest[tests[k]] = true
		g.SetValue(tests[k], float64(seconds[k]))
	}
	unrecorded := []importEdge{}
	for _, edge := range input.Get("unrecorded").Items() {
		unrecorded = append(unrecorded, importEdge{edge.At(0).Int(), edge.At(1).Int()})
	}
	for _, edge := range unrecorded {
		g.MarkEdge(edge.used, edge.user, "rejected")
		g.LabelEdge(edge.used, edge.user, "at run time")
	}
	everyEdge := []importEdge{}
	recorded := []importEdge{}
	for _, edge := range g.Edges() {
		found := importEdge{edge.U, edge.V}
		everyEdge = append(everyEdge, found)
		if !slices.Contains(unrecorded, found) {
			recorded = append(recorded, found)
		}
	}

	worklist := t.Queue("worklist", "files")
	reached := selectTests(g, usersOf(files, recorded), changed, isTest, worklist)
	selected := 0
	cost := 0
	total := 0
	for k := 0; k < len(tests); k++ {
		total += seconds[k]
		if reached[tests[k]] {
			selected++
			cost += seconds[k]
		} else {
			g.MarkNode(tests[k], "done")
		}
	}
	t.Set("tests selected", strconv.Itoa(selected)+" of "+strconv.Itoa(len(tests)))
	t.Set("seconds to run", strconv.Itoa(cost)+" of "+strconv.Itoa(total))

	really := reachedFrom(changed, usersOf(files, everyEdge)) // what the change can affect in fact
	missed := []int{}
	for _, test := range tests {
		if really[test] && !reached[test] {
			missed = append(missed, test)
		}
	}
	name := g.Label(changed)
	if len(missed) > 0 {
		for _, edge := range unrecorded {
			if really[edge.used] {
				g.MarkEdge(edge.used, edge.user, "target")
			}
		}
		names := []string{}
		for _, test := range missed {
			g.MarkNode(test, "target")
			names = append(names, g.Label(test))
		}
		t.Note("The graph selects " + strconv.Itoa(selected) + " of " + strconv.Itoa(len(tests)) + " tests, " +
			strconv.Itoa(cost) + " of " + strconv.Itoa(total) + " seconds. But " + name + " also reaches " +
			strings.Join(names, ", ") + ", through an import made at run time that the graph does not have. " +
			"That was skipped, and if the change breaks it nobody is told")
	} else if selected == 0 {
		t.Note("No test reaches " + name + ", so nothing is selected. That is a hole in the tests, not a sign" +
			" that the change is safe")
	} else if selected == len(tests) {
		t.Note("Every test imports " + name + ", directly or through other files: all " + strconv.Itoa(len(tests)) +
			" are selected and nothing is saved")
	} else {
		t.Note(strconv.Itoa(selected) + " of " + strconv.Itoa(len(tests)) + " tests can be affected by the change to " +
			name + ". Running only those takes " + strconv.Itoa(cost) + " of " + strconv.Itoa(total) + " seconds")
	}
}
