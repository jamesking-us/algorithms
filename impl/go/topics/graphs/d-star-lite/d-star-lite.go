// D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed.
package dstarlite

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	infinity = 1_000_000 // the cost of a cell with no route to the goal; shown as an empty cell
	scale    = 100       // a key [k1, k2] goes into the queue as the one number k1 * scale + k2 (every k2 here is below 100)
)

// plus is a + b, where anything plus infinity is infinity.
func plus(a, b int) int {
	if a >= infinity || b >= infinity {
		return infinity
	}
	return a + b
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// planner: g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.
//
// A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the goal towards
// the robot, so a cost is the length of the best route from the cell to the goal.
type planner struct {
	grid          *algoviz.Grid // shows g; the search and the robot are drawn here
	rhsGrid       *algoviz.Grid // shows rhs
	t             *algoviz.Tracer
	start         int // where the robot is
	goal          int
	blocked       []bool // walls that appeared after the map was drawn
	g             []int
	rhs           []int
	queued        []bool
	queuedKey     []int
	open          *algoviz.PriorityQueue[int]
	km            int // how far the robot has moved since the first search: keeps old keys comparable
	expanded      int
	expandedState string   // the colour of a cell expanded by this search
	shown         []string // each cell's search colour, under the robot's plan
	walked        []bool
}

func newPlanner(grid, rhsGrid *algoviz.Grid, t *algoviz.Tracer, start, goal int, blocked []bool) *planner {
	p := &planner{grid: grid, rhsGrid: rhsGrid, t: t, start: start, goal: goal, blocked: blocked, expandedState: "visited"}
	size := grid.Size()
	p.g = make([]int, size)
	p.rhs = make([]int, size)
	p.shown = make([]string, size)
	for i := 0; i < size; i++ {
		p.g[i] = infinity
		p.rhs[i] = infinity
		p.shown[i] = "idle"
	}
	p.queued = make([]bool, size)
	p.queuedKey = make([]int, size)
	p.open = t.PriorityQueue("open", "g")
	p.walked = make([]bool, size)
	p.setRhs(goal, 0)
	p.updateVertex(goal)
	return p
}

// -- costs ------------------------------------------------------------------------------

// h is the Manhattan distance: never more than the true number of steps.
func (p *planner) h(a, b int) int {
	return abs(p.grid.Row(a)-p.grid.Row(b)) + abs(p.grid.Col(a)-p.grid.Col(b))
}

// cost of a step between neighbouring cells: 1, or infinity into or out of a new wall.
func (p *planner) cost(a, b int) int {
	if p.blocked[a] || p.blocked[b] {
		return infinity
	}
	return 1
}

// key is the queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number.
func (p *planner) key(s int) int {
	m := min(p.g[s], p.rhs[s])
	return (m+p.h(p.start, s)+p.km)*scale + m
}

// bestRhs is rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g.
func (p *planner) bestRhs(s int) int {
	n := p.nextStep(s)
	if n == -1 {
		return infinity
	}
	return plus(p.cost(s, n), p.g[n])
}

// -- what is shown ----------------------------------------------------------------------

func (p *planner) setG(s, value int) {
	p.g[s] = value
	if value == infinity {
		p.grid.Clear(p.grid.Row(s), p.grid.Col(s))
	} else {
		p.grid.SetCell(s, value)
	}
}

func (p *planner) setRhs(s, value int) {
	p.rhs[s] = value
	if value == infinity {
		p.rhsGrid.Clear(p.rhsGrid.Row(s), p.rhsGrid.Col(s))
	} else {
		p.rhsGrid.SetCell(s, value)
	}
}

// paint colours a cell by what the search did to it, unless the robot, the goal or a new wall is there.
func (p *planner) paint(s int, state string) {
	p.shown[s] = state
	if s != p.start && s != p.goal && !p.walked[s] && !p.blocked[s] {
		p.grid.MarkCell(s, state)
	}
}

// -- the algorithm ----------------------------------------------------------------------

// updateVertex puts u in the queue if it is inconsistent, with its current key; forgets it if it is not.
func (p *planner) updateVertex(u int) {
	if p.g[u] != p.rhs[u] {
		k := p.key(u)
		if !p.queued[u] || p.queuedKey[u] != k {
			p.queued[u] = true
			p.queuedKey[u] = k
			p.open.Push(u, float64(k))
			p.paint(u, "frontier")
		}
	} else if p.queued[u] {
		p.queued[u] = false // its entry stays in the queue, out of date, and is dropped when it comes up
	}
}

// computeShortestPath expands inconsistent cells in key order until the robot's cell is consistent
// and no key is smaller.
func (p *planner) computeShortestPath() {
	p.expanded = 0
	for !p.open.Empty() && (p.open.MinPriority() < float64(p.key(p.start)) || p.rhs[p.start] > p.g[p.start]) {
		kOld := p.open.MinPriority()
		u := p.open.Pop()
		if !p.queued[u] || float64(p.queuedKey[u]) != kOld {
			continue // an out-of-date entry
		}
		kNew := p.key(u)
		if kOld < float64(kNew) {
			p.queuedKey[u] = kNew // the robot has moved since u was queued: queue it again, later
			p.open.Push(u, float64(kNew))
		} else if p.g[u] > p.rhs[u] {
			// Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
			p.queued[u] = false
			p.setG(u, p.rhs[u])
			p.expanded++
			p.paint(u, p.expandedState)
			for s := range p.grid.Neighbors(u) {
				candidate := plus(p.cost(s, u), p.g[u])
				if s != p.goal && candidate < p.rhs[s] {
					p.setRhs(s, candidate)
				}
				p.updateVertex(s)
			}
		} else {
			// Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
			gOld := p.g[u]
			p.setG(u, infinity)
			p.expanded++
			p.paint(u, p.expandedState)
			for s := range p.grid.Neighbors(u) {
				if s != p.goal && p.rhs[s] == plus(p.cost(s, u), gOld) {
					p.setRhs(s, p.bestRhs(s))
				}
				p.updateVertex(s)
			}
			p.updateVertex(u)
		}
	}
	p.t.Set("expanded", p.expanded)
}

// addWall: a wall appears at b, and every step into or out of b now costs infinity. Fix the rhs of
// the cells this touches.
func (p *planner) addWall(b int) {
	gB := p.g[b]
	p.blocked[b] = true
	p.grid.MarkCell(b, "rejected")
	p.rhsGrid.MarkCell(b, "rejected")
	for s := range p.grid.Neighbors(b) {
		before := 1 // what the step from s into b cost until now
		if p.blocked[s] {
			before = infinity
		}
		if s != p.goal && p.rhs[s] == plus(before, gB) {
			p.setRhs(s, p.bestRhs(s)) // s's best step was into b
		}
		p.updateVertex(s)
	}
	if p.rhs[b] != infinity {
		p.setRhs(b, infinity) // no step out of b is possible any more
	}
	p.updateVertex(b)
}

// nextStep is the neighbour with the cheapest step plus cost to the goal, or -1 if every one is
// infinite. Untraced.
func (p *planner) nextStep(s int) int {
	grid := p.grid
	r, c := grid.Row(s), grid.Col(s)
	best, bestCost := -1, infinity
	around := [][2]int{{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}}
	for _, cell := range around {
		nr, nc := cell[0], cell[1]
		if nr >= 0 && nr < grid.Rows() && nc >= 0 && nc < grid.Cols() && !grid.IsWall(nr, nc) {
			n := grid.Cell(nr, nc)
			through := plus(p.cost(s, n), p.g[n])
			if through < bestCost {
				best = n
				bestCost = through
			}
		}
	}
	return best
}

// plan is the cells from the robot to the goal, always taking the next step.
func (p *planner) plan() []int {
	cells := []int{p.start}
	for cells[len(cells)-1] != p.goal {
		cells = append(cells, p.nextStep(cells[len(cells)-1]))
	}
	return cells
}

// showPlan draws the robot's plan, or with state nil puts back the search colours under it.
func (p *planner) showPlan(cells []int, state any) {
	for _, s := range cells {
		if s != p.start && s != p.goal && !p.walked[s] {
			if state != nil {
				p.grid.MarkCell(s, state.(string))
			} else {
				p.grid.MarkCell(s, p.shown[s])
			}
		}
	}
}

// fromScratch is how many cells a new search on the changed map would expand. Run without recording.
func fromScratch(grid, rhsGrid *algoviz.Grid, t *algoviz.Tracer, start, goal int, blocked []bool) int {
	t.Pause()
	p := newPlanner(grid, rhsGrid, t, start, goal, slices.Clone(blocked))
	p.computeShortestPath()
	t.Resume()
	return p.expanded
}

// dStarLite moves a robot from start to goal, replanning when new walls appear. Returns the cells
// it walked through.
//
// changes lists, for a number of moves (afters), the cells that become walls once the robot has
// made that many.
func dStarLite(grid, rhsGrid *algoviz.Grid, t *algoviz.Tracer, start, goal int, afters []int, changes [][]int) []int {
	p := newPlanner(grid, rhsGrid, t, start, goal, make([]bool, grid.Size()))
	grid.MarkCell(goal, "target")
	rhsGrid.MarkCell(goal, "target")
	grid.MarkCell(start, "pivot")
	p.computeShortestPath()
	var planned []int
	if p.rhs[start] != infinity {
		planned = p.plan()
	}
	p.showPlan(planned, "path")
	walked := []int{start}
	last := start
	moves := 0
	for p.start != goal {
		if p.rhs[p.start] == infinity {
			t.Note("rhs of the robot's cell is infinite: no route to the goal is left")
			break
		}
		step := p.nextStep(p.start)
		p.walked[p.start] = true
		grid.MarkCell(p.start, "done")
		p.start = step
		grid.MarkCell(step, "pivot")
		walked = append(walked, step)
		moves++
		t.Set("moves", moves)
		var newWalls []int
		for k := range changes {
			if afters[k] == moves {
				newWalls = append(newWalls, changes[k]...)
			}
		}
		if len(newWalls) == 0 || step == goal {
			continue
		}
		t.Note("The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again")
		p.showPlan(planned, nil)
		p.km += p.h(last, p.start)
		last = p.start
		t.Set("km", p.km)
		for _, b := range newWalls {
			if b != p.start && b != goal && !p.blocked[b] && !grid.IsWall(grid.Row(b), grid.Col(b)) {
				p.addWall(b)
			}
		}
		p.expandedState = "tree"
		p.computeShortestPath()
		fresh := fromScratch(grid, rhsGrid, t, p.start, goal, p.blocked)
		t.Note("Cells expanded to repair the plan: " + strconv.Itoa(p.expanded) + ". A new search from scratch would expand " + strconv.Itoa(fresh))
		planned = nil
		if p.rhs[p.start] != infinity {
			planned = p.plan()
		}
		p.showPlan(planned, "path")
	}
	return walked
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Robot")
	t.Legend("done", "Walked")
	t.Legend("rejected", "New wall")
	t.Legend("visited", "Expanded")
	t.Legend("tree", "Repaired")
	grid := t.Grid("g", input.Get("grid"))
	rhsGrid := t.Grid("rhs", input.Get("grid"))
	var afters []int
	var changes [][]int
	for _, change := range input.Get("changes").Items() {
		afters = append(afters, change.Get("after").Int())
		var cells []int
		for _, wall := range change.Get("walls").Items() {
			cells = append(cells, grid.Cell(wall.At(0).Int(), wall.At(1).Int()))
		}
		changes = append(changes, cells)
	}
	start := input.Get("start")
	goal := input.Get("goal")
	dStarLite(grid, rhsGrid, t, grid.Cell(start.At(0).Int(), start.At(1).Int()),
		grid.Cell(goal.At(0).Int(), goal.At(1).Int()), afters, changes)
}
