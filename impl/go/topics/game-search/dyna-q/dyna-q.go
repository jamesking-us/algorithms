// Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
// updates its value of that move (as Q-learning does) and records in its model where the move led and what it
// earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
// happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
// Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.
//
// The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
// until a real move into the new wall corrects it. Several agents with different n run side by side on the same
// maze; one of them is drawn.
package dynaq

import (
	"strconv"

	"algoviz"
)

var arrows = []string{"↑", "→", "↓", "←"} // the model table's column order
var rowStep = [4]int{-1, 0, 1, 0}
var colStep = [4]int{0, 1, 0, -1}

// outcome is what a move earned and the cell it led to.
type outcome struct {
	reward float64
	after  int
}

// move is a move made in a cell.
type move struct {
	cell int
	move int
}

// maze is the true world: open cells and walls, some of which can change. A move into a wall or off
// the grid leaves the agent where it is. Reaching the goal earns 1 and ends the episode; every other
// move earns 0.
type maze struct {
	grid   *algoviz.Grid
	start  int
	goal   int
	closed []bool // walls that are not walls of the grid itself and may open
}

func newMaze(grid *algoviz.Grid, start, goal int, closed []int) *maze {
	m := &maze{grid: grid, start: start, goal: goal, closed: make([]bool, grid.Size())}
	for _, cell := range closed {
		m.closed[cell] = true
	}
	return m
}

func (m *maze) blocked(r, c int) bool {
	if r < 0 || r >= m.grid.Rows() || c < 0 || c >= m.grid.Cols() {
		return true
	}
	return m.grid.IsWall(r, c) || m.closed[m.grid.Cell(r, c)]
}

func (m *maze) step(cell, mv int) outcome {
	r := m.grid.Row(cell) + rowStep[mv]
	c := m.grid.Col(cell) + colStep[mv]
	after := cell
	if !m.blocked(r, c) {
		after = m.grid.Cell(r, c)
	}
	if after == m.goal {
		return outcome{1.0, after}
	}
	return outcome{0.0, after}
}

// shortest is the fewest moves from the start to the goal, by breadth-first search.
func (m *maze) shortest() int {
	distance := make([]int, m.grid.Size())
	for i := range distance {
		distance[i] = -1
	}
	distance[m.start] = 0
	frontier := []int{m.start}
	head := 0
	for head < len(frontier) {
		cell := frontier[head]
		head++
		for mv := 0; mv < 4; mv++ {
			after := m.step(cell, mv).after
			if distance[after] == -1 {
				distance[after] = distance[cell] + 1
				frontier = append(frontier, after)
			}
		}
	}
	return distance[m.goal]
}

// agent holds Q values for every move in every cell, a model of the moves made so far, and its own
// random numbers.
type agent struct {
	maze     *maze
	planning int
	alpha    float64
	gamma    float64
	epsilon  float64
	prng     *algoviz.Prng
	q        [][4]float64
	model    [][4]*outcome
	seen     []move // the moves in the model, in the order they were first made
}

func newAgent(m *maze, planning int, alpha, gamma, epsilon float64, prng *algoviz.Prng) *agent {
	return &agent{maze: m, planning: planning, alpha: alpha, gamma: gamma, epsilon: epsilon, prng: prng,
		q: make([][4]float64, m.grid.Size()), model: make([][4]*outcome, m.grid.Size())}
}

// greedy returns the moves with the highest Q value in a cell.
func (a *agent) greedy(cell int) []int {
	best := a.q[cell][0]
	for mv := 1; mv < 4; mv++ {
		best = max(best, a.q[cell][mv])
	}
	var moves []int
	for mv := 0; mv < 4; mv++ {
		if a.q[cell][mv] == best {
			moves = append(moves, mv)
		}
	}
	return moves
}

// choose is epsilon-greedy: usually a best move (ties broken at random), sometimes any move.
func (a *agent) choose(cell int) int {
	if a.prng.NextDouble() < a.epsilon {
		return a.prng.NextInt(4)
	}
	best := a.greedy(cell)
	if len(best) == 1 {
		return best[0]
	}
	return best[a.prng.NextInt(len(best))]
}

// update is the Q-learning update towards the reward plus the discounted value of the best next move.
func (a *agent) update(cell, mv int, reward float64, after int) {
	future := 0.0
	if after != a.maze.goal {
		future = a.q[after][0]
		for m := 1; m < 4; m++ {
			future = max(future, a.q[after][m])
		}
	}
	a.q[cell][mv] += a.alpha * (reward + a.gamma*future - a.q[cell][mv])
}

// episode is one real episode from the start, with planning after every move. Returns the number of
// moves.
func (a *agent) episode(maxSteps int) int {
	cell := a.maze.start
	steps := 0
	for cell != a.maze.goal && steps < maxSteps {
		mv := a.choose(cell)
		result := a.maze.step(cell, mv)
		a.update(cell, mv, result.reward, result.after)
		if a.model[cell][mv] == nil {
			a.seen = append(a.seen, move{cell, mv})
		}
		a.model[cell][mv] = &result
		for i := 0; i < a.planning; i++ {
			made := a.seen[a.prng.NextInt(len(a.seen))]
			imagined := a.model[made.cell][made.move]
			a.update(made.cell, made.move, imagined.reward, imagined.after)
		}
		cell = result.after
		steps++
	}
	return steps
}

// view draws one agent: its greedy move as an arrow in every cell it values, and its model as a table
// that gains a row for each cell the agent has moved from.
type view struct {
	agent  *agent
	grid   *algoviz.Grid
	arrows []string
	rows   []int
	known  [][4]int // the destination each model cell shows
	table  *algoviz.Grid
}

func newView(t *algoviz.Tracer, a *agent, showModel bool) *view {
	v := &view{agent: a, grid: a.maze.grid}
	v.arrows = make([]string, v.grid.Size())
	v.rows = make([]int, v.grid.Size())
	for i := range v.rows {
		v.rows[i] = -1
	}
	v.known = make([][4]int, v.grid.Size())
	for i := range v.known {
		v.known[i] = [4]int{-2, -2, -2, -2}
	}
	if showModel {
		v.table = t.Table("model", []string{}, arrows)
	}
	return v
}

func (v *view) name(cell int) string {
	return strconv.Itoa(v.grid.Row(cell)) + "," + strconv.Itoa(v.grid.Col(cell))
}

func (v *view) show() {
	grid := v.grid
	for cell := 0; cell < grid.Size(); cell++ {
		if cell == v.agent.maze.goal || grid.IsWall(grid.Row(cell), grid.Col(cell)) {
			continue
		}
		best := v.agent.greedy(cell)[0]
		arrow := ""
		if v.agent.q[cell][best] > 0.0 {
			arrow = arrows[best]
		}
		if arrow != v.arrows[cell] {
			v.arrows[cell] = arrow
			if arrow == "" {
				grid.Clear(grid.Row(cell), grid.Col(cell))
			} else {
				grid.SetText(grid.Row(cell), grid.Col(cell), arrow)
			}
		}
	}
	if v.table == nil {
		return
	}
	for _, made := range v.agent.seen {
		cell := made.cell
		mv := made.move
		after := v.agent.model[cell][mv].after
		if v.rows[cell] == -1 {
			v.rows[cell] = v.table.AddRow(v.name(cell))
		}
		if v.known[cell][mv] != after {
			if v.known[cell][mv] != -2 {
				v.table.Mark(v.rows[cell], mv, "rejected")
			}
			v.known[cell][mv] = after
			if after == cell {
				v.table.SetText(v.rows[cell], mv, "stays")
			} else {
				v.table.SetText(v.rows[cell], mv, v.name(after))
			}
		}
	}
}

func cellAt(grid *algoviz.Grid, position algoviz.JSON) int {
	return grid.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Goal")
	t.Legend("active", "Start")
	t.Legend("rejected", "Wall that moves / corrected by experience")
	grid := t.Grid("maze", input.Get("maze"))
	start := cellAt(grid, input.Get("start"))
	goal := cellAt(grid, input.Get("goal"))
	var closed []int
	for _, position := range input.Get("closed").Items() {
		closed = append(closed, cellAt(grid, position))
	}
	m := newMaze(grid, start, goal, closed)
	grid.MarkCell(start, "active")
	grid.MarkCell(goal, "target")
	for _, cell := range closed {
		grid.MarkCell(cell, "rejected")
	}
	plans := input.Get("planning").Ints()
	seed := uint64(input.Get("seed").Int())
	var agents []*agent
	for _, n := range plans {
		agents = append(agents, newAgent(m, n, input.Get("alpha").Float(), input.Get("gamma").Float(),
			input.Get("epsilon").Float(), algoviz.NewPrng(seed)))
	}
	shown := input.Get("shown").Int()
	v := newView(t, agents[shown], plans[shown] > 0)
	var names []string
	for _, n := range plans {
		names = append(names, "n = "+strconv.Itoa(n))
	}
	chart := t.Plot("steps per episode", names, "episode", "moves", algoviz.LogY())
	chart.Reference("shortest", float64(m.shortest()))
	t.Set("planning n", plans[shown])
	change := input.Get("change")
	episodes := input.Get("episodes").Int()
	maxSteps := input.Get("max_steps").Int()
	for episode := 1; episode <= episodes; episode++ {
		if !change.IsNull() && episode == change.Get("episode").Int() {
			for _, position := range change.Get("close").Items() {
				m.closed[cellAt(grid, position)] = true
				grid.MarkCell(cellAt(grid, position), "rejected")
			}
			for _, position := range change.Get("open").Items() {
				m.closed[cellAt(grid, position)] = false
				grid.MarkCell(cellAt(grid, position), "idle")
			}
			chart.Reference("shortest", float64(m.shortest()))
			t.Note("The maze changes. The agents' models still describe the old maze until real moves correct them")
		}
		t.Set("episode", episode)
		for a := range agents {
			steps := agents[a].episode(maxSteps)
			chart.Add(names[a], float64(episode), float64(steps))
		}
		v.show()
	}
	for a := range agents {
		cell := start
		visited := make([]bool, grid.Size())
		moves := 0
		for cell != goal && !visited[cell] {
			visited[cell] = true
			cell = m.step(cell, agents[a].greedy(cell)[0]).after
			moves++
		}
		result := "never reach the goal"
		if cell == goal {
			result = "reach the goal in " + strconv.Itoa(moves) + " moves"
		}
		t.Note(names[a] + ": following its best moves from the start, it would " + result)
	}
}
