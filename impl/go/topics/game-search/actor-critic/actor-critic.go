// One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
// together. After every single move the critic compares what it expected with the reward received plus what
// it expects from the next state; that difference, the temporal-difference error, corrects the critic and
// tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
// episode and uses the whole return, is included for comparison.
package actorcritic

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

var arrows = [4]string{"↑", "→", "↓", "←"} // the four moves, in the order of the preferences
var rowStep = [4]int{-1, 0, 1, 0}
var colStep = [4]int{0, 1, 0, -1}

// agent is an agent in a grid world. Every move earns the step reward (a cost, when it is negative)
// and reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where
// it is.
//
// The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
// The critic is a table with one number per cell: the return it expects from there on.
type agent struct {
	world      *algoviz.Grid
	start      int
	goal       int
	stepReward float64
	discount   float64
	actorRate  float64
	criticRate float64
	prng       *algoviz.Prng
	preference [][]float64
	value      []float64 // the critic; the goal's entry stays 0
}

func newAgent(world *algoviz.Grid, start, goal int, stepReward, discount, actorRate, criticRate float64,
	prng *algoviz.Prng) *agent {
	a := &agent{world: world, start: start, goal: goal, stepReward: stepReward, discount: discount,
		actorRate: actorRate, criticRate: criticRate, prng: prng}
	a.preference = make([][]float64, world.Size())
	for cell := range a.preference {
		a.preference[cell] = make([]float64, 4)
	}
	a.value = make([]float64, world.Size())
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
	for move := range weights {
		weights[move] = fmath.Exp(preferences[move] - top)
		total += weights[move]
	}
	for move := range weights {
		weights[move] = weights[move] / total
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

// twoPlaces rounds a value to two decimal places, for showing.
func twoPlaces(value float64) float64 {
	if value < 0 {
		return -float64(int(-value*100.0+0.5)) / 100.0
	}
	return float64(int(value*100.0+0.5)) / 100.0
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

// reinforce moves the preferences of a cell along the gradient of log(probability of the move
// made), scaled by a signal that says how good the move turned out to be.
func (a *agent) reinforce(cell, move int, signal float64) {
	probabilities := softmax(a.preference[cell])
	for other := 0; other < 4; other++ {
		// d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
		made := 0.0
		if other == move {
			made = 1.0
		}
		gradient := made - probabilities[other]
		a.preference[cell][other] += a.actorRate * signal * gradient
	}
}

// actorCriticEpisode is one episode in which both tables are updated after every move. Returns the
// episode's return.
func (a *agent) actorCriticEpisode(maxSteps int, watcher *display) float64 {
	cell := a.start
	total := 0.0
	steps := 0
	for cell != a.goal && steps < maxSteps {
		move := sample(softmax(a.preference[cell]), a.prng.NextDouble())
		arrived := a.after(cell, move)
		// The temporal-difference error: the reward plus what the critic expects next, less what it expected.
		tdError := a.stepReward + a.discount*a.value[arrived] - a.value[cell]
		a.value[cell] += a.criticRate * tdError
		a.reinforce(cell, move, tdError)
		total += a.stepReward
		steps++
		if watcher != nil {
			watcher.moved(cell, arrived, tdError)
		}
		cell = arrived
	}
	return total
}

// reinforceEpisode is one episode of REINFORCE: walk to the end first, then update every move made
// by the return that followed it. Returns the episode's return.
func (a *agent) reinforceEpisode(maxSteps int, watcher *display) float64 {
	var cells, moves []int
	cell := a.start
	for cell != a.goal && len(moves) < maxSteps {
		move := sample(softmax(a.preference[cell]), a.prng.NextDouble())
		arrived := a.after(cell, move)
		cells = append(cells, cell)
		moves = append(moves, move)
		if watcher != nil {
			watcher.moved(cell, arrived, 0.0)
		}
		cell = arrived
	}
	after := 0.0
	returns := make([]float64, len(moves))
	for step := len(moves) - 1; step >= 0; step-- {
		after = a.stepReward + a.discount*after
		returns[step] = after
	}
	for step := range moves {
		a.reinforce(cells[step], moves[step], returns[step])
	}
	return a.stepReward * float64(len(moves))
}

// display holds the pictures of one agent: its likeliest move in every cell and, for actor-critic,
// the critic's values.
type display struct {
	agent  *agent
	world  *algoviz.Grid
	critic *algoviz.Grid // nil when the method shown has no critic
	t      *algoviz.Tracer
	arrow  []int
	at     int // where the agent is in the episode that is shown in full
}

func newDisplay(a *agent, world, critic *algoviz.Grid, t *algoviz.Tracer) *display {
	d := &display{agent: a, world: world, critic: critic, t: t, at: a.start}
	d.arrow = make([]int, world.Size())
	for i := range d.arrow {
		d.arrow[i] = -1
	}
	return d
}

// moved shows one move of the episode that is shown in full: where the agent went and, for
// actor-critic, the error the critic found and the value it corrected.
func (d *display) moved(cell, arrived int, tdError float64) {
	if d.critic != nil {
		d.t.Set("TD error", twoPlaces(tdError))
		d.critic.SetReal(d.world.Row(cell), d.world.Col(cell), twoPlaces(d.agent.value[cell]))
	}
	if arrived != cell {
		d.world.MarkCell(cell, "idle")
		if arrived == d.agent.goal {
			d.world.MarkCell(arrived, "target")
		} else {
			d.world.MarkCell(arrived, "active")
		}
		d.at = arrived
	}
}

// clearWalk takes the agent off the grid when the episode shown in full is over.
func (d *display) clearWalk() {
	if d.at != d.agent.goal {
		d.world.MarkCell(d.at, "idle")
	}
	if d.critic != nil {
		d.t.Set("TD error", nil)
	}
}

func (d *display) show() {
	world := d.world
	for cell := 0; cell < world.Size(); cell++ {
		r := world.Row(cell)
		c := world.Col(cell)
		if world.IsWall(r, c) || cell == d.agent.goal {
			continue
		}
		likeliest := bestOf(softmax(d.agent.preference[cell]))
		if likeliest != d.arrow[cell] {
			d.arrow[cell] = likeliest
			world.SetText(r, c, arrows[likeliest])
		}
		if d.critic != nil {
			d.critic.SetReal(r, c, twoPlaces(d.agent.value[cell]))
		}
	}
}

// train runs the episodes and charts the average return of every chartEvery of them. With a
// display, the first episode is shown move by move and the tables after episodes 4, 16, 64 and so
// on. Returns the charted averages.
func train(a *agent, method string, episodes, maxSteps, chartEvery int, chart *algoviz.Plot, disp *display,
	t *algoviz.Tracer) []float64 {
	var averages []float64
	total := 0.0
	nextReport := 1
	if disp != nil {
		disp.show()
		t.Set("episode", 1)
	}
	for episode := 1; episode <= episodes; episode++ {
		var watcher *display
		if episode == 1 {
			watcher = disp
		}
		if watcher != nil {
			disp.world.MarkCell(a.start, "active")
		}
		if method == "actor-critic" {
			total += a.actorCriticEpisode(maxSteps, watcher)
		} else {
			total += a.reinforceEpisode(maxSteps, watcher)
		}
		if episode%chartEvery == 0 {
			average := total / float64(chartEvery)
			averages = append(averages, average)
			chart.Add(method, float64(episode), average)
			total = 0.0
		}
		if disp != nil && (episode == nextReport || episode == episodes) {
			t.Set("episode", episode)
			disp.show()
			if episode == 1 {
				disp.clearWalk()
			}
			if episode == 1 && episodes > 1 {
				t.Note("Later episodes repeat exactly this. From here on the tables are brought up to date " +
					"after episodes 4, 16, 64 and so on")
			}
			nextReport = 4 * nextReport
		}
	}
	return averages
}

// likeliestPath follows the likeliest move from the start. Returns the number of steps to the
// goal, or -1 if the moves go round in a circle.
func likeliestPath(a *agent, world *algoviz.Grid, t *algoviz.Tracer) int {
	onPath := make([]bool, world.Size())
	cell := a.start
	steps := 0
	for cell != a.goal {
		onPath[cell] = true
		world.MarkCell(cell, "path")
		cell = a.after(cell, bestOf(softmax(a.preference[cell])))
		if onPath[cell] {
			t.Note("The likeliest moves from the start never reach the goal")
			return -1
		}
		steps++
	}
	t.Note("The likeliest moves from the start reach the goal in " + strconv.Itoa(steps) + " steps")
	return steps
}

func cellAt(world *algoviz.Grid, position algoviz.JSON) int {
	return world.Cell(position.At(0).Int(), position.At(1).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Agent")
	t.Legend("target", "Goal")
	t.Legend("path", "Likeliest moves")
	methods := input.Get("methods").Strs()
	world := t.Grid("policy", input.Get("world"))
	start := cellAt(world, input.Get("start"))
	goal := cellAt(world, input.Get("goal"))
	world.MarkCell(goal, "target")
	var critic *algoviz.Grid
	if methods[len(methods)-1] == "actor-critic" {
		critic = t.Grid("critic", input.Get("world"))
		critic.MarkCell(goal, "target")
	}
	chart := t.Plot("return", methods, "episode", "return per episode")
	for k := range methods {
		// Every method starts from the same seed. Only the last one listed is shown in the grids.
		a := newAgent(world, start, goal, input.Get("step_reward").Float(),
			input.Get("discount").Float(), input.Get("actor_rate").Float(),
			input.Get("critic_rate").Float(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
		last := k == len(methods)-1
		var disp *display
		if last {
			disp = newDisplay(a, world, critic, t)
		}
		train(a, methods[k], input.Get("episodes").Int(), input.Get("max_steps").Int(),
			input.Get("chart_every").Int(), chart, disp, t)
		if last {
			likeliestPath(a, world, t)
		}
	}
}
