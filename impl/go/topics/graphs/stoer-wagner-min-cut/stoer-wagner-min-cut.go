// Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two.
package stoerwagnermincut

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// mincut is an undirected weighted graph whose nodes can be merged. Each surviving node stands for
// a group of the original nodes. weight[a][b] is the total weight of the edges between groups a and
// b, and one of those edges, carrier[a][b], is shown with that total; any others between the two
// groups are ruled out.
type mincut struct {
	g        *algoviz.Graph
	t        *algoviz.Tracer
	n        int
	tail     []int
	head     []int
	original []int
	weight   [][]int
	carrier  [][]int // an edge between the two groups, or -1
	members  [][]int
	alive    []bool
	shown    []bool // whether the node has a number beside it
	absorbed []bool // whether the edge is ruled out
	onSide   []bool
}

func newMincut(g *algoviz.Graph, t *algoviz.Tracer) *mincut {
	m := &mincut{g: g, t: t, n: g.Size()}
	n := m.n
	edges := g.Edges()
	m.tail = make([]int, len(edges))
	m.head = make([]int, len(edges))
	m.original = make([]int, len(edges))
	m.weight = make([][]int, n)
	m.carrier = make([][]int, n)
	for i := 0; i < n; i++ {
		m.weight[i] = make([]int, n)
		m.carrier[i] = make([]int, n)
		for j := range m.carrier[i] {
			m.carrier[i][j] = -1
		}
	}
	for k := range edges {
		u := edges[k].U
		v := edges[k].V
		m.tail[k] = u
		m.head[k] = v
		m.original[k] = int(edges[k].Weight)
		m.weight[u][v] += m.original[k]
		m.weight[v][u] += m.original[k]
		m.carrier[u][v] = k
		m.carrier[v][u] = k
	}
	for u := 0; u < n; u++ {
		m.members = append(m.members, []int{u})
	}
	m.alive = make([]bool, n)
	for i := range m.alive {
		m.alive[i] = true
	}
	m.shown = make([]bool, n)
	m.absorbed = make([]bool, len(edges))
	return m
}

// connect: groups a and b are joined by this total weight: show it on the edge that carries it.
func (m *mincut) connect(a, b, total int) {
	m.weight[a][b] = total
	m.weight[b][a] = total
	k := m.carrier[a][b]
	m.g.SetWeight(m.tail[k], m.head[k], float64(total))
}

// merge folds group gone into group keep: every edge out of gone now leaves keep.
func (m *mincut) merge(keep, gone int) {
	g := m.g
	k := m.carrier[keep][gone]
	if k != -1 {
		m.absorbed[k] = true
		g.MarkEdge(m.tail[k], m.head[k], "rejected") // inside one group now: no cut can use it
	}
	for x := 0; x < m.n; x++ {
		if m.alive[x] && x != keep && x != gone && m.weight[gone][x] > 0 {
			if m.carrier[keep][x] == -1 {
				m.carrier[keep][x] = m.carrier[gone][x] // the edge out of gone carries on as it is
				m.carrier[x][keep] = m.carrier[gone][x]
				m.weight[keep][x] = m.weight[gone][x]
				m.weight[x][keep] = m.weight[gone][x]
			} else {
				m.connect(keep, x, m.weight[keep][x]+m.weight[gone][x])
				other := m.carrier[gone][x]
				m.absorbed[other] = true
				g.MarkEdge(m.tail[other], m.head[other], "rejected") // its weight now counts on the other edge
			}
		}
	}
	m.alive[gone] = false
	m.members[keep] = append(m.members[keep], m.members[gone]...)
	g.MarkNode(gone, "rejected")
}

func (m *mincut) names(group []int) string {
	sorted := slices.Clone(group)
	slices.Sort(sorted)
	var text strings.Builder
	text.WriteString(m.g.Label(sorted[0]))
	for i := 1; i < len(sorted); i++ {
		if i+1 == len(sorted) {
			text.WriteString(" and ")
		} else {
			text.WriteString(", ")
		}
		text.WriteString(m.g.Label(sorted[i]))
	}
	return text.String()
}

// phase adds the groups one at a time, always the one joined most heavily to those already added.
// Returns the second last, the last, and the weight joining the last one to all the others: the
// cut of the phase.
func (m *mincut) phase() (int, int, int) {
	g, n := m.g, m.n
	added := make([]bool, n)
	joined := make([]int, n) // the weight joining each group to the groups added so far
	remaining := 0
	current := -1
	for u := 0; u < n; u++ {
		if m.alive[u] {
			remaining++
			if current == -1 {
				current = u
			}
		}
	}
	before := -1
	for {
		added[current] = true
		remaining--
		g.MarkNode(current, "visited")
		if remaining == 0 {
			break
		}
		for x := 0; x < n; x++ {
			if m.alive[x] && !added[x] && m.weight[current][x] > 0 {
				k := m.carrier[current][x]
				g.Inspect(m.tail[k], m.head[k])
				joined[x] += m.weight[current][x]
				g.SetValue(x, float64(joined[x]))
				m.shown[x] = true
			}
		}
		best := -1
		for x := 0; x < n; x++ {
			if m.alive[x] && !added[x] && (best == -1 || joined[x] > joined[best]) {
				best = x
			}
		}
		before = current
		current = best
	}
	g.MarkNode(before, "pivot")
	g.MarkNode(current, "target")
	return before, current, joined[current]
}

// minCut returns the weight of a minimum cut.
func (m *mincut) minCut() int {
	g, t, n := m.g, m.t, m.n
	best := -1
	var side []int
	for number := 1; number < n; number++ {
		t.Set("phase", number)
		if number > 1 {
			for u := 0; u < n; u++ { // wipe the last phase's marks and numbers
				if m.alive[u] {
					g.MarkNode(u, "idle")
					if m.shown[u] {
						m.shown[u] = false
						g.ClearValue(u)
					}
				}
			}
		}
		before, last, cut := m.phase()
		t.Set("cut of the phase", cut)
		t.Note("Cut of the phase: " + m.names(m.members[last]) + " against the rest, weight " + strconv.Itoa(cut))
		if best == -1 || cut < best {
			best = cut
			side = slices.Clone(m.members[last])
			t.Set("best cut", best)
		}
		m.merge(before, last)
	}

	// Show the best cut on the original graph.
	m.onSide = make([]bool, n)
	for _, u := range side {
		m.onSide[u] = true
	}
	for u := 0; u < n; u++ {
		if m.shown[u] {
			g.ClearValue(u)
		}
		if m.onSide[u] {
			g.MarkNode(u, "visited")
		} else {
			g.MarkNode(u, "idle")
		}
	}
	for k := range m.original {
		u := m.tail[k]
		v := m.head[k]
		if int(g.Weight(u, v)) != m.original[k] {
			g.SetWeight(u, v, float64(m.original[k]))
		}
		if m.onSide[u] != m.onSide[v] {
			g.MarkEdge(u, v, "target")
		} else if m.absorbed[k] {
			g.MarkEdge(u, v, "idle")
		}
	}
	if n > 1 {
		t.Note("The lightest cut of any phase is a minimum cut: " + m.names(side) + " against the rest, weight " + strconv.Itoa(best))
	}
	return best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	newMincut(t.Graph("g", input.Get("graph")), t).minCut()
}
