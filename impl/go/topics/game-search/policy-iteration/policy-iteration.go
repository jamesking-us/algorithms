// Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds.
//
// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
// other move earns the step reward and always succeeds. The policy is an arrow out of every cell.
package policyiteration

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

var arrows = []string{"↑", "→", "↓", "←"} // the four moves, in the order a cell's neighbours are listed
var rowStep = []int{-1, 0, 1, 0}
var colStep = []int{0, 1, 0, -1}

// gridWorld holds the open cells of a map as the states of a graph, with an arrow to each open cell next door.
type gridWorld struct {
	rows  int
	cols  int
	row   []int
	col   []int
	state [][]int // the state of each open cell, or -1 for a wall
}

func newGridWorld(cells []string) *gridWorld {
	w := &gridWorld{rows: len(cells), cols: len(cells[0])}
	w.state = make([][]int, w.rows)
	for r := 0; r < w.rows; r++ {
		w.state[r] = make([]int, w.cols)
		for c := 0; c < w.cols; c++ {
			w.state[r][c] = -1
			if cells[r][c] != '#' {
				w.state[r][c] = len(w.row)
				w.row = append(w.row, r)
				w.col = append(w.col, c)
			}
		}
	}
	return w
}

// nextTo is the state one move away, or -1 if a wall or the edge is in the way.
func (w *gridWorld) nextTo(s, move int) int {
	r := w.row[s] + rowStep[move]
	c := w.col[s] + colStep[move]
	if r < 0 || r >= w.rows || c < 0 || c >= w.cols {
		return -1
	}
	return w.state[r][c]
}

func formatReal(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

// drawing places states where the cells are; the exits have no way out.
func (w *gridWorld) drawing(goal, pit int) algoviz.JSON {
	var nodes, edges []string
	for s := range w.row {
		x := (float64(w.col[s]) + 0.5) / float64(w.cols)
		y := (float64(w.row[s]) + 0.5) / float64(w.rows)
		nodes = append(nodes, "{\"label\": \""+strconv.Itoa(w.row[s])+","+strconv.Itoa(w.col[s])+"\", \"x\": "+
			formatReal(x)+", \"y\": "+formatReal(y)+"}")
		if s != goal && s != pit {
			for move := 0; move < 4; move++ {
				if w.nextTo(s, move) != -1 {
					edges = append(edges, "["+strconv.Itoa(s)+", "+strconv.Itoa(w.nextTo(s, move))+"]")
				}
			}
		}
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") +
		"], \"edges\": [" + strings.Join(edges, ", ") + "]}")
}

type policyIteration struct {
	world      *gridWorld
	graph      *algoviz.Graph
	goal       int
	pit        int
	stepReward float64
	discount   float64
	t          *algoviz.Tracer
	values     []float64 // what each state is worth under the current policy, as far as it has been worked out
	policy     []int     // the state each state's arrow leads to; -1 at the exits
}

func newPolicyIteration(world *gridWorld, graph *algoviz.Graph, goal, pit int, stepReward, discount float64, t *algoviz.Tracer) *policyIteration {
	p := &policyIteration{world: world, graph: graph, goal: goal, pit: pit, stepReward: stepReward, discount: discount, t: t}
	p.values = make([]float64, graph.Size())
	p.values[goal] = 1.0
	p.values[pit] = -1.0
	p.policy = make([]int, graph.Size())
	for i := range p.policy {
		p.policy[i] = -1
	}
	return p
}

// chooses says whether the player has a move to choose in this state.
func (p *policyIteration) chooses(s int) bool {
	return s != p.goal && s != p.pit && p.policy[s] != -1
}

// firstPolicy starts every cell with the same move where it can make it, or the next one clockwise that it can.
func (p *policyIteration) firstPolicy(firstMove int) {
	for s := 0; s < p.graph.Size(); s++ {
		if s == p.goal || s == p.pit {
			continue
		}
		for turn := 0; turn < 4; turn++ {
			target := p.world.nextTo(s, (firstMove+turn)%4)
			if target != -1 {
				p.policy[s] = target
				p.graph.MarkEdge(s, target, "tree")
				break
			}
		}
	}
}

// sweep is one pass of the update V(s) = step reward + discount × V(where the arrow leads), in place.
func (p *policyIteration) sweep() float64 {
	largest := 0.0
	for s := 0; s < p.graph.Size(); s++ {
		if !p.chooses(s) {
			continue
		}
		p.graph.MarkNode(s, "active")
		value := p.stepReward + p.discount*p.values[p.policy[s]]
		change := value - p.values[s]
		if change < 0 {
			change = -change
		}
		largest = max(largest, change)
		p.values[s] = value
		p.graph.SetValue(s, value)
		p.graph.MarkNode(s, "idle")
	}
	return largest
}

// evaluate finds what the current policy is worth from every cell by sweeping until the values settle.
//
// With shown the first sweep is recorded state by state; the rest only by their result.
func (p *policyIteration) evaluate(tolerance float64, maxSweeps int, shown bool) int {
	before := slices.Clone(p.values)
	if !shown {
		p.t.Pause()
	}
	sweeps := 0
	for {
		change := p.sweep()
		sweeps++
		if sweeps == 1 && shown {
			p.t.Note("Later sweeps repeat these steps until no value moves by more than the tolerance")
			p.t.Pause()
		}
		if change < tolerance || sweeps == maxSweeps {
			break
		}
	}
	p.t.Resume()
	for s := 0; s < p.graph.Size(); s++ {
		if p.values[s] != before[s] {
			p.graph.SetValue(s, p.values[s]) // what the unrecorded sweeps changed
		}
	}
	return sweeps
}

// improve points every arrow at the neighbour that is worth most, if it is better than where it points now.
func (p *policyIteration) improve() int {
	changed := 0
	for s := 0; s < p.graph.Size(); s++ {
		if !p.chooses(s) {
			continue
		}
		p.graph.MarkNode(s, "active")
		best := p.policy[s]
		bestWorth := p.stepReward + p.discount*p.values[best]
		for target := range p.graph.Neighbors(s) {
			worth := p.stepReward + p.discount*p.values[target]
			if worth > bestWorth { // only a strictly better move replaces the current one
				best = target
				bestWorth = worth
			}
		}
		if best != p.policy[s] {
			p.graph.MarkEdge(s, p.policy[s], "idle")
			p.graph.MarkEdge(s, best, "tree")
			p.policy[s] = best
			changed++
		}
		p.graph.MarkNode(s, "idle")
	}
	return changed
}

// solve alternates evaluation and improvement until no arrow changes. Returns the number of rounds.
func (p *policyIteration) solve(firstMove int, tolerance float64, maxSweeps int) int {
	p.firstPolicy(firstMove)
	rounds := 0
	for {
		rounds++
		p.t.Set("round", rounds)
		sweeps := p.evaluate(tolerance, maxSweeps, rounds == 1)
		if sweeps == maxSweeps {
			p.t.Note("The values of this policy stopped at the limit of " + strconv.Itoa(maxSweeps) + " sweeps, still changing")
		} else {
			p.t.Note("The values of this policy settled after " + strconv.Itoa(sweeps) + " sweeps. Now improve it")
		}
		changed := p.improve()
		if changed == 0 {
			p.t.Note("No arrow changed: the policy is optimal after " + strconv.Itoa(rounds) + " rounds")
			return rounds
		}
		if changed == 1 {
			p.t.Note("1 arrow changed; work out what the new policy is worth")
		} else {
			p.t.Note(strconv.Itoa(changed) + " arrows changed; work out what the new policy is worth")
		}
	}
}

// follow follows the arrows from the start until the game ends or a state comes round again.
func (p *policyIteration) follow(start int) []int {
	path := []int{start}
	seen := make([]bool, p.graph.Size())
	s := start
	p.graph.MarkNode(s, "path")
	for p.chooses(s) && !seen[s] {
		seen[s] = true
		p.graph.MarkEdge(s, p.policy[s], "path")
		s = p.policy[s]
		p.graph.MarkNode(s, "path")
		path = append(path, s)
	}
	switch s {
	case p.goal:
		p.t.Note("From the start the policy reaches the goal in " + strconv.Itoa(len(path)-1) + " steps")
	case p.pit:
		p.t.Note("From the start the policy walks into the pit after " + strconv.Itoa(len(path)-1) +
			" steps: every other way costs more")
	default:
		p.t.Note("From the start the policy goes round in a circle: nothing makes an exit worth reaching")
	}
	return path
}

func stateAt(world *gridWorld, position algoviz.JSON) int {
	return world.state[position.At(0).Int()][position.At(1).Int()]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("tree", "Policy")
	cells := input.Get("world").Get("cells").Strs()
	world := newGridWorld(cells)
	start := stateAt(world, input.Get("start"))
	goal := stateAt(world, input.Get("goal"))
	pit := stateAt(world, input.Get("pit"))
	graph := t.Graph("world", world.drawing(goal, pit))
	graph.SetValue(goal, 1.0)
	graph.MarkNode(goal, "target")
	graph.SetValue(pit, -1.0)
	graph.MarkNode(pit, "rejected")
	solver := newPolicyIteration(world, graph, goal, pit, input.Get("step_reward").Float(),
		input.Get("discount").Float(), t)
	solver.solve(slices.Index(arrows, input.Get("first_move").Str()), input.Get("tolerance").Float(),
		input.Get("max_sweeps").Int())
	solver.follow(start)
}
