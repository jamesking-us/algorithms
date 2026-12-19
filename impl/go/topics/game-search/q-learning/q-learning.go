// Q-learning: learn how good every move is in every cell of a grid world, only by trying moves.
package qlearning

import (
	"strconv"

	"algoviz"
)

// The four moves, in the order of the table's columns.
var (
	arrows  = []string{"↑", "→", "↓", "←"}
	rowStep = [4]int{-1, 0, 1, 0}
	colStep = [4]int{0, 1, 0, -1}
)

// agent is an agent in a grid world, and its estimate of every move in every cell.
//
// Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
// move earns the step reward and always succeeds, except that a move into a wall or off the
// grid leaves the agent where it is.
type agent struct {
	world        *algoviz.Grid
	start        int
	goal         int
	pit          int
	stepReward   float64
	discount     float64
	learningRate float64
	epsilon      float64
	prng         *algoviz.Prng
	t            *algoviz.Tracer
	q            [][4]float64
	tried        [][4]bool
	rowOf        []int
	table        *algoviz.Grid
}

func newAgent(world *algoviz.Grid, start, goal, pit int, stepReward, discount, learningRate, epsilon float64,
	prng *algoviz.Prng, t *algoviz.Tracer) *agent {
	a := &agent{world: world, start: start, goal: goal, pit: pit, stepReward: stepReward, discount: discount,
		learningRate: learningRate, epsilon: epsilon, prng: prng, t: t}
	a.q = make([][4]float64, world.Size())
	a.tried = make([][4]bool, world.Size())
	// The table has a row for every cell in which the agent has a choice to make.
	a.rowOf = make([]int, world.Size())
	var labels []string
	for cell := 0; cell < world.Size(); cell++ {
		a.rowOf[cell] = -1
		if cell != goal && cell != pit && !world.IsWall(world.Row(cell), world.Col(cell)) {
			a.rowOf[cell] = len(labels)
			labels = append(labels, strconv.Itoa(world.Row(cell))+","+strconv.Itoa(world.Col(cell)))
		}
	}
	a.table = t.Table("q", labels, arrows)
	world.SetCell(goal, 100)
	world.MarkCell(goal, "target")
	world.SetCell(pit, -100)
	world.MarkCell(pit, "rejected")
	return a
}

// hundredths is a value as a whole number of hundredths, rounded to the nearest: the cells on screen hold
// integers.
func hundredths(value float64) int {
	if value < 0 {
		return -int(-value*100.0 + 0.5)
	}
	return int(value*100.0 + 0.5)
}

// bestOf is the move with the highest estimate, the first of them if several are equal.
func bestOf(estimates [4]float64) int {
	best := 0
	for move := 1; move < 4; move++ {
		if estimates[move] > estimates[best] {
			best = move
		}
	}
	return best
}

// after is the cell a move leads to: the same cell when a wall or the edge is in the way.
func (a *agent) after(cell, move int) int {
	r := a.world.Row(cell) + rowStep[move]
	c := a.world.Col(cell) + colStep[move]
	if r < 0 || r >= a.world.Rows() || c < 0 || c >= a.world.Cols() || a.world.IsWall(r, c) {
		return cell
	}
	return a.world.Cell(r, c)
}

// worth is what being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move.
func (a *agent) worth(cell int) float64 {
	if cell == a.goal {
		return 1.0
	}
	if cell == a.pit {
		return -1.0
	}
	return a.q[cell][bestOf(a.q[cell])]
}

// choose takes mostly the best move known so far, but now and then a random one, so that every move gets tried.
func (a *agent) choose(cell int) int {
	if a.prng.NextDouble() < a.epsilon {
		a.t.Note("A random move this time, to explore")
		return a.prng.NextInt(4)
	}
	return bestOf(a.q[cell])
}

// runEpisode walks from the start until an exit or the step limit, learning from every move. Returns the
// steps taken.
func (a *agent) runEpisode(maxSteps int) int {
	cell := a.start
	a.world.MarkCell(cell, "active")
	steps := 0
	for cell != a.goal && cell != a.pit && steps < maxSteps {
		move := a.choose(cell)
		a.table.Mark(a.rowOf[cell], move, "active")
		arrived := a.after(cell, move)
		if arrived != cell {
			a.world.MarkCell(cell, "idle")
			if arrived != a.goal && arrived != a.pit {
				a.world.MarkCell(arrived, "active")
			}
		}
		steps++

		// What the move turned out to be worth: its reward, and the discounted worth of where it led.
		target := a.stepReward + a.discount*a.worth(arrived)
		a.t.Set("target", hundredths(target))
		before := hundredths(a.worth(cell))
		// Move the estimate part of the way from what it was towards the target.
		a.q[cell][move] += a.learningRate * (target - a.q[cell][move])
		a.tried[cell][move] = true
		a.table.Set(a.rowOf[cell], move, hundredths(a.q[cell][move]))
		if hundredths(a.worth(cell)) != before {
			a.world.SetCell(cell, hundredths(a.worth(cell)))
		}
		a.table.Mark(a.rowOf[cell], move, "idle")
		cell = arrived
	}
	if cell != a.goal && cell != a.pit {
		a.world.MarkCell(cell, "idle")
	}
	a.t.Set("target", nil)
	return steps
}

// showChanges brings both tables up to date, given the estimates they showed last.
func (a *agent) showChanges(shown [][4]float64, shownTried [][4]bool) {
	for cell := 0; cell < a.world.Size(); cell++ {
		if a.rowOf[cell] == -1 {
			continue
		}
		for move := 0; move < 4; move++ {
			changed := hundredths(a.q[cell][move]) != hundredths(shown[cell][move])
			if a.tried[cell][move] && (changed || !shownTried[cell][move]) {
				a.table.Set(a.rowOf[cell], move, hundredths(a.q[cell][move]))
			}
		}
		if hundredths(a.worth(cell)) != hundredths(shown[cell][bestOf(shown[cell])]) {
			a.world.SetCell(cell, hundredths(a.worth(cell)))
		}
	}
}

// learn runs the episodes. The first is shown move by move, the rest only by what they changed.
//
// The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
// The chart shows the average length of the episodes since the previous point.
func (a *agent) learn(episodes, maxSteps int) {
	chart := a.t.Plot("length", []string{"steps"}, "episode", "steps per episode")
	shown := append([][4]float64(nil), a.q...)
	shownTried := append([][4]bool(nil), a.tried...)
	nextReport := 1
	steps := 0
	since := 0
	a.t.Set("episode", 1)
	for episode := 1; episode <= episodes; episode++ {
		steps += a.runEpisode(maxSteps)
		since++
		if episode != nextReport && episode != episodes {
			continue
		}
		if episode > 1 {
			a.t.Resume()
			a.t.Set("episode", episode)
			a.showChanges(shown, shownTried)
		}
		chart.Add("steps", float64(episode), float64(steps)/float64(since))
		if episode == episodes {
			break
		}
		if episode == 1 {
			a.t.Note("Later episodes repeat exactly these steps. From here on the tables are " +
				"brought up to date after episodes 2, 4, 8 and so on")
		}
		shown = append([][4]float64(nil), a.q...)
		shownTried = append([][4]bool(nil), a.tried...)
		nextReport = 2 * nextReport
		steps = 0
		since = 0
		a.t.Pause() // the episodes up to the next report run, but their steps are not recorded
	}
}

// greedyPath follows the best known move from the start until an exit. Returns the cells passed through.
func (a *agent) greedyPath() []int {
	path := []int{a.start}
	onPath := make([]bool, a.world.Size())
	cell := a.start
	for cell != a.goal && cell != a.pit {
		onPath[cell] = true
		a.world.MarkCell(cell, "path")
		move := bestOf(a.q[cell])
		a.table.Mark(a.rowOf[cell], move, "path")
		cell = a.after(cell, move)
		if onPath[cell] {
			a.t.Note("The best known moves from the start never reach an exit: not enough has been learned yet")
			return path
		}
		path = append(path, cell)
	}
	steps := len(path) - 1
	if cell == a.goal {
		a.t.Note("The best known moves from the start reach the goal in " + strconv.Itoa(steps) + " steps")
	} else {
		a.t.Note("The best known moves from the start end in the pit after " + strconv.Itoa(steps) + " steps")
	}
	return path
}

func cellAt(world *algoviz.Grid, position algoviz.JSON) int {
	return world.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	world := t.Grid("world", input.Get("world"))
	a := newAgent(world, cellAt(world, input.Get("start")), cellAt(world, input.Get("goal")),
		cellAt(world, input.Get("pit")), input.Get("step_reward").Float(), input.Get("discount").Float(),
		input.Get("learning_rate").Float(), input.Get("epsilon").Float(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	a.learn(input.Get("episodes").Int(), input.Get("max_steps").Int())
	a.greedyPath()
}
