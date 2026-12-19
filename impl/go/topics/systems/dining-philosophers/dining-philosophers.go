// Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
// philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
// for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
// Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
// most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time.
//
// Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on philosopher i's
// left and fork i + 1 (mod n) on the right.
package diningphilosophers

import (
	"strconv"

	"algoviz"
)

type at int

const (
	thinking at = iota
	hungry
	hasFirst
	eating
	done
)

const maxSteps = 300 // the scheduler stops here even if some philosopher has not finished

type diningPhilosophers struct {
	g        *algoviz.Graph
	n        int
	strategy string
	meals    int
	prng     *algoviz.Prng
	t        *algoviz.Tracer
	at       []at
	eaten    []int
	holder   []int // who holds each fork, -1 if it is on the table
	seated   int   // for the waiter: how many philosophers are at the table
}

func newDiningPhilosophers(g *algoviz.Graph, strategy string, meals int, seed uint64, t *algoviz.Tracer) *diningPhilosophers {
	n := g.Size() / 2
	d := &diningPhilosophers{g: g, n: n, strategy: strategy, meals: meals, prng: algoviz.NewPrng(seed), t: t,
		at: make([]at, n), eaten: make([]int, n), holder: make([]int, n)}
	for i := range d.holder {
		d.holder[i] = -1
	}
	for i := 0; i < n; i++ {
		g.SetValue(i, 0)
	}
	return d
}

// forks returns the fork philosopher i picks up first, and the one second.
func (d *diningPhilosophers) forks(i int) (int, int) {
	left := i
	right := (i + 1) % d.n
	if d.strategy == "ordered" && right < left {
		return right, left // always the lower-numbered fork first
	}
	return left, right
}

// wanted returns the fork philosopher i is waiting for, or -1.
func (d *diningPhilosophers) wanted(i int) int {
	first, second := d.forks(i)
	switch d.at[i] {
	case hungry:
		return first
	case hasFirst:
		return second
	default:
		return -1
	}
}

func (d *diningPhilosophers) canMove(i int) bool {
	if d.at[i] == done {
		return false
	}
	if d.at[i] == thinking {
		return d.strategy != "waiter" || d.seated < d.n-1
	}
	fork := d.wanted(i)
	return fork < 0 || d.holder[fork] < 0
}

// step lets philosopher i take one step of: sit down hungry, pick up a fork, pick up the other,
// finish eating and put both down.
func (d *diningPhilosophers) step(i int) {
	first, second := d.forks(i)
	n := d.n
	switch d.at[i] {
	case thinking:
		if d.strategy == "waiter" {
			d.seated++
			d.t.Set("seated", d.seated)
		}
		d.at[i] = hungry
		d.g.MarkNode(i, "frontier")
		d.g.MarkEdge(i, n+first, "active")
	case hungry:
		d.holder[first] = i
		d.g.MarkEdge(i, n+first, "path")
		d.at[i] = hasFirst
		d.g.MarkEdge(i, n+second, "active")
	case hasFirst:
		d.holder[second] = i
		d.g.MarkEdge(i, n+second, "path")
		d.at[i] = eating
		d.g.MarkNode(i, "done")
	default: // eating: finish, and put both forks down
		d.holder[first] = -1
		d.holder[second] = -1
		d.g.MarkEdge(i, n+first, "idle")
		d.g.MarkEdge(i, n+second, "idle")
		d.eaten[i]++
		d.g.SetValue(i, float64(d.eaten[i]))
		if d.strategy == "waiter" {
			d.seated--
			d.t.Set("seated", d.seated)
		}
		if d.eaten[i] == d.meals {
			d.at[i] = done
			d.g.MarkNode(i, "visited")
		} else {
			d.at[i] = thinking
			d.g.MarkNode(i, "idle")
		}
	}
}

// dine runs until everyone has eaten their meals. It returns false if they deadlock.
func (d *diningPhilosophers) dine() bool {
	for s := 0; s < maxSteps; s++ {
		var waiting []int
		for i := 0; i < d.n; i++ {
			if d.at[i] != done {
				waiting = append(waiting, i)
			}
		}
		if len(waiting) == 0 {
			d.t.Note("Every philosopher has eaten " + strconv.Itoa(d.meals) + " times")
			return true
		}
		var ready []int
		for _, i := range waiting {
			if d.canMove(i) {
				ready = append(ready, i)
			}
		}
		if len(ready) == 0 {
			d.deadlock(waiting)
			return false
		}
		d.step(ready[d.prng.NextInt(len(ready))])
	}
	return true
}

// deadlock is reached when nobody can move: mark the forks everyone is waiting for.
func (d *diningPhilosophers) deadlock(waiting []int) {
	for _, i := range waiting {
		fork := d.wanted(i)
		if fork >= 0 {
			d.g.MarkEdge(i, d.n+fork, "pivot")
		}
	}
	d.t.Note("Deadlock: every philosopher holds one fork and waits for a fork another one holds")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Hungry")
	t.Legend("done", "Eating")
	t.Legend("visited", "Finished")
	t.Legend("active", "Reaching for")
	t.Legend("path", "Holding")
	t.Legend("pivot", "Waiting for ever")
	table := newDiningPhilosophers(t.Graph("table", input.Get("table")), input.Get("strategy").Str(),
		input.Get("meals").Int(), uint64(input.Get("seed").Int()), t)
	table.dine()
}
