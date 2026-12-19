// Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
// claim work from one shared list. A task goes on the list when everything it depends on is done; an
// idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
// attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration.
package taskgraphscheduling

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	stateCol = 0 // the columns of the board
	agentCol = 1
	startCol = 2
	endCol   = 3
	triesCol = 4
)

var columns = []string{"state", "agent", "start", "end", "tries"}

// post puts a task that nothing blocks any more on the shared list.
func post(g *algoviz.Graph, board *algoviz.Grid, ready *algoviz.Queue[int], u int) {
	ready.Push(u)
	g.MarkNode(u, "frontier")
	board.SetText(u, stateCol, "ready")
	board.Mark(u, stateCol, "frontier")
}

// schedule runs every task of the graph with the given number of agents. An edge u -> v says v depends on
// u; the graph has no cycle. failures[u] is how many attempts at task u fail before one succeeds. It returns
// when the last task ends, and for every task the start of its successful attempt and its end.
func schedule(g *algoviz.Graph, board *algoviz.Grid, ready *algoviz.Queue[int], t *algoviz.Tracer, durations []int, agents int,
	failures []int) (int, []int, []int) {
	n := g.Size()
	waiting := make([]int, n) // dependencies of each task that are not done yet
	for _, edge := range g.Edges() {
		waiting[edge.V]++
	}
	left := slices.Clone(failures) // failures still to come
	tries := make([]int, n)
	start := make([]int, n)
	end := make([]int, n)
	holds := make([]int, agents) // the task each agent is working on, -1 if it is idle
	for a := range holds {
		holds[a] = -1
	}
	until := make([]int, agents) // when that task's attempt ends
	time := 0
	t.Set("time", time)
	for u := 0; u < n; u++ {
		if waiting[u] == 0 {
			post(g, board, ready, u)
		} else {
			board.SetText(u, stateCol, "wait")
		}
	}
	done := 0
	for done < n {
		// Every idle agent claims the task at the head of the shared list.
		for a := 0; a < agents; a++ {
			if holds[a] < 0 && !ready.Empty() {
				u := ready.Pop()
				holds[a] = u
				until[a] = time + durations[u]
				tries[u]++
				start[u] = time
				g.MarkNode(u, "active")
				board.SetText(u, stateCol, "run")
				board.Mark(u, stateCol, "active")
				board.Set(u, agentCol, a+1)
				board.Set(u, startCol, time)
				board.Set(u, triesCol, tries[u])
			}
		}
		// Nothing changes until an attempt ends: the clock jumps to the earliest end.
		time = -1
		for a := 0; a < agents; a++ {
			if holds[a] >= 0 && (time < 0 || until[a] < time) {
				time = until[a]
			}
		}
		t.Set("time", time)
		for a := 0; a < agents; a++ {
			if holds[a] < 0 || until[a] != time {
				continue
			}
			u := holds[a]
			holds[a] = -1
			if left[u] > 0 { // the attempt failed: back on the list for whoever is free
				left[u]--
				g.MarkNode(u, "rejected")
				board.SetText(u, stateCol, "fail")
				board.Mark(u, stateCol, "rejected")
				t.Note("The attempt at " + g.Label(u) + " fails at time " + strconv.Itoa(time) + ": the task goes back on the list")
				ready.Push(u)
				continue
			}
			done++
			end[u] = time
			g.MarkNode(u, "done")
			board.Set(u, endCol, time)
			board.SetText(u, stateCol, "done")
			board.Mark(u, stateCol, "done")
			for v := range g.Neighbors(u) {
				waiting[v]--
				if waiting[v] == 0 {
					post(g, board, ready, v) // its last dependency is done: no longer blocked
				}
			}
		}
	}
	return time, start, end
}

func labels(g *algoviz.Graph) []string {
	var out []string
	for u := 0; u < g.Size(); u++ {
		out = append(out, g.Label(u))
	}
	return out
}

// finishTime is the finish time with a pool of the given size, worked out without drawing anything.
func finishTime(input algoviz.JSON, agents int) int {
	quiet := algoviz.Silent()
	g := quiet.Graph("tasks", input.Get("graph"))
	board := quiet.Table("board", labels(g), columns)
	finish, _, _ := schedule(g, board, quiet.Queue("task list"), quiet, input.Get("durations").Ints(), agents,
		input.Get("failures").Ints())
	return finish
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Ready")
	t.Legend("active", "Running")
	t.Legend("done", "Done")
	t.Legend("rejected", "Failed")
	t.Legend("path", "This run")
	g := t.Graph("tasks", input.Get("graph"))
	n := g.Size()
	board := t.Table("board", labels(g), columns)
	ready := t.Queue("task list", "tasks")
	agents := input.Get("agents").Int()
	schedule(g, board, ready, t, input.Get("durations").Ints(), agents, input.Get("failures").Ints())
	// The same plan with pools of other sizes.
	pool := t.Table("pool", []string{"1 agent", "2 agents", "3 agents", "no limit"}, []string{"finish time"})
	for k := 1; k <= 3; k++ {
		pool.Set(k-1, 0, finishTime(input, k))
		if k == agents {
			pool.Mark(k-1, 0, "path")
		}
	}
	shortest := finishTime(input, n) // an agent for every task: only the dependencies hold anything back
	pool.Set(3, 0, shortest)
	t.Note("With an agent for every task the plan still takes " + strconv.Itoa(shortest) +
		": the chains of dependent tasks, not the size of the pool, set that floor")
}
