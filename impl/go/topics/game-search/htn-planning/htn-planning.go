// Hierarchical task network planning in a small travel domain. The planner is given a task, not a
// goal: travel(home, office). A compound task is decomposed by the first of its methods whose
// precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
// is applied to the state when its preconditions hold. If a later task cannot be done, the planner
// backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
// search over the same primitive actions, with no methods to guide it, looks for any sequence that
// reaches the destination.
package htnplanning

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	atCol     = 0 // the columns of the state table
	cashCol   = 1
	ticketCol = 2
)

var methods = []string{"by taxi", "on foot", "by train"} // tried in this order

// task is travel, walk, taxi or train between two places, or buy a ticket at a station (b unused).
type task struct {
	kind string
	a    int
	b    int
}

// state is where the traveller is, their cash, and whether they hold a ticket.
type state struct {
	at     int
	cash   int
	ticket bool
}

// pending is a task on the agenda with its entry in the decomposition tree.
type pending struct {
	task  task
	entry *entry
}

type domain struct {
	places      []string
	stations    []int
	distance    [][]int
	walkLimit   int
	taxiBase    int
	ticketPrice int
}

func newDomain(places, stations []string, distance [][]int, walkLimit, taxiBase, ticketPrice int) *domain {
	d := &domain{places: places, distance: distance, walkLimit: walkLimit, taxiBase: taxiBase, ticketPrice: ticketPrice}
	for _, s := range stations {
		d.stations = append(d.stations, slices.Index(places, s))
	}
	return d
}

func (d *domain) fare(a, b int) int {
	return d.taxiBase + d.distance[a][b]
}

func (d *domain) nearestStation(place int) int {
	best := d.stations[0]
	for _, s := range d.stations {
		if d.distance[place][s] < d.distance[place][best] {
			best = s
		}
	}
	return best
}

// apply returns the state after a primitive action, and false if a precondition is false.
func (d *domain) apply(action task, s state) (state, bool) {
	switch action.kind {
	case "walk":
		if s.at != action.a || d.distance[action.a][action.b] > d.walkLimit {
			return state{}, false
		}
		return state{action.b, s.cash, s.ticket}, true
	case "taxi":
		if s.at != action.a || s.cash < d.fare(action.a, action.b) {
			return state{}, false
		}
		return state{action.b, s.cash - d.fare(action.a, action.b), s.ticket}, true
	case "buy":
		if s.at != action.a || s.ticket || s.cash < d.ticketPrice {
			return state{}, false
		}
		return state{s.at, s.cash - d.ticketPrice, true}, true
	default: // train
		if s.at != action.a || !s.ticket || !slices.Contains(d.stations, action.a) ||
			!slices.Contains(d.stations, action.b) {
			return state{}, false
		}
		return state{action.b, s.cash, false}, true
	}
}

func (d *domain) name(tk task) string {
	if tk.kind == "buy" {
		return "buy(" + d.places[tk.a] + ")"
	}
	return tk.kind + "(" + d.places[tk.a] + "," + d.places[tk.b] + ")"
}

// method returns the subtasks method m gives travel(x, y), or nil if its precondition is false.
func (d *domain) method(m int, tk task, s state) []task {
	x, y := tk.a, tk.b
	if m == 0 { // by taxi, if the fare can be paid
		if s.cash >= d.fare(x, y) {
			return []task{{"taxi", x, y}}
		}
		return nil
	}
	if m == 1 { // on foot, if it is close enough
		if d.distance[x][y] <= d.walkLimit {
			return []task{{"walk", x, y}}
		}
		return nil
	}
	sx, sy := d.nearestStation(x), d.nearestStation(y) // by train, between different stations
	if sx == sy {
		return nil
	}
	var subtasks []task
	if x != sx {
		subtasks = append(subtasks, task{"travel", x, sx})
	}
	subtasks = append(subtasks, task{"buy", sx, -1})
	subtasks = append(subtasks, task{"train", sx, sy})
	if sy != y {
		subtasks = append(subtasks, task{"travel", sy, y})
	}
	return subtasks
}

// entry is a task in the decomposition tree: its node on screen and the entries built below it.
type entry struct {
	node     *algoviz.Node
	children []*entry
}

type planner struct {
	domain         *domain
	t              *algoviz.Tracer
	tree           *algoviz.Nodes
	stateTable     *algoviz.Grid
	plan           *algoviz.Stack[string]
	shown          state
	hasShown       bool
	decompositions int
	root           *entry
}

func newPlanner(d *domain, t *algoviz.Tracer) *planner {
	return &planner{domain: d, t: t, tree: t.Nodes("decomposition", "tree"),
		stateTable: t.Table("state", []string{"now"}, []string{"at", "cash", "ticket"}),
		plan:       t.SymbolStack("plan")}
}

// show makes the state table show the state, changing only the cells that differ.
func (p *planner) show(s state) {
	if !p.hasShown || p.shown.at != s.at {
		p.stateTable.SetText(0, atCol, p.domain.places[s.at])
	}
	if !p.hasShown || p.shown.cash != s.cash {
		p.stateTable.Set(0, cashCol, s.cash)
	}
	if !p.hasShown || p.shown.ticket != s.ticket {
		if s.ticket {
			p.stateTable.SetText(0, ticketCol, "yes")
		} else {
			p.stateTable.SetText(0, ticketCol, "no")
		}
	}
	p.shown = s
	p.hasShown = true
}

func (p *planner) count() {
	p.decompositions++
	p.t.Set("tasks expanded", p.decompositions)
}

// reject marks an entry and everything below it as abandoned.
func (p *planner) reject(e *entry) {
	e.node.Mark("rejected")
	for _, child := range e.children {
		p.reject(child)
	}
}

// discard removes what an earlier, abandoned attempt built below a task that is tried again.
func (p *planner) discard(e *entry) {
	for _, child := range e.children {
		p.discard(child)
		p.tree.Free(child.node)
	}
	e.children = nil
}

func (p *planner) add(parent *entry, field string, value int, label string) *entry {
	child := &entry{node: p.tree.Create(value, label)}
	parent.node.SetChild(field, child.node)
	parent.children = append(parent.children, child)
	return child
}

// seek plans the tasks on the agenda in order, from the state. Returns the actions, and false if
// there is no plan.
func (p *planner) seek(s state, agenda []pending) ([]task, bool) {
	d, t := p.domain, p.t
	if len(agenda) == 0 {
		return []task{}, true
	}
	tk := agenda[0].task
	e := agenda[0].entry
	rest := agenda[1:]
	node := e.node
	p.show(s)
	p.count()
	if tk.kind != "travel" {
		node.Mark("active")
		after, ok := d.apply(tk, s)
		if !ok {
			node.Mark("rejected")
			t.Note(d.name(tk) + " cannot be done: a precondition is false")
			return nil, false
		}
		p.plan.Push(d.name(tk))
		node.Mark("done")
		found, ok := p.seek(after, rest)
		if !ok {
			p.plan.Pop()
			p.show(s)
			return nil, false
		}
		return append([]task{tk}, found...), true
	}
	p.discard(e)
	node.Mark("active")
	for m := range methods {
		subtasks := d.method(m, tk, s)
		method := p.add(e, "m"+strconv.Itoa(m+1), m+1, methods[m])
		if subtasks == nil {
			method.node.Mark("rejected")
			continue
		}
		method.node.Mark("frontier")
		var children []pending
		for k := range subtasks {
			children = append(children, pending{subtasks[k], p.add(method, "s"+strconv.Itoa(k+1), k+1, d.name(subtasks[k]))})
		}
		children = append(children, rest...)
		found, ok := p.seek(s, children)
		if ok {
			method.node.Mark("done")
			node.Mark("done")
			return found, true
		}
		p.reject(method)
		p.show(s)
		t.Note(d.name(tk) + " " + methods[m] + " leads to a dead end: back up and try the next method")
	}
	node.Mark("rejected")
	if e != p.root {
		t.Note("No method of " + d.name(tk) + " works from here: it fails, and so does the choice above it")
	}
	return nil, false
}

// flatSearch is a breadth-first search over the primitive actions alone. Returns the number of
// states expanded and the length of the shortest plan (-1 if there is none).
func flatSearch(d *domain, start state, goal int) (int, int) {
	n := len(d.places)
	var actions []task
	for a := 0; a < n; a++ {
		for b := 0; b < n; b++ {
			if a != b {
				actions = append(actions, task{"walk", a, b})
				actions = append(actions, task{"taxi", a, b})
			}
		}
	}
	for _, s := range d.stations {
		actions = append(actions, task{"buy", s, -1})
		for _, s2 := range d.stations {
			if s != s2 {
				actions = append(actions, task{"train", s, s2})
			}
		}
	}
	depth := map[state]int{start: 0}
	frontier := []state{start}
	expanded := 0
	for len(frontier) > 0 {
		s := frontier[0]
		frontier = frontier[1:]
		expanded++
		if s.at == goal {
			return expanded, depth[s]
		}
		for _, action := range actions {
			after, ok := d.apply(action, s)
			if _, seen := depth[after]; ok && !seen {
				depth[after] = depth[s] + 1
				frontier = append(frontier, after)
			}
		}
	}
	return expanded, -1
}

// htnPlan plans travel(start, goal) with the methods, then compares with a flat search.
func htnPlan(d *domain, start, goal, cash int, t *algoviz.Tracer) []task {
	p := newPlanner(d, t)
	tk := task{"travel", start, goal}
	root := &entry{node: p.tree.Create(0, d.name(tk))}
	p.root = root
	s := state{start, cash, false}
	found, ok := p.seek(s, []pending{{tk, root}})
	if !ok {
		t.Note("Every method has been tried: there is no way to do " + d.name(tk) + " with " + strconv.Itoa(cash) + " in cash")
	} else {
		t.Note("A plan of " + strconv.Itoa(len(found)) + " actions, found by expanding " + strconv.Itoa(p.decompositions) + " tasks")
	}
	expanded, length := flatSearch(d, s, goal)
	t.Set("flat search expanded", expanded)
	if length < 0 {
		t.Note("A breadth-first search over the primitive actions expands all " + strconv.Itoa(expanded) +
			" reachable states and also finds no plan")
	} else {
		t.Note("A breadth-first search over the primitive actions, with no methods, expands " + strconv.Itoa(expanded) +
			" states to find a plan of " + strconv.Itoa(length) + " actions")
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Expanding")
	t.Legend("frontier", "Method chosen")
	t.Legend("done", "Done")
	t.Legend("rejected", "Failed")
	places := input.Get("places").Strs()
	stations := input.Get("stations").Strs()
	var distance [][]int
	for _, row := range input.Get("distance").Items() {
		distance = append(distance, row.Ints())
	}
	d := newDomain(places, stations, distance, input.Get("walk_limit").Int(), input.Get("taxi_base").Int(),
		input.Get("ticket_price").Int())
	htnPlan(d, slices.Index(places, input.Get("start").Str()), slices.Index(places, input.Get("goal").Str()),
		input.Get("cash").Int(), t)
}
