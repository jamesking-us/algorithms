// Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
// worker reads its material in a context of its own and sends back only a short summary, so the lead's
// context grows by the summaries and not by the reading. Beside them, one agent that does all the
// reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input.
package orchestratorworkers

import (
	"strconv"

	"algoviz"
)

const (
	lead      = 0 // node 0 of the graph and row 0 of the table; worker w is node w and row w
	tokensCol = 0 // the only column of the table
)

// subtask is what one worker is given: the tokens in the lead's brief, in each document it must read, and
// in the summary it sends back.
type subtask struct {
	brief     int
	documents []int
	summary   int
}

// contexts is the context size of every agent, and whether it has outgrown the context window.
type contexts struct {
	table  *algoviz.Grid
	window int
	size   []int
}

// grow adds tokens to one agent's context.
func (c *contexts) grow(row, tokens int) {
	c.size[row] += tokens
	c.table.Set(row, tokensCol, c.size[row])
	if c.size[row] > c.window && c.size[row]-tokens <= c.window {
		c.table.Mark(row, tokensCol, "rejected") // it no longer fits in the window
	}
}

// orchestrate runs the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w.
// Every worker starts with overhead tokens of instructions. Return the final context sizes: the lead, each
// worker, then the solo agent.
func orchestrate(g *algoviz.Graph, table *algoviz.Grid, t *algoviz.Tracer, task, window, overhead int,
	subtasks []subtask, answer int) []int {
	m := len(subtasks)
	solo := m + 1 // the row of the agent that works alone
	c := &contexts{table: table, window: window, size: make([]int, table.Rows())}
	t.Set("context window", window)
	g.MarkNode(lead, "active")
	c.grow(lead, task)
	c.grow(solo, task)
	for w := 1; w <= m; w++ {
		s := subtasks[w-1]
		c.grow(lead, s.brief) // what the lead writes stays in its own context
		g.LabelEdge(lead, w, "brief "+strconv.Itoa(s.brief))
		g.MarkNode(w, "active")
		c.grow(w, overhead+s.brief)
		for _, document := range s.documents {
			c.grow(w, document) // the reading lands in the worker's context only
			c.grow(solo, document)
		}
		c.grow(w, s.summary)
		g.LabelEdge(lead, w, "summary "+strconv.Itoa(s.summary))
		c.grow(lead, s.summary) // all the lead ever sees of the reading
		if c.size[w] > window {
			g.MarkNode(w, "rejected")
			t.Note(g.Label(w) + " needs " + strconv.Itoa(c.size[w]) + " tokens, more than the window of " +
				strconv.Itoa(window) + ": this subtask is too big for one worker and should be split again")
		} else {
			g.MarkNode(w, "done")
		}
	}
	c.grow(lead, answer)
	c.grow(solo, answer)
	if c.size[lead] > window {
		g.MarkNode(lead, "rejected")
	} else {
		g.MarkNode(lead, "done")
	}
	return c.size
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Working")
	t.Legend("done", "Finished")
	t.Legend("rejected", "Over the window")
	g := t.Graph("team", input.Get("graph"))
	var rows []string
	for v := 0; v < g.Size(); v++ {
		rows = append(rows, g.Label(v))
	}
	rows = append(rows, "solo agent")
	table := t.Table("context", rows, []string{"tokens"})
	var subtasks []subtask
	for _, s := range input.Get("subtasks").Items() {
		subtasks = append(subtasks, subtask{s.Get("brief").Int(), s.Get("documents").Ints(), s.Get("summary").Int()})
	}
	window := input.Get("window").Int()
	sizes := orchestrate(g, table, t, input.Get("task").Int(), window, input.Get("overhead").Int(), subtasks,
		input.Get("answer").Int())
	leadSize := sizes[lead]
	solo := sizes[len(sizes)-1]
	total := 0
	for k := 0; k+1 < len(sizes); k++ {
		total += sizes[k]
	}
	var verdict string
	if leadSize > window {
		verdict = "both are over the window of " + strconv.Itoa(window)
	} else if solo > window {
		verdict = "only the lead fits the window of " + strconv.Itoa(window)
	} else {
		verdict = "both fit the window of " + strconv.Itoa(window)
	}
	t.Note("The lead ends with " + strconv.Itoa(leadSize) + " tokens in its context, and one agent doing all the reading itself with " +
		strconv.Itoa(solo) + ": " + verdict)
	t.Note("Isolation is not free: the lead and its workers held " + strconv.Itoa(total) + " tokens between them, the solo agent " +
		strconv.Itoa(solo))
}
