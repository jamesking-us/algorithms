// Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip.
package criticalpathmethod

import "algoviz"

// The rows of the table.
const (
	durationRow = iota
	earlyStartRow
	earlyFinishRow
	lateStartRow
	lateFinishRow
	slackRow
)

// topologicalOrder is Kahn's algorithm, untraced except for the order it produces.
func topologicalOrder(g *algoviz.Graph, t *algoviz.Tracer) []int {
	indegree := make([]int, g.Size())
	successors := make([][]int, g.Size())
	for _, e := range g.Edges() {
		indegree[e.V] += 1
		successors[e.U] = append(successors[e.U], e.V)
	}
	order := t.List("order", "g")
	var ready []int
	for u := 0; u < g.Size(); u++ {
		if indegree[u] == 0 {
			ready = append(ready, u)
		}
	}
	for len(ready) > 0 {
		u := ready[0]
		ready = ready[1:]
		order.Append(u)
		for _, v := range successors[u] {
			indegree[v] -= 1
			if indegree[v] == 0 {
				ready = append(ready, v)
			}
		}
	}
	return order.Values()
}

// criticalPath returns the length of the project and the slack of every task.
//
// Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u
// finishes. The graph must have no cycle.
func criticalPath(g *algoviz.Graph, schedule *algoviz.Grid, t *algoviz.Tracer, duration []int) (int, []int) {
	n := g.Size()
	for u := 0; u < n; u++ {
		schedule.Set(durationRow, u, duration[u])
		g.SetValue(u, 0)
	}
	order := topologicalOrder(g, t)

	// Forward pass: a task can start once the last of the tasks before it has finished.
	earlyStart := make([]int, n)
	earlyFinish := make([]int, n)
	for _, u := range order {
		g.MarkNode(u, "active")
		schedule.Set(earlyStartRow, u, earlyStart[u])
		earlyFinish[u] = earlyStart[u] + duration[u]
		schedule.Set(earlyFinishRow, u, earlyFinish[u])
		for v := range g.Neighbors(u) {
			if earlyFinish[u] > earlyStart[v] {
				earlyStart[v] = earlyFinish[u]
				g.SetValue(v, float64(earlyStart[v]))
			}
		}
		g.MarkNode(u, "visited")
	}
	length := 0
	for u := 0; u < n; u++ {
		length = max(length, earlyFinish[u])
	}
	t.Set("project length", length)

	// Backward pass: a task must finish before the first of the tasks after it has to start.
	t.Note("Backward pass, from the end: the latest each task may finish without delaying the project")
	for u := 0; u < n; u++ {
		g.ClearValue(u)
	}
	lateStart := make([]int, n)
	lateFinish := make([]int, n)
	for i := range lateFinish {
		lateFinish[i] = length
	}
	slack := make([]int, n)
	for k := len(order) - 1; k >= 0; k-- {
		u := order[k]
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			if lateStart[v] < lateFinish[u] {
				lateFinish[u] = lateStart[v]
			}
		}
		schedule.Set(lateFinishRow, u, lateFinish[u])
		lateStart[u] = lateFinish[u] - duration[u]
		schedule.Set(lateStartRow, u, lateStart[u])
		slack[u] = lateStart[u] - earlyStart[u]
		schedule.Set(slackRow, u, slack[u])
		g.SetValue(u, float64(slack[u]))
		if slack[u] == 0 {
			g.MarkNode(u, "path")
		} else {
			g.MarkNode(u, "done")
		}
	}

	// A dependency is critical when it joins two critical tasks with no gap between them.
	for _, e := range g.Edges() {
		if slack[e.U] == 0 && slack[e.V] == 0 && earlyFinish[e.U] == earlyStart[e.V] {
			g.MarkEdge(e.U, e.V, "path")
		}
	}
	return length, slack
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Critical")
	t.Legend("done", "Has slack")
	g := t.Graph("g", input.Get("graph"))
	var labels []string
	for u := 0; u < g.Size(); u++ {
		labels = append(labels, g.Label(u))
	}
	schedule := t.Table("schedule",
		[]string{"duration", "earliest start", "earliest finish", "latest start", "latest finish", "slack"},
		labels)
	criticalPath(g, schedule, t, input.Get("durations").Ints())
}
