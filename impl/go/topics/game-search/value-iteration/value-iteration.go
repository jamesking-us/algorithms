// Value iteration: find how much every cell of a grid world is worth by repeating one local update.
package valueiteration

import (
	"slices"
	"strconv"

	"algoviz"
)

// hundredths is a value as a whole number of hundredths, rounded to the nearest: the cells on screen hold
// integers.
func hundredths(value float64) int {
	if value < 0 {
		return -int(-value*100.0 + 0.5)
	}
	return int(value*100.0 + 0.5)
}

// sweep applies the Bellman update once to every cell, in place. Returns the largest change it made.
func sweep(world *algoviz.Grid, values []float64, goal, pit int, stepReward, discount float64) float64 {
	largest := 0.0
	for cell := 0; cell < world.Size(); cell++ {
		if cell == goal || cell == pit || world.IsWall(world.Row(cell), world.Col(cell)) {
			continue // the values of the two exits are given, and a wall has none
		}
		world.MarkCell(cell, "active")
		moves := 0
		best := 0.0
		for neighbour := range world.Neighbors(cell) {
			// A move earns the step reward now and the neighbour's value, discounted, from then on.
			worth := stepReward + discount*values[neighbour]
			if moves == 0 || worth > best {
				best = worth
			}
			moves++
		}
		if moves > 0 {
			change := best - values[cell]
			if change < 0 {
				change = -change
			}
			if change > largest {
				largest = change
			}
			values[cell] = best
			world.SetCell(cell, hundredths(best))
		}
		world.MarkCell(cell, "idle")
	}
	return largest
}

// solve returns the value of every cell: the best total of discounted rewards that can be collected from it.
//
// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
// always succeed. The first sweep is shown cell by cell, later ones only by their results.
func solve(world *algoviz.Grid, goal, pit int, stepReward, discount, tolerance float64, maxSweeps int,
	t *algoviz.Tracer) []float64 {
	chart := t.Plot("change", []string{"largest change"}, "sweep", "largest change")
	values := make([]float64, world.Size())
	values[goal] = 1.0
	world.SetCell(goal, 100)
	world.MarkCell(goal, "target")
	values[pit] = -1.0
	world.SetCell(pit, -100)
	world.MarkCell(pit, "rejected")

	sweeps := 0
	for {
		before := slices.Clone(values)
		change := sweep(world, values, goal, pit, stepReward, discount)
		sweeps++
		if sweeps > 1 {
			t.Resume()
			for cell := 0; cell < world.Size(); cell++ {
				if hundredths(values[cell]) != hundredths(before[cell]) {
					world.SetCell(cell, hundredths(values[cell])) // what the sweep changed, unrecorded
				}
			}
		}
		t.Set("sweep", sweeps)
		chart.Add("largest change", float64(sweeps), change)
		if change < tolerance {
			t.Note("The largest change is below the tolerance: the values have settled after " + strconv.Itoa(sweeps) + " sweeps")
			break
		}
		if sweeps == maxSweeps {
			t.Note("Stopped at the limit of " + strconv.Itoa(maxSweeps) + " sweeps: the values were still changing")
			break
		}
		if sweeps == 1 {
			t.Note("Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown")
		}
		t.Pause() // the next sweep runs, but its steps are not recorded
	}
	return values
}

// greedyPath follows the best move from the start until the game ends. Returns the cells passed through.
func greedyPath(world *algoviz.Grid, values []float64, start, goal, pit int, t *algoviz.Tracer) []int {
	path := []int{start}
	onPath := make([]bool, world.Size())
	cell := start
	for cell != goal && cell != pit {
		onPath[cell] = true
		world.MarkCell(cell, "path")
		best := -1
		for neighbour := range world.Neighbors(cell) {
			// Every move earns the same step reward, so the best move is to the most valuable neighbour.
			if best == -1 || values[neighbour] > values[best] {
				best = neighbour
			}
		}
		if best == -1 || onPath[best] {
			t.Note("The best moves from the start go round in a circle: nothing makes an exit better than wandering")
			return path
		}
		cell = best
		path = append(path, cell)
	}
	steps := len(path) - 1
	if cell == goal {
		t.Note("The best moves from the start reach the goal in " + strconv.Itoa(steps) + " steps")
	} else {
		t.Note("The best moves from the start end in the pit after " + strconv.Itoa(steps) + " steps: every other way costs more")
	}
	return path
}

func cellAt(world *algoviz.Grid, position algoviz.JSON) int {
	return world.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	world := t.Grid("world", input.Get("world"))
	start := cellAt(world, input.Get("start"))
	goal := cellAt(world, input.Get("goal"))
	pit := cellAt(world, input.Get("pit"))
	values := solve(world, goal, pit, input.Get("step_reward").Float(), input.Get("discount").Float(),
		input.Get("tolerance").Float(), input.Get("max_sweeps").Int(), t)
	greedyPath(world, values, start, goal, pit, t)
}
