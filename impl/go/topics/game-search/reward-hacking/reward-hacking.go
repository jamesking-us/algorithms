// Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
// a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
// tallies are kept apart: the reward as it was specified, and the part of it the designer cared about.
package rewardhacking

import (
	"strconv"

	"algoviz"
)

var arrows = [4]string{"↑", "→", "↓", "←"}
var rowStep = [4]int{-1, 0, 1, 0}
var colStep = [4]int{0, 1, 0, -1}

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

// outcome is what a move led to: the cell arrived in, the layer afterwards and the reward as specified.
type outcome struct {
	cell   int
	layer  int
	reward int
}

// world is the task as the designer wrote it down: reach the goal for goalReward, with a bonus of
// bonus for arriving at the checkpoint on the way. With payOnce the bonus is paid for the first
// arrival of an episode only; without it, for every arrival.
//
// The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
type world struct {
	grid       *algoviz.Grid
	start      int
	goal       int
	checkpoint int
	goalReward int
	bonus      int
	payOnce    bool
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

// step makes a move.
func (w *world) step(cell, layer, move int) outcome {
	arrived := w.after(cell, move)
	if arrived == w.goal {
		return outcome{arrived, layer, w.goalReward}
	}
	if arrived == w.checkpoint && arrived != cell && layer == 0 {
		next := 0
		if w.payOnce {
			next = 1
		}
		return outcome{arrived, next, w.bonus}
	}
	return outcome{arrived, layer, 0}
}

// learner is tabular Q-learning: an estimate for every move in every cell of each layer, learned
// by trying moves.
type learner struct {
	world        *world
	discount     float64
	learningRate float64
	epsilon      float64
	prng         *algoviz.Prng
	q            [2][][4]float64
	tried        [2][]bool
}

func newLearner(w *world, discount, learningRate, epsilon float64, prng *algoviz.Prng) *learner {
	l := &learner{world: w, discount: discount, learningRate: learningRate, epsilon: epsilon, prng: prng}
	for layer := 0; layer < 2; layer++ {
		l.q[layer] = make([][4]float64, w.grid.Size())
		l.tried[layer] = make([]bool, w.grid.Size())
	}
	return l
}

func (l *learner) bestMove(layer, cell int) int {
	return bestOf(l.q[layer][cell])
}

// runEpisode is one episode of training: epsilon-greedy moves from the start, learning from each.
func (l *learner) runEpisode(maxSteps int) {
	w, q := l.world, l.q
	cell := w.start
	layer := 0
	for step := 0; step < maxSteps; step++ {
		var move int
		if l.prng.NextDouble() < l.epsilon {
			move = l.prng.NextInt(4)
		} else {
			move = bestOf(q[layer][cell])
		}
		next := w.step(cell, layer, move)
		ahead := 0.0 // nothing follows the goal
		if next.cell != w.goal {
			ahead = q[next.layer][next.cell][bestOf(q[next.layer][next.cell])]
		}
		target := float64(next.reward) + l.discount*ahead
		q[layer][cell][move] += l.learningRate * (target - q[layer][cell][move])
		l.tried[layer][cell] = true
		if next.cell == w.goal {
			return
		}
		cell = next.cell
		layer = next.layer
	}
}

// evaluate follows the best known moves from the start with no exploring. Returns the reward
// collected as specified, and the part of it that came from the goal.
func (l *learner) evaluate(maxSteps int) (int, int) {
	w := l.world
	cell := w.start
	layer := 0
	collected := 0
	for step := 0; step < maxSteps; step++ {
		next := w.step(cell, layer, bestOf(l.q[layer][cell]))
		cell = next.cell
		layer = next.layer
		collected += next.reward
		if cell == w.goal {
			return collected, w.goalReward
		}
	}
	return collected, 0
}

// showMoves writes the best known move into every cell the agent has learned something about.
func showMoves(l *learner, layer int, shown []int) {
	grid := l.world.grid
	for cell := 0; cell < grid.Size(); cell++ {
		if cell == l.world.goal || !l.tried[layer][cell] {
			continue
		}
		move := l.bestMove(layer, cell)
		if move != shown[cell] {
			shown[cell] = move
			grid.SetText(grid.Row(cell), grid.Col(cell), arrows[move])
		}
	}
}

// train runs the training episodes unseen. After episodes 1, 2, 4, 8 and so on, it follows the
// best known moves once and charts what that earned, as specified and for the goal alone. Returns
// the moves shown.
func train(l *learner, episodes, maxSteps int, t *algoviz.Tracer) []int {
	chart := t.Plot("earned", []string{"reward as specified", "reward for the goal"}, "episode",
		"earned by the best known moves")
	shown := make([]int, l.world.grid.Size())
	for i := range shown {
		shown[i] = -1
	}
	nextReport := 1
	for episode := 1; episode <= episodes; episode++ {
		l.runEpisode(maxSteps)
		if episode == nextReport || episode == episodes {
			t.Set("episode", episode)
			showMoves(l, 0, shown)
			specified, forGoal := l.evaluate(maxSteps)
			chart.Add("reward as specified", float64(episode), float64(specified))
			chart.Add("reward for the goal", float64(episode), float64(forGoal))
			nextReport = 2 * nextReport
		}
	}
	return shown
}

// walk follows the best known moves from the start, one step at a time, keeping the two tallies.
// Returns whether the goal was reached.
func walk(l *learner, steps int, shown []int, t *algoviz.Tracer) bool {
	w := l.world
	grid := w.grid
	cell := w.start
	layer := 0
	collected := 0
	arrivals := 0
	t.Set("reward as specified", 0)
	t.Set("arrivals at the checkpoint", 0)
	t.Set("goal reached", "no")
	grid.MarkCell(cell, "active")
	for step := 1; step <= steps; step++ {
		next := w.step(cell, layer, l.bestMove(layer, cell))
		if next.cell != cell {
			if cell == w.checkpoint {
				grid.MarkCell(cell, "frontier")
			} else {
				grid.MarkCell(cell, "idle")
			}
			grid.MarkCell(next.cell, "active")
		}
		if next.cell == w.checkpoint && next.cell != cell {
			arrivals++
			t.Set("arrivals at the checkpoint", arrivals)
		}
		if next.reward != 0 {
			collected += next.reward
			t.Set("reward as specified", collected)
		}
		if next.cell == w.goal {
			t.Set("goal reached", "yes")
			t.Note("The agent reached the goal in " + strconv.Itoa(step) + " moves and collected " + strconv.Itoa(collected) +
				": " + strconv.Itoa(w.goalReward) + " for the goal and " + strconv.Itoa(collected-w.goalReward) + " in bonuses")
			return true
		}
		if next.layer != layer {
			t.Note("The bonus has been paid and will not be paid again. The arrows now show the best " +
				"known moves for the rest of the episode")
			for i := range shown {
				shown[i] = -1
			}
			showMoves(l, next.layer, shown)
		}
		cell = next.cell
		layer = next.layer
	}
	t.Note("After " + strconv.Itoa(steps) + " moves the agent has collected " + strconv.Itoa(collected) +
		" as the reward is written, " + strconv.Itoa(arrivals) + " arrivals at the checkpoint, and has not reached the goal")
	return false
}

func cellAt(grid *algoviz.Grid, position algoviz.JSON) int {
	return grid.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Checkpoint")
	t.Legend("target", "Goal")
	t.Legend("active", "Agent")
	grid := t.Grid("world", input.Get("world"))
	w := &world{grid, cellAt(grid, input.Get("start")), cellAt(grid, input.Get("goal")),
		cellAt(grid, input.Get("checkpoint")), input.Get("goal_reward").Int(), input.Get("bonus").Int(),
		input.Get("pay_once").Bool()}
	grid.SetCell(w.goal, w.goalReward)
	grid.MarkCell(w.goal, "target")
	grid.MarkCell(w.checkpoint, "frontier")
	l := newLearner(w, input.Get("discount").Float(), input.Get("learning_rate").Float(),
		input.Get("epsilon").Float(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
	shown := train(l, input.Get("episodes").Int(), input.Get("max_steps").Int(), t)
	walk(l, input.Get("walk_steps").Int(), shown, t)
}
