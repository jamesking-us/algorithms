// SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff.
package sarsa

import (
	"strconv"

	"algoviz"
)

// The four moves, in the order of the table's columns.
var arrows = []string{"↑", "→", "↓", "←"}
var rowStep = [4]int{-1, 0, 1, 0}
var colStep = [4]int{0, 1, 0, -1}

const stepReward = -1.0    // every move costs one
const cliffReward = -100.0 // and stepping off the cliff a hundred, and back to the start

// agent is an agent on a grid world with a cliff, and its estimate of every move in every cell.
//
// Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
// costs 100 and puts it back at the start. An episode ends at the goal.
type agent struct {
	world        *algoviz.Grid
	start        int
	goal         int
	cliff        []bool
	discount     float64
	learningRate float64
	epsilon      float64
	prng         *algoviz.Prng
	t            *algoviz.Tracer
	q            [][4]float64
	rowOf        []int
	table        *algoviz.Grid
}

func newAgent(world *algoviz.Grid, start, goal int, cliff []bool, discount, learningRate, epsilon float64,
	prng *algoviz.Prng, t *algoviz.Tracer) *agent {
	a := &agent{world: world, start: start, goal: goal, cliff: cliff, discount: discount,
		learningRate: learningRate, epsilon: epsilon, prng: prng, t: t}
	a.q = make([][4]float64, world.Size())
	// The table has a row for every cell in which the agent has a choice to make.
	a.rowOf = make([]int, world.Size())
	labels := []string{}
	for cell := 0; cell < world.Size(); cell++ {
		a.rowOf[cell] = -1
		if cell != goal && !cliff[cell] {
			a.rowOf[cell] = len(labels)
			labels = append(labels, strconv.Itoa(world.Row(cell))+","+strconv.Itoa(world.Col(cell)))
		}
	}
	a.table = t.Table("q", labels, arrows)
	for cell := 0; cell < world.Size(); cell++ {
		if cliff[cell] {
			world.SetCell(cell, -100)
			world.MarkCell(cell, "rejected")
		}
	}
	world.MarkCell(goal, "target")
	return a
}

// bestOf returns the move with the highest estimate, the first of them if several are equal.
func bestOf(estimates [4]float64) int {
	best := 0
	for move := 1; move < 4; move++ {
		if estimates[move] > estimates[best] {
			best = move
		}
	}
	return best
}

// after returns the cell a move leads to: the same cell when the edge is in the way.
func (a *agent) after(cell, move int) int {
	r := a.world.Row(cell) + rowStep[move]
	c := a.world.Col(cell) + colStep[move]
	if r < 0 || r >= a.world.Rows() || c < 0 || c >= a.world.Cols() {
		return cell
	}
	return a.world.Cell(r, c)
}

// choose is epsilon-greedy: mostly the best move known so far, but now and then a random one.
func (a *agent) choose(cell int) int {
	if a.prng.NextDouble() < a.epsilon {
		a.t.Note("A random move this time, to explore")
		return a.prng.NextInt(4)
	}
	return bestOf(a.q[cell])
}

// runEpisode walks from the start to the goal or the step limit, learning from every move. Returns
// the rewards collected.
//
// Only the first shownSteps moves are recorded.
func (a *agent) runEpisode(maxSteps, shownSteps int) float64 {
	world, t, q := a.world, a.t, a.q
	cell := a.start
	world.MarkCell(cell, "active")
	move := a.choose(cell)
	total := 0.0
	steps := 0
	for cell != a.goal && steps < maxSteps {
		if steps == shownSteps {
			world.MarkCell(cell, "idle")
			t.Note("The rest of this episode runs without being shown")
			t.Pause()
		}
		a.table.Mark(a.rowOf[cell], move, "active")
		arrived := a.after(cell, move)
		reward := stepReward
		if a.cliff[arrived] {
			reward = cliffReward
			t.Note("Over the edge of the cliff: -100, and back to the start")
			arrived = a.start
		}
		total += reward
		steps++
		if arrived != cell {
			world.MarkCell(cell, "idle")
			if arrived != a.goal {
				world.MarkCell(arrived, "active")
			}
		}

		// The next move is chosen now, by the same exploring rule, and the update looks at it:
		// state, action, reward, state, action.
		following := 0
		ahead := 0.0
		if arrived != a.goal {
			following = a.choose(arrived)
			ahead = q[arrived][following]
		}
		target := reward + a.discount*ahead
		before := q[cell][bestOf(q[cell])]
		q[cell][move] += a.learningRate * (target - q[cell][move])
		a.table.SetReal(a.rowOf[cell], move, q[cell][move])
		if q[cell][bestOf(q[cell])] != before {
			world.SetReal(world.Row(cell), world.Col(cell), q[cell][bestOf(q[cell])])
		}
		a.table.Mark(a.rowOf[cell], move, "idle")
		cell = arrived
		move = following
	}
	if cell != a.goal {
		world.MarkCell(cell, "idle")
	}
	return total
}

// showChanges brings both tables up to date, given the estimates they showed last.
func (a *agent) showChanges(shown [][4]float64) {
	for cell := 0; cell < a.world.Size(); cell++ {
		if a.rowOf[cell] == -1 {
			continue
		}
		for move := 0; move < 4; move++ {
			if a.q[cell][move] != shown[cell][move] {
				a.table.SetReal(a.rowOf[cell], move, a.q[cell][move])
			}
		}
		worth := a.q[cell][bestOf(a.q[cell])]
		if worth != shown[cell][bestOf(shown[cell])] {
			a.world.SetReal(a.world.Row(cell), a.world.Col(cell), worth)
		}
	}
}

// learn runs the episodes. The first shownSteps moves are shown one by one, the rest only by what
// they changed.
//
// The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
// chart shows the average reward of every ten episodes.
func (a *agent) learn(episodes, maxSteps, shownSteps int) {
	t := a.t
	chart := t.Plot("reward", []string{"reward"}, "episode", "reward per episode")
	shown := append([][4]float64(nil), a.q...)
	nextReport := 1
	total := 0.0
	t.Set("episode", 1)
	for episode := 1; episode <= episodes; episode++ {
		total += a.runEpisode(maxSteps, shownSteps)
		t.Resume()
		if episode%10 == 0 {
			chart.Add("reward", float64(episode), total/10)
			total = 0.0
		}
		if episode == nextReport || episode == episodes {
			t.Set("episode", episode)
			a.showChanges(shown)
			shown = append([][4]float64(nil), a.q...)
			if episode == 1 {
				t.Note("From here on the tables are brought up to date after episodes 8 and 64 and at the end")
			}
			nextReport = 8 * nextReport
		}
		t.Pause() // the next episode runs, but its steps are not recorded
	}
	t.Resume()
}

// greedyPath follows the best known move from the start until the goal. Returns the cells passed
// through.
func (a *agent) greedyPath() []int {
	world, t := a.world, a.t
	path := []int{a.start}
	onPath := make([]bool, world.Size())
	cell := a.start
	for cell != a.goal {
		onPath[cell] = true
		world.MarkCell(cell, "path")
		move := bestOf(a.q[cell])
		a.table.Mark(a.rowOf[cell], move, "path")
		cell = a.after(cell, move)
		if a.cliff[cell] {
			t.Note("The best known moves from the start lead over the cliff: not enough has been learned yet")
			return path
		}
		if onPath[cell] {
			t.Note("The best known moves from the start go round in a circle: not enough has been learned yet")
			return path
		}
		path = append(path, cell)
	}
	t.Note("The best known moves from the start reach the goal in " + strconv.Itoa(len(path)-1) + " steps")
	return path
}

func cellAt(world *algoviz.Grid, position algoviz.JSON) int {
	return world.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	world := t.Grid("world", input.Get("world"))
	cliff := make([]bool, world.Size())
	for _, place := range input.Get("cliff").Items() {
		cliff[cellAt(world, place)] = true
	}
	a := newAgent(world, cellAt(world, input.Get("start")), cellAt(world, input.Get("goal")), cliff,
		input.Get("discount").Float(), input.Get("learning_rate").Float(), input.Get("epsilon").Float(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	a.learn(input.Get("episodes").Int(), input.Get("max_steps").Int(), input.Get("shown_steps").Int())
	a.greedyPath()
}
