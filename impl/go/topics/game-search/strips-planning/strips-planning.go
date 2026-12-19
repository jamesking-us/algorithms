// STRIPS planning in the blocks world. A state is the set of facts that are true, such as
// on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
// some facts and adds others. A breadth-first search forward from the start state finds a shortest
// sequence of actions after which every goal fact is true.
package stripsplanning

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const goalRow = 0 // rows of the facts table
const stateRow = 1
const trueMark = "✓"

// mask returns a set of facts as the bits of an integer.
func mask(facts ...int) int {
	bits := 0
	for _, f := range facts {
		bits |= 1 << f
	}
	return bits
}

type action struct {
	name   string
	pre    []int
	add    []int
	delete []int
}

func (a action) preMask() int    { return mask(a.pre...) }
func (a action) addMask() int    { return mask(a.add...) }
func (a action) deleteMask() int { return mask(a.delete...) }

// blocksWorld holds the facts and actions of the blocks world for the given blocks, and a hand that
// holds one block.
type blocksWorld struct {
	blocks  []string
	facts   []string
	actions []action
}

func newBlocksWorld(blocks []string) *blocksWorld {
	w := &blocksWorld{blocks: blocks}
	for _, x := range blocks {
		for _, y := range blocks {
			if x != y {
				w.facts = append(w.facts, "on("+x+","+y+")")
			}
		}
	}
	for _, kind := range []string{"ontable", "clear", "holding"} {
		for _, x := range blocks {
			w.facts = append(w.facts, kind+"("+x+")")
		}
	}
	w.facts = append(w.facts, "handempty")
	hand := w.fact("handempty")
	for _, x := range blocks {
		w.actions = append(w.actions, action{"pickup(" + x + ")",
			[]int{w.fact("clear(" + x + ")"), w.fact("ontable(" + x + ")"), hand},
			[]int{w.fact("holding(" + x + ")")},
			[]int{w.fact("ontable(" + x + ")"), w.fact("clear(" + x + ")"), hand}})
	}
	for _, x := range blocks {
		w.actions = append(w.actions, action{"putdown(" + x + ")", []int{w.fact("holding(" + x + ")")},
			[]int{w.fact("ontable(" + x + ")"), w.fact("clear(" + x + ")"), hand},
			[]int{w.fact("holding(" + x + ")")}})
	}
	for _, x := range blocks {
		for _, y := range blocks {
			if x != y {
				w.actions = append(w.actions, action{"stack(" + x + "," + y + ")",
					[]int{w.fact("holding(" + x + ")"), w.fact("clear(" + y + ")")},
					[]int{w.fact("on(" + x + "," + y + ")"), w.fact("clear(" + x + ")"), hand},
					[]int{w.fact("holding(" + x + ")"), w.fact("clear(" + y + ")")}})
			}
		}
	}
	for _, x := range blocks {
		for _, y := range blocks {
			if x != y {
				w.actions = append(w.actions, action{"unstack(" + x + "," + y + ")",
					[]int{w.fact("on(" + x + "," + y + ")"), w.fact("clear(" + x + ")"), hand},
					[]int{w.fact("holding(" + x + ")"), w.fact("clear(" + y + ")")},
					[]int{w.fact("on(" + x + "," + y + ")"), w.fact("clear(" + x + ")"), hand}})
			}
		}
	}
	return w
}

func (w *blocksWorld) fact(name string) int {
	return slices.Index(w.facts, name)
}

// holds reports whether the named fact is true in state.
func (w *blocksWorld) holds(state int, name string) bool {
	return (state>>w.fact(name))&1 != 0
}

// fromTowers returns the state of towers listed bottom to top, with the hand empty.
func (w *blocksWorld) fromTowers(towers algoviz.JSON) int {
	list := []int{w.fact("handempty")}
	for _, tower := range towers.Items() {
		list = append(list, w.fact("ontable("+tower.At(0).Str()+")"))
		for k := 1; k < tower.Len(); k++ {
			list = append(list, w.fact("on("+tower.At(k).Str()+","+tower.At(k-1).Str()+")"))
		}
		list = append(list, w.fact("clear("+tower.At(tower.Len()-1).Str()+")"))
	}
	return mask(list...)
}

// describe writes a state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)".
func (w *blocksWorld) describe(state int) string {
	var towers []string
	for _, x := range w.blocks {
		if !w.holds(state, "ontable("+x+")") {
			continue
		}
		tower := x
		top := x
		for {
			above := ""
			for _, y := range w.blocks {
				if y != top && w.holds(state, "on("+y+","+top+")") {
					above = y
					break
				}
			}
			if above == "" {
				break
			}
			top = above
			tower += top
		}
		towers = append(towers, tower)
	}
	for _, x := range w.blocks {
		if w.holds(state, "holding("+x+")") {
			towers = append(towers, "("+x+")")
		}
	}
	return strings.Join(towers, " ")
}

type step struct {
	state  int
	action action
}

type planner struct {
	world *blocksWorld
	t     *algoviz.Tracer
	table *algoviz.Grid
	tree  *algoviz.Nodes
	shown int // the state the table's state row shows
}

func newPlanner(world *blocksWorld, t *algoviz.Tracer) *planner {
	return &planner{world: world, t: t, table: t.Table("facts", []string{"goal", "state"}, world.facts),
		tree: t.Nodes("search", "tree")}
}

// show makes the state row show state, changing only the facts that differ.
func (p *planner) show(state int) {
	for f := range p.world.facts {
		now := (state >> f) & 1
		before := (p.shown >> f) & 1
		if now == 1 && before == 0 {
			p.table.SetText(stateRow, f, trueMark)
		} else if before == 1 && now == 0 {
			p.table.Clear(stateRow, f)
		}
	}
	p.shown = state
}

// search is a breadth-first search from start to a state containing every fact of goal.
func (p *planner) search(start, goal int) []action {
	world, t := p.world, p.t
	for f := range world.facts {
		if (goal>>f)&1 == 1 {
			p.table.SetText(goalRow, f, trueMark)
		}
	}
	root := p.tree.Create(0, world.describe(start))
	p.tree.Pointer("start", root)
	views := map[int]*algoviz.Node{}
	views[start] = root
	cameFrom := map[int]step{}
	frontier := []int{start}
	root.Mark("frontier")
	expanded := 0
	for len(frontier) > 0 {
		state := frontier[0]
		frontier = frontier[1:]
		view := views[state]
		view.Mark("active")
		p.show(state)
		expanded++
		t.Set("expanded", expanded)
		if state&goal == goal {
			return p.plan(start, state, cameFrom, views)
		}
		for _, a := range world.actions {
			if state&a.preMask() != a.preMask() {
				continue // a precondition is false
			}
			after := state&^a.deleteMask() | a.addMask()
			if _, ok := views[after]; ok {
				continue // reached already, by a plan no longer than this one
			}
			child := p.tree.Create(len(views), world.describe(after))
			view.SetChild(a.name, child)
			child.Mark("frontier")
			views[after] = child
			cameFrom[after] = step{state, a}
			frontier = append(frontier, after)
		}
		view.Mark("visited")
	}
	t.Note("Every reachable state has been expanded and none satisfies the goal: there is no plan")
	return nil
}

// plan follows the search tree back from the goal state, then carries the plan out from the start.
func (p *planner) plan(start, end int, cameFrom map[int]step, views map[int]*algoviz.Node) []action {
	t := p.t
	var actions []action
	state := end
	for state != start {
		views[state].Mark("path")
		s := cameFrom[state]
		actions = append(actions, s.action)
		state = s.state
	}
	views[start].Mark("path")
	slices.Reverse(actions)
	t.Note(p.world.describe(end) + " satisfies the goal: a plan of " + strconv.Itoa(len(actions)) + " actions. Now carry it out")
	p.show(start)
	state = start
	for _, a := range actions {
		t.Set("action", a.name)
		for _, f := range a.pre {
			p.table.Get(stateRow, f) // every precondition holds
		}
		for _, f := range a.delete {
			p.table.Clear(stateRow, f)
		}
		for _, f := range a.add {
			p.table.SetText(stateRow, f, trueMark)
		}
		state = state&^a.deleteMask() | a.addMask()
	}
	p.shown = state
	t.Set("action", nil)
	return actions
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "In the queue")
	t.Legend("visited", "Expanded")
	t.Legend("active", "Expanding")
	t.Legend("path", "Plan")
	blocks := input.Get("blocks").Strs()
	world := newBlocksWorld(blocks)
	names := input.Get("goal").Items()
	goalFacts := make([]int, len(names))
	for k := range goalFacts {
		goalFacts[k] = world.fact(names[k].Str())
	}
	newPlanner(world, t).search(world.fromTowers(input.Get("start")), mask(goalFacts...))
}
