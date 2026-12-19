// Distance-vector routing: every router keeps its best known distance to every destination and the
// neighbour that route goes through. In each round, routers whose distances changed send their whole
// vector to their neighbours, and each router that hears something recomputes every distance as the
// cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
// Good news spreads quickly; after a link fails, routers can count to infinity, which is capped.
package distancevectorrouting

import (
	"slices"
	"strconv"

	"algoviz"
)

// change is a link change: at the start of round `round`, link u-v gets the new cost.
type change struct {
	round, u, v, cost int
}

// advertisement returns the vector router u sends to neighbour v. With poisoned reverse, u tells v
// that destinations it reaches through v are unreachable, so v never routes back through u.
func advertisement(dist, via [][]int, u, v, infinity int, poisonedReverse bool) []int {
	vector := slices.Clone(dist[u])
	if poisonedReverse {
		for d := range vector {
			if d != u && via[u][d] == v {
				vector[d] = infinity
			}
		}
	}
	return vector
}

// markRoute shows whether edge u-v carries a route to the watched destination: one way, both ways
// (a loop), or not at all.
func markRoute(g *algoviz.Graph, via [][]int, watch, u, v int) {
	there := via[u][watch] == v
	back := via[v][watch] == u
	switch {
	case there && back:
		g.MarkEdge(u, v, "path")
	case there || back:
		g.MarkEdge(u, v, "tree")
	default:
		g.MarkEdge(u, v, "idle")
	}
}

// distanceVector runs rounds until no router's vector changes and no link change is left, or
// maxRounds. A cost of infinity takes a link down. It returns every router's final distances.
func distanceVector(g *algoviz.Graph, t *algoviz.Tracer, infinity, watch int, changes []change,
	poisonedReverse bool, maxRounds int) [][]int {
	n := g.Size()
	var labels []string
	for u := 0; u < n; u++ {
		labels = append(labels, g.Label(u))
	}
	table := t.Table("distances", labels, labels) // row u: router u's distance to each destination
	neighbours := make([][]int, n)
	for _, e := range g.Edges() {
		neighbours[e.U] = append(neighbours[e.U], e.V)
		neighbours[e.V] = append(neighbours[e.V], e.U)
	}
	dist := make([][]int, n)
	via := make([][]int, n) // the neighbour each route goes through
	heard := make([][][]int, n)
	for u := 0; u < n; u++ {
		dist[u] = make([]int, n)
		via[u] = make([]int, n)
		for d := 0; d < n; d++ {
			dist[u][d] = infinity
			via[u][d] = -1
		}
		heard[u] = make([][]int, n) // heard[u][v]: v's last vector to u, or nil
	}
	for u := 0; u < n; u++ {
		dist[u][u] = 0
		via[u][u] = u
		table.Set(u, u, 0)
	}
	g.MarkNode(watch, "target")
	g.SetValue(watch, 0)

	var advertise []int // at first every router sends its vector
	for u := 0; u < n; u++ {
		advertise = append(advertise, u)
	}
	var marked [][2]int // cells that changed in the last round
	rounds := 0
	nextChange := 0
	for rounds < maxRounds {
		if len(advertise) == 0 {
			if nextChange == len(changes) {
				t.Note("No vector changed in round " + strconv.Itoa(rounds) + ": the tables have converged")
				return dist
			}
			t.Note("No vector changed in round " + strconv.Itoa(rounds) + ": the tables have converged, until a link changes")
			rounds = max(rounds, changes[nextChange].round-1)
		}
		rounds++
		t.Set("round", rounds)
		hears := make([]bool, n) // routers that must recompute

		for nextChange < len(changes) && changes[nextChange].round <= rounds {
			c := changes[nextChange]
			nextChange++
			u := c.u
			v := c.v
			g.SetWeight(u, v, float64(c.cost))
			if c.cost >= infinity {
				g.LabelEdge(u, v, "down")
				t.Note("The link " + labels[u] + "-" + labels[v] + " goes down")
			} else {
				g.ClearEdgeLabel(u, v)
				t.Note("The link " + labels[u] + "-" + labels[v] + " now costs " + strconv.Itoa(c.cost))
			}
			hears[u] = true
			hears[v] = true
			for _, w := range []int{u, v} {
				if !slices.Contains(advertise, w) {
					advertise = append(advertise, w) // tell the new neighbour, if it is one, what it can reach
				}
			}
			slices.Sort(advertise)
		}

		for _, u := range advertise {
			for _, v := range neighbours[u] {
				if g.Weight(u, v) < float64(infinity) {
					g.Inspect(u, v)
					heard[v][u] = advertisement(dist, via, u, v, infinity, poisonedReverse)
					hears[v] = true
				}
			}
		}

		for _, cell := range marked {
			if dist[cell[0]][cell[1]] >= infinity {
				table.Mark(cell[0], cell[1], "rejected")
			} else {
				table.Mark(cell[0], cell[1], "idle")
			}
		}
		marked = nil
		advertise = nil
		for u := 0; u < n; u++ {
			if !hears[u] {
				continue
			}
			changed := false
			for d := 0; d < n; d++ {
				if d == u {
					continue
				}
				best := infinity
				hop := -1
				for _, v := range neighbours[u] {
					cost := int(g.Weight(u, v))
					if cost >= infinity || heard[u][v] == nil {
						continue // the link is down, or v has said nothing yet
					}
					candidate := min(cost+heard[u][v][d], infinity)
					if candidate < best {
						best = candidate
						hop = v
					}
				}
				if best == dist[u][d] && hop == via[u][d] {
					continue
				}
				old := via[u][d]
				dist[u][d] = best
				via[u][d] = hop
				changed = true
				table.Set(u, d, best)
				table.Mark(u, d, "frontier")
				marked = append(marked, [2]int{u, d})
				if d == watch {
					g.SetValue(u, float64(best))
					if old != hop && old >= 0 {
						markRoute(g, via, watch, u, old)
					}
					if old != hop && hop >= 0 {
						markRoute(g, via, watch, u, hop)
					}
				}
			}
			if changed {
				advertise = append(advertise, u)
			}
		}
	}
	t.Note("Stopped after " + strconv.Itoa(maxRounds) + " rounds")
	return dist
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Changed")
	t.Legend("rejected", "Unreachable")
	t.Legend("tree", "Route")
	t.Legend("path", "Routing loop")
	t.Legend("target", "Destination")
	g := t.Graph("network", input.Get("graph"))
	var changes []change
	for _, c := range input.Get("changes").Items() {
		changes = append(changes, change{c.At(0).Int(), c.At(1).Int(), c.At(2).Int(), c.At(3).Int()})
	}
	distanceVector(g, t, input.Get("infinity").Int(), input.Get("watch").Int(), changes,
		input.Get("poisoned_reverse").Bool(), input.Get("max_rounds").Int())
}
