// Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
// probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
// preference of every move made up or down in proportion to the return that followed it.
package policygradient

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// The four moves, in the order of the table's columns.
var arrows = []string{"↑", "→", "↓", "←"}
var rowStep = [4]int{-1, 0, 1, 0}
var colStep = [4]int{0, 1, 0, -1}

// episode is one walk through the world: the cells stood in, the moves made there and the rewards
// they earned.
type episode struct {
	cells   []int
	moves   []int
	rewards []float64
}

// agent is an agent in a grid world whose only knowledge is a table of preferences, one per move
// per cell.
//
// Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
// reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
type agent struct {
	world        *algoviz.Grid
	start        int
	goal         int
	stepReward   float64
	goalReward   float64
	discount     float64
	learningRate float64
	useBaseline  bool
	prng         *algoviz.Prng
	t            *algoviz.Tracer
	preference   [][]float64
	baseline     float64 // the average of the returns seen in earlier episodes
	seen         int     // how many returns that average is over
	rowOf        []int
	table        *algoviz.Grid
	shown        [][4]int // the percentages the table shows
	shownArrow   []int
}

func newAgent(world *algoviz.Grid, start, goal int, stepReward, goalReward, discount, learningRate float64,
	useBaseline bool, prng *algoviz.Prng, t *algoviz.Tracer) *agent {
	a := &agent{world: world, start: start, goal: goal, stepReward: stepReward, goalReward: goalReward,
		discount: discount, learningRate: learningRate, useBaseline: useBaseline, prng: prng, t: t}
	a.preference = make([][]float64, world.Size())
	a.shown = make([][4]int, world.Size())
	a.shownArrow = make([]int, world.Size())
	// The table has a row for every cell in which the agent has a choice to make.
	a.rowOf = make([]int, world.Size())
	labels := []string{}
	for cell := 0; cell < world.Size(); cell++ {
		a.preference[cell] = make([]float64, 4)
		a.shown[cell] = [4]int{-1, -1, -1, -1}
		a.shownArrow[cell] = -1
		a.rowOf[cell] = -1
		if cell != goal && !world.IsWall(world.Row(cell), world.Col(cell)) {
			a.rowOf[cell] = len(labels)
			labels = append(labels, strconv.Itoa(world.Row(cell))+","+strconv.Itoa(world.Col(cell)))
		}
	}
	a.table = t.Table("policy", labels, arrows)
	world.MarkCell(goal, "target")
	return a
}

// softmax returns probabilities proportional to exp(preference). The largest is subtracted first
// so exp cannot overflow.
func softmax(preferences []float64) []float64 {
	top := preferences[0]
	for _, value := range preferences {
		if value > top {
			top = value
		}
	}
	weights := make([]float64, len(preferences))
	total := 0.0
	for move := range preferences {
		weights[move] = fmath.Exp(preferences[move] - top)
		total += weights[move]
	}
	for move := range weights {
		weights[move] /= total
	}
	return weights
}

// sample returns the move whose slice of [0, 1) contains u, the slices being as wide as the
// probabilities.
func sample(probabilities []float64, u float64) int {
	edge := 0.0
	for move := 0; move < len(probabilities)-1; move++ {
		edge += probabilities[move]
		if u < edge {
			return move
		}
	}
	return len(probabilities) - 1
}

// returnsOf returns the return after each step: its reward plus the discounted return of the rest
// of the episode.
func returnsOf(rewards []float64, discount float64) []float64 {
	result := make([]float64, len(rewards))
	after := 0.0
	for step := len(rewards) - 1; step >= 0; step-- {
		after = rewards[step] + discount*after
		result[step] = after
	}
	return result
}

// percent writes a probability as a whole number of percent, rounded to the nearest.
func percent(probability float64) int {
	return int(probability*100.0 + 0.5)
}

// twoPlaces rounds a value to two decimal places, for showing.
func twoPlaces(value float64) float64 {
	if value < 0 {
		return -float64(int(-value*100.0+0.5)) / 100.0
	}
	return float64(int(value*100.0+0.5)) / 100.0
}

// bestOf returns the position of the largest value, the first of them if several are equal.
func bestOf(values []float64) int {
	best := 0
	for move := 1; move < len(values); move++ {
		if values[move] > values[best] {
			best = move
		}
	}
	return best
}

// after returns the cell a move leads to: the same cell when a wall or the edge is in the way.
func (a *agent) after(cell, move int) int {
	r := a.world.Row(cell) + rowStep[move]
	c := a.world.Col(cell) + colStep[move]
	if r < 0 || r >= a.world.Rows() || c < 0 || c >= a.world.Cols() || a.world.IsWall(r, c) {
		return cell
	}
	return a.world.Cell(r, c)
}

// runEpisode walks from the start, sampling every move from the policy, until the goal or the step
// limit.
func (a *agent) runEpisode(maxSteps int) episode {
	var walked episode
	world := a.world
	cell := a.start
	world.MarkCell(cell, "active")
	for cell != a.goal && len(walked.moves) < maxSteps {
		move := sample(softmax(a.preference[cell]), a.prng.NextDouble())
		arrived := a.after(cell, move)
		walked.cells = append(walked.cells, cell)
		walked.moves = append(walked.moves, move)
		bonus := 0.0
		if arrived == a.goal {
			bonus = a.goalReward
		}
		walked.rewards = append(walked.rewards, a.stepReward+bonus)
		if arrived != cell {
			world.MarkCell(cell, "idle")
			world.MarkCell(arrived, "active")
		}
		cell = arrived
	}
	if cell == a.goal {
		world.MarkCell(cell, "target")
	} else {
		world.MarkCell(cell, "idle")
	}
	return walked
}

// learnFrom is the REINFORCE update. For every step of the episode, move the preferences of its
// cell along the gradient of log(probability of the move made), scaled by the return that
// followed, less the baseline.
func (a *agent) learnFrom(walked episode) {
	returns := returnsOf(walked.rewards, a.discount)
	subtracted := 0.0
	if a.useBaseline {
		subtracted = a.baseline
	}
	for step := range walked.moves {
		cell := walked.cells[step]
		probabilities := softmax(a.preference[cell])
		signal := returns[step] - subtracted
		for move := 0; move < 4; move++ {
			// d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
			made := 0.0
			if move == walked.moves[step] {
				made = 1.0
			}
			gradient := made - probabilities[move]
			a.preference[cell][move] += a.learningRate * signal * gradient
		}
	}
	for _, value := range returns {
		a.seen++
		a.baseline += (value - a.baseline) / float64(a.seen)
	}
}

// show brings the table of probabilities and the arrows on the grid up to date.
func (a *agent) show() {
	world := a.world
	for cell := 0; cell < world.Size(); cell++ {
		if a.rowOf[cell] == -1 {
			continue
		}
		probabilities := softmax(a.preference[cell])
		for move := 0; move < 4; move++ {
			if percent(probabilities[move]) != a.shown[cell][move] {
				a.shown[cell][move] = percent(probabilities[move])
				a.table.Set(a.rowOf[cell], move, a.shown[cell][move])
			}
		}
		likeliest := bestOf(probabilities)
		if likeliest != a.shownArrow[cell] {
			a.shownArrow[cell] = likeliest
			world.SetText(world.Row(cell), world.Col(cell), arrows[likeliest])
		}
	}
}

// train runs the episodes. The first is shown move by move; after that the table is brought up to
// date after episodes 4, 16, 64 and so on, and the chart gets the average return of every
// chartEvery episodes.
func (a *agent) train(episodes, maxSteps, chartEvery int) {
	t := a.t
	chart := t.Plot("return", []string{"average return"}, "episode", "return per episode")
	a.show()
	nextReport := 1
	total := 0.0
	t.Set("episode", 1)
	for ep := 1; ep <= episodes; ep++ {
		walked := a.runEpisode(maxSteps)
		for _, reward := range walked.rewards {
			total += reward
		}
		if ep == 1 {
			t.Note("The episode ended after " + strconv.Itoa(len(walked.moves)) + " moves. Now every move made is pushed " +
				"up or down by the return that followed it")
		}
		a.learnFrom(walked)
		t.Resume() // if it was paused: what follows is recorded
		if ep%chartEvery == 0 {
			chart.Add("average return", float64(ep), total/float64(chartEvery))
			total = 0.0
		}
		if ep == nextReport || ep == episodes {
			t.Set("episode", ep)
			if a.useBaseline {
				t.Set("baseline", twoPlaces(a.baseline))
			}
			a.show()
			if ep == 1 && episodes > 1 {
				t.Note("Later episodes repeat exactly this. From here on the table is brought up to date " +
					"after episodes 4, 16, 64 and so on")
			}
			nextReport = 4 * nextReport
		}
		if ep < episodes {
			t.Pause() // the next episode runs, but its moves are not recorded
		}
	}
}

// likeliestPath follows the likeliest move from the start until the goal. Returns the cells passed
// through.
func (a *agent) likeliestPath() []int {
	world, t := a.world, a.t
	path := []int{a.start}
	onPath := make([]bool, world.Size())
	cell := a.start
	for cell != a.goal {
		onPath[cell] = true
		world.MarkCell(cell, "path")
		move := bestOf(softmax(a.preference[cell]))
		a.table.Mark(a.rowOf[cell], move, "path")
		cell = a.after(cell, move)
		if onPath[cell] {
			t.Note("The likeliest moves from the start never reach the goal")
			return path
		}
		path = append(path, cell)
	}
	t.Note("The likeliest moves from the start reach the goal in " + strconv.Itoa(len(path)-1) + " steps")
	return path
}

func cellAt(world *algoviz.Grid, position algoviz.JSON) int {
	return world.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Agent")
	t.Legend("target", "Goal")
	t.Legend("path", "Likeliest moves")
	world := t.Grid("world", input.Get("world"))
	a := newAgent(world, cellAt(world, input.Get("start")),
		cellAt(world, input.Get("goal")), input.Get("step_reward").Float(),
		input.Get("goal_reward").Float(), input.Get("discount").Float(),
		input.Get("learning_rate").Float(), input.Get("baseline").Bool(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	a.train(input.Get("episodes").Int(), input.Get("max_steps").Int(), input.Get("chart_every").Int())
	a.likeliestPath()
}
