// Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3.
package constraintsatisfaction

import (
	"strconv"

	"algoviz"
)

// problem: give every region one of the colours so that no two regions that share a border match.
type problem struct {
	t          *algoviz.Tracer
	borders    *algoviz.Graph
	colours    int  // how many colours there are; on screen they are numbered from 1
	mrv        bool // choose the region with the fewest colours left, not the first uncoloured one
	ac3        bool // after each choice run AC-3, not just forward checking
	neighbours [][]int
	colour     []int // the colour given to each region, or -1
	// allowed[region][c]: can the region still take colour c, given the regions coloured so far?
	allowed    [][]bool
	domains    *algoviz.Grid
	backtracks int // how many choices have been undone
}

func newProblem(borders *algoviz.Graph, colours int, mrv, ac3 bool, t *algoviz.Tracer) *problem {
	p := &problem{t: t, borders: borders, colours: colours, mrv: mrv, ac3: ac3}
	regions := borders.Size()
	var names []string
	for region := 0; region < regions; region++ {
		p.neighbours = append(p.neighbours, nil)
		names = append(names, borders.Label(region))
	}
	for _, edge := range borders.Edges() {
		p.neighbours[edge.U] = append(p.neighbours[edge.U], edge.V)
		p.neighbours[edge.V] = append(p.neighbours[edge.V], edge.U)
	}
	p.colour = make([]int, regions)
	for i := range p.colour {
		p.colour[i] = -1
	}
	p.allowed = make([][]bool, regions)
	for i := range p.allowed {
		p.allowed[i] = make([]bool, colours)
		for c := range p.allowed[i] {
			p.allowed[i][c] = true
		}
	}
	var numbers []string
	for c := 0; c < colours; c++ {
		numbers = append(numbers, strconv.Itoa(c+1))
	}
	p.domains = t.Table("domains", names, numbers)
	t.Set("backtracks", 0)
	return p
}

// solve returns the colour of every region, or an empty slice if the map cannot be coloured.
func (p *problem) solve() []int {
	if p.assign() {
		p.t.Note("Every region has a colour, and no border has the same colour on both sides")
		return append([]int(nil), p.colour...)
	}
	p.t.Note("Every choice has been tried: " + strconv.Itoa(p.colours) + " colours are not enough for this map")
	return []int{}
}

// assign colours one more region and then all the others. Returns false if that cannot be done.
func (p *problem) assign() bool {
	region := p.choose()
	if region == -1 {
		return true // every region has its colour
	}
	p.t.Enter("assign", "region", p.borders.Label(region))
	p.borders.MarkNode(region, "active")
	for c := 0; c < p.colours; c++ {
		if !p.allowed[region][c] {
			continue
		}
		p.colour[region] = c
		p.domains.Mark(region, c, "done")
		p.borders.SetValue(region, float64(c+1))
		p.borders.MarkNode(region, "done")
		var removed [][2]int // the (region, colour) pairs this choice rules out
		if p.propagate(region, &removed) && p.assign() {
			p.t.Exit()
			return true
		}
		// Backtrack: give back what the choice ruled out, and rule the choice itself out.
		for k := len(removed) - 1; k >= 0; k-- {
			pair := removed[k]
			p.allowed[pair[0]][pair[1]] = true
			p.domains.Mark(pair[0], pair[1], "idle")
		}
		p.colour[region] = -1
		p.domains.Mark(region, c, "rejected")
		p.borders.ClearValue(region)
		p.borders.MarkNode(region, "active")
		p.backtracks++
		p.t.Set("backtracks", p.backtracks)
	}
	for c := 0; c < p.colours; c++ {
		if p.allowed[region][c] {
			p.domains.Mark(region, c, "idle") // the row is exhausted: wipe it before going back up
		}
	}
	p.borders.MarkNode(region, "idle")
	p.t.Exit()
	return false
}

// choose gives the next region to colour, or -1 if none is left.
func (p *problem) choose() int {
	best := -1
	for region := range p.colour {
		if p.colour[region] != -1 {
			continue
		}
		if best == -1 || (p.mrv && p.count(region) < p.count(best)) {
			best = region
		}
	}
	return best
}

// count says how many colours the region can still take.
func (p *problem) count(region int) int {
	total := 0
	for _, possible := range p.allowed[region] {
		if possible {
			total++
		}
	}
	return total
}

// propagate rules out what the region's new colour makes impossible. False if some region is left with
// no colour.
func (p *problem) propagate(region int, removed *[][2]int) bool {
	if p.ac3 {
		return p.arcConsistency(region, removed)
	}
	return p.forwardCheck(region, removed)
}

// forwardCheck takes the region's colour away from its uncoloured neighbours.
func (p *problem) forwardCheck(region int, removed *[][2]int) bool {
	c := p.colour[region]
	for _, other := range p.neighbours[region] {
		if p.colour[other] != -1 || !p.allowed[other][c] {
			continue
		}
		p.borders.Inspect(region, other)
		if !p.remove(other, c, removed) {
			return false
		}
	}
	return true
}

// arcConsistency is AC-3: keep taking away colours that a neighbour's only remaining colour rules out.
func (p *problem) arcConsistency(region int, removed *[][2]int) bool {
	// An arc (x, y) waits to be checked: does every colour of x leave y something to take?
	var queue [][2]int
	for _, other := range p.neighbours[region] {
		if p.colour[other] == -1 {
			queue = append(queue, [2]int{other, region})
		}
	}
	for len(queue) > 0 {
		arc := queue[0]
		queue = queue[1:]
		x := arc[0]
		y := arc[1]
		c := p.onlyColour(y)
		if c == -1 || !p.allowed[x][c] {
			continue // y has a choice, or x cannot be c anyway: the arc is consistent
		}
		p.borders.Inspect(y, x)
		if !p.remove(x, c, removed) {
			return false
		}
		if p.count(x) == 1 {
			last := p.onlyColour(x) + 1
			p.t.Note(p.borders.Label(x) + " can only take colour " + strconv.Itoa(last) +
				" now: its other neighbours must check again")
		}
		for _, z := range p.neighbours[x] {
			if z != y && p.colour[z] == -1 {
				queue = append(queue, [2]int{z, x}) // x has fewer colours now: its other neighbours must look again
			}
		}
	}
	return true
}

// onlyColour is the one colour the region can have, or -1 if it still has a choice.
func (p *problem) onlyColour(region int) int {
	if p.colour[region] != -1 {
		return p.colour[region]
	}
	if p.count(region) != 1 {
		return -1
	}
	c := 0
	for !p.allowed[region][c] {
		c++
	}
	return c
}

// remove rules colour c out for a region. Returns false if that leaves it with no colour at all.
func (p *problem) remove(region, c int, removed *[][2]int) bool {
	p.allowed[region][c] = false
	p.domains.Mark(region, c, "rejected")
	*removed = append(*removed, [2]int{region, c})
	if p.count(region) > 0 {
		return true
	}
	p.t.Note(p.borders.Label(region) + " has no colour left: this choice cannot be completed")
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	borders := t.Graph("map", input.Get("map"))
	p := newProblem(borders, input.Get("colours").Int(), input.Get("mrv").Bool(), input.Get("ac3").Bool(), t)
	p.solve()
}
