// Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
// step right deletes a character of a, a step down inserts a character of b, and a diagonal step
// keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
// every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
// then it walks back through the saved rounds to list the edits.
package myersdiff

import (
	"slices"
	"strconv"

	"algoviz"
)

// step is one step of an edit script: "keep", "delete" or "insert", and the character it is about.
type step struct {
	action string
	c      byte
}

// labels is one label per row or column: an empty one for the start, then each character.
func labels(s string) []string {
	labels := []string{""}
	for i := 0; i < len(s); i++ {
		labels = append(labels, s[i:i+1])
	}
	return labels
}

// shortestEdit explores until the corner is reached. It returns, for every D tried, the furthest x
// on each diagonal after that round: entry k + offset is diagonal k, where k = x - y.
func shortestEdit(a, b string, graph, furthest *algoviz.Grid, t *algoviz.Tracer) [][]int {
	n := len(a)
	m := len(b)
	offset := n + m + 1
	v := make([]int, 2*offset+1) // v[k + offset]: the furthest x reached on diagonal k
	var history [][]int
	for d := 0; d <= n+m; d++ {
		t.Set("edits", d)
		for k := -d; k <= d; k += 2 {
			// Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
			// whichever gets further.
			var x int
			if k == -d || (k != d && v[k-1+offset] < v[k+1+offset]) {
				x = v[k+1+offset] // down: insert b[y - 1]
			} else {
				x = v[k-1+offset] + 1 // right: delete a[x - 1]
			}
			y := x - k
			inside := x <= n && y <= m // the loop also visits points past the edges, which are not drawn
			if inside {
				graph.Set(y, x, d)
			}
			for x < n && y < m && a[x] == b[y] {
				x++ // a snake: matching characters cost nothing
				y++
				graph.Set(y, x, d)
				graph.Mark(y, x, "visited")
			}
			v[k+offset] = x
			if -m <= k && k <= n {
				furthest.Set(0, k+m, x)
			}
			if x >= n && y >= m {
				history = append(history, slices.Clone(v))
				return history
			}
		}
		history = append(history, slices.Clone(v))
	}
	return history
}

// walkBack follows the saved rounds from the corner back to the start. It returns the edit script
// in order.
func walkBack(a, b string, history [][]int, graph *algoviz.Grid) []step {
	n := len(a)
	m := len(b)
	offset := n + m + 1
	var script []step
	x := n
	y := m
	for d := len(history) - 1; d > 0; d-- {
		v := history[d-1]
		k := x - y
		var previousK int
		if k == -d || (k != d && v[k-1+offset] < v[k+1+offset]) {
			previousK = k + 1
		} else {
			previousK = k - 1
		}
		previousX := v[previousK+offset]
		previousY := previousX - previousK
		for x > previousX && y > previousY {
			graph.Mark(y, x, "path")
			x--
			y--
			script = append(script, step{"keep", a[x]})
		}
		graph.Mark(y, x, "path")
		if x == previousX {
			script = append(script, step{"insert", b[previousY]})
		} else {
			script = append(script, step{"delete", a[previousX]})
		}
		x = previousX
		y = previousY
	}
	for x > 0 { // the snake of round 0 runs back to the start
		graph.Mark(y, x, "path")
		x--
		y--
		script = append(script, step{"keep", a[x]})
	}
	graph.Mark(0, 0, "path")
	slices.Reverse(script)
	return script
}

// diff returns the shortest edit script from a to b.
func diff(a, b string, t *algoviz.Tracer) []step {
	graph := t.Table("edit graph", labels(b), labels(a))
	var diagonals []string
	for k := -len(b); k <= len(a); k++ {
		diagonals = append(diagonals, strconv.Itoa(k))
	}
	furthest := t.Table("furthest x", []string{"x"}, diagonals)
	out := t.Text("diff", "")
	history := shortestEdit(a, b, graph, furthest, t)
	script := walkBack(a, b, history, graph)
	for _, s := range script {
		at := out.Len()
		switch s.action {
		case "keep":
			out.Append(" " + string(s.c))
		case "delete":
			out.Append("-" + string(s.c))
			out.Mark(at, "rejected")
			out.Mark(at+1, "rejected")
		default:
			out.Append("+" + string(s.c))
			out.Mark(at, "done")
			out.Mark(at+1, "done")
		}
	}
	return script
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Snake")
	t.Legend("path", "Shortest edit path")
	t.Legend("rejected", "Deleted")
	t.Legend("done", "Inserted")
	diff(input.Get("a").Str(), input.Get("b").Str(), t)
}
