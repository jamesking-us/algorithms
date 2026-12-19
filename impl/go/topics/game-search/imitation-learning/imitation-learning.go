// Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
// expert does in the states the expert visits and plays that back; a state the expert never showed gets a
// default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
// have done in every state the learner reached, adds those answers to the table and repeats.
package imitationlearning

import (
	"slices"
	"strconv"

	"algoviz"
)

var arrows = [4]string{"↑", "→", "↓", "←"} // the four moves, in the order they are tried
var rowStep = [4]int{-1, 0, 1, 0}
var colStep = [4]int{0, 1, 0, -1}

const down = 2

// world is a grid with a start and a goal. A move into a wall or off the grid leaves the agent where
// it is. The floor slopes: when the learner acts, with a fixed probability it slides one cell down
// instead of making its move. The expert's own demonstrations never slip.
type world struct {
	grid     *algoviz.Grid
	start    int
	goal     int
	slip     float64
	prng     *algoviz.Prng
	distance []int
}

func newWorld(grid *algoviz.Grid, start, goal int, slip float64, prng *algoviz.Prng) *world {
	w := &world{grid: grid, start: start, goal: goal, slip: slip, prng: prng}
	// The expert knows the map: it heads for the goal by the shortest way from wherever it is.
	w.distance = make([]int, grid.Size())
	for i := range w.distance {
		w.distance[i] = -1
	}
	w.distance[goal] = 0
	queue := []int{goal}
	head := 0
	for head < len(queue) { // breadth-first search outwards from the goal
		cell := queue[head]
		head++
		for move := 0; move < 4; move++ {
			beside := w.after(cell, move)
			if w.distance[beside] == -1 {
				w.distance[beside] = w.distance[cell] + 1
				queue = append(queue, beside)
			}
		}
	}
	return w
}

// after returns the cell a move leads to: the same cell when a wall or the edge is in the way.
func (w *world) after(cell, move int) int {
	r := w.grid.Row(cell) + rowStep[move]
	c := w.grid.Col(cell) + colStep[move]
	if r < 0 || r >= w.grid.Rows() || c < 0 || c >= w.grid.Cols() || w.grid.IsWall(r, c) {
		return cell
	}
	return w.grid.Cell(r, c)
}

// expertMove is what the expert would do here: the first move that brings the goal one step closer.
func (w *world) expertMove(cell int) int {
	for move := 0; move < 4; move++ {
		if w.distance[w.after(cell, move)] < w.distance[cell] {
			return move
		}
	}
	return 0 // only at the goal, or where the goal cannot be reached
}

// slipped returns the move actually made when the learner intends `move`: now and then it slides
// down instead.
func (w *world) slipped(move int) int {
	u := w.prng.NextDouble()
	if u >= w.slip {
		return move
	}
	return down
}

func (w *world) open(cell int) bool {
	return !w.grid.IsWall(w.grid.Row(cell), w.grid.Col(cell))
}

// learner is a table from cells to moves, filled in only where the expert has been asked. Everywhere
// else the learner plays the default: the move that is the answer in the largest number of labelled
// cells.
type learner struct {
	world    *world
	view     *algoviz.Grid
	t        *algoviz.Tracer
	label    []int // the expert's move for each cell it has labelled
	shown    []int
	fallback int   // the default move
	queries  int   // how many times the expert has been asked
	visited  []int // the cells of the latest walk
}

func newLearner(w *world, view *algoviz.Grid, t *algoviz.Tracer) *learner {
	l := &learner{world: w, view: view, t: t}
	l.label = make([]int, w.grid.Size())
	l.shown = make([]int, w.grid.Size())
	for i := range l.label {
		l.label[i] = -1
		l.shown[i] = -1
	}
	return l
}

func (l *learner) move(cell int) int {
	if l.label[cell] != -1 {
		return l.label[cell]
	}
	return l.fallback
}

// askExpert adds the expert's answer for one cell to the table.
func (l *learner) askExpert(cell int) {
	l.queries++
	if l.label[cell] == -1 {
		l.label[cell] = l.world.expertMove(cell)
		l.view.MarkCell(cell, "done")
	}
}

// fit retrains: work out the default move again and bring the picture up to date.
func (l *learner) fit() {
	var counts [4]int
	for _, answer := range l.label {
		if answer != -1 {
			counts[answer]++
		}
	}
	l.fallback = 0
	for move := 1; move < 4; move++ {
		if counts[move] > counts[l.fallback] {
			l.fallback = move
		}
	}
	grid := l.world.grid
	for cell := 0; cell < grid.Size(); cell++ {
		if !l.world.open(cell) || cell == l.world.goal {
			continue
		}
		if l.move(cell) != l.shown[cell] {
			l.shown[cell] = l.move(cell)
			l.view.SetText(grid.Row(cell), grid.Col(cell), arrows[l.shown[cell]])
		}
	}
}

// demonstrate is behaviour cloning's data: the expert walks from the start to the goal and every
// cell it passes through is labelled with the move it made there.
func (l *learner) demonstrate(maxSteps int) {
	w := l.world
	cell := w.start
	steps := 0
	for cell != w.goal && steps < maxSteps {
		l.askExpert(cell)
		cell = w.after(cell, w.expertMove(cell))
		steps++
	}
}

// stateOf is how the learner's grid shows a cell it is not standing in.
func (l *learner) stateOf(cell int) string {
	if l.label[cell] != -1 {
		return "done"
	}
	return "idle"
}

// walk is one episode of the learner acting on its own table, with slips. Leaves the cells it stood
// in in visited and returns whether it reached the goal.
func (l *learner) walk(maxSteps int, show bool) bool {
	w := l.world
	cell := w.start
	l.visited = l.visited[:0]
	if show {
		l.view.MarkCell(cell, "active")
	}
	for cell != w.goal && len(l.visited) < maxSteps {
		l.visited = append(l.visited, cell)
		arrived := w.after(cell, w.slipped(l.move(cell)))
		if show && arrived != cell {
			l.view.MarkCell(cell, l.stateOf(cell))
			l.view.MarkCell(arrived, "active")
		}
		cell = arrived
	}
	if show {
		if cell == w.goal {
			l.view.MarkCell(cell, "target")
		} else {
			l.view.MarkCell(cell, l.stateOf(cell))
		}
	}
	return cell == w.goal
}

// successRate returns the share of `trials` episodes that reach the goal, in percent. The first can
// be shown move by move.
func (l *learner) successRate(trials, maxSteps int, show bool) int {
	reached := 0
	for trial := 0; trial < trials; trial++ {
		success := l.walk(maxSteps, show && trial == 0)
		if trial == 0 && show {
			outcome := "never reaches the goal"
			if success {
				outcome = "reaches the goal"
			}
			l.t.Note("The learner's first test walk " + outcome)
		}
		if success {
			reached++
		}
	}
	return 100 * reached / trials
}

// train clones the expert, then improves the table for `rounds` rounds: by DAgger (the learner
// walks, the expert labels where it went) or by cloning alone (the expert simply demonstrates
// again). Returns the success rate after cloning and after every round.
func train(l *learner, method string, demos, rounds, rollouts, trials, maxSteps int, chart *algoviz.Plot,
	t *algoviz.Tracer) []int {
	for demo := 0; demo < demos; demo++ {
		l.demonstrate(maxSteps)
	}
	l.fit()
	var rates []int
	for round := 0; round <= rounds; round++ {
		if round > 0 {
			for rollout := 0; rollout < rollouts; rollout++ {
				if method == "dagger" {
					l.walk(maxSteps, false)
					for _, cell := range slices.Clone(l.visited) {
						l.askExpert(cell)
					}
				} else {
					l.demonstrate(maxSteps)
				}
			}
			l.fit()
		}
		t.Set("round", round)
		t.Set("expert queries", l.queries)
		labelled := 0
		for _, answer := range l.label {
			if answer != -1 {
				labelled++
			}
		}
		t.Set("labelled cells", labelled)
		rate := l.successRate(trials, maxSteps, round == 0 || round == rounds)
		rates = append(rates, rate)
		chart.Add("success", float64(round), float64(rate))
		t.Set("success %", rate)
	}
	return rates
}

func cellAt(grid *algoviz.Grid, position algoviz.JSON) int {
	return grid.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Labelled by the expert")
	t.Legend("active", "Learner")
	t.Legend("target", "Goal")
	grid := t.Grid("expert", input.Get("world"))
	view := t.Grid("learner", input.Get("world"))
	start := cellAt(grid, input.Get("start"))
	goal := cellAt(grid, input.Get("goal"))
	w := newWorld(grid, start, goal, input.Get("slip").Float(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
	grid.MarkCell(goal, "target")
	view.MarkCell(goal, "target")
	for cell := 0; cell < grid.Size(); cell++ {
		if cell != goal && w.open(cell) {
			grid.SetText(grid.Row(cell), grid.Col(cell), arrows[w.expertMove(cell)])
		}
	}
	chart := t.Plot("success rate", []string{"success"}, "round", "walks that reach the goal, %")
	l := newLearner(w, view, t)
	method := input.Get("method").Str()
	rounds := input.Get("rounds").Int()
	rates := train(l, method, input.Get("demos").Int(), rounds, input.Get("rollouts").Int(),
		input.Get("trials").Int(), input.Get("max_steps").Int(), chart, t)
	last := rates[len(rates)-1]
	if last == 100 {
		t.Note("After " + strconv.Itoa(rounds) + " rounds every test walk reaches the goal")
	} else if method == "dagger" {
		t.Note("After " + strconv.Itoa(rounds) + " rounds " + strconv.Itoa(last) + "% of the test walks reach the goal")
	} else {
		t.Note("More demonstrations of the same path add nothing: still " + strconv.Itoa(last) + "% after " +
			strconv.Itoa(rounds) + " rounds")
	}
}
