// Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting
// paths per phase.
package hopcroftkarpmatching

import (
	"strconv"
	"strings"

	"algoviz"
)

// matching is a bipartite graph whose first left nodes are the left side, and a matching in it.
// Every edge joins a left node to a right node. The matching starts empty.
type matching struct {
	g     *algoviz.Graph
	t     *algoviz.Tracer
	left  int
	adj   [][]int // the right nodes beside each left node
	mate  []int   // the node each node is matched with, or -1 if it is free
	layer []int   // the node's layer in this phase, or -1 if it has none or is used up
	size  int
}

func newMatching(g *algoviz.Graph, t *algoviz.Tracer, left int) *matching {
	m := &matching{g: g, t: t, left: left, adj: make([][]int, left), mate: make([]int, g.Size()),
		layer: make([]int, g.Size())}
	for _, edge := range g.Edges() {
		u := min(edge.U, edge.V)
		m.adj[u] = append(m.adj[u], max(edge.U, edge.V))
	}
	for x := range m.mate {
		m.mate[x] = -1
		m.layer[x] = -1
	}
	return m
}

// findLayers is breadth-first search from every free left node at once. It goes right along edges
// outside the matching and comes back left along edges in it, one layer at a time, and stops at
// the first layer that holds a free right node. It returns whether there is one: if so, the
// layers contain every shortest augmenting path.
func (m *matching) findLayers() bool {
	g := m.g
	n := g.Size()
	shown := make([]bool, n)
	for x := 0; x < n; x++ {
		shown[x] = m.layer[x] != -1
	}
	for x := range m.layer {
		m.layer[x] = -1
	}
	var frontier []int
	for u := 0; u < m.left; u++ {
		if m.mate[u] == -1 {
			m.layer[u] = 0
			g.SetValue(u, 0)
			frontier = append(frontier, u)
		}
	}

	found := false
	depth := 0
	for len(frontier) > 0 && !found {
		var reached []int // the matched right nodes of the next layer
		for _, u := range frontier {
			for _, v := range m.adj[u] {
				if m.layer[v] == -1 {
					g.Inspect(u, v)
					m.layer[v] = depth + 1
					g.SetValue(v, float64(depth+1))
					if m.mate[v] == -1 {
						found = true
					} else {
						reached = append(reached, v)
					}
				}
			}
		}
		frontier = nil
		if !found {
			for _, v := range reached {
				u := m.mate[v] // the only way on from a matched right node is back along its matched edge
				g.Inspect(v, u)
				m.layer[u] = depth + 2
				g.SetValue(u, float64(depth+2))
				frontier = append(frontier, u)
			}
		}
		depth += 2
	}

	for x := 0; x < n; x++ {
		if shown[x] && m.layer[x] == -1 {
			g.ClearValue(x)
		}
	}
	return found
}

// use takes x out of the layers: no other path of this phase may pass through it.
func (m *matching) use(x int) {
	m.layer[x] = -1
	m.g.ClearValue(x)
}

// augment is depth-first search from left node u for a free right node, gaining one layer at
// every step. On the way back, every edge of the path changes sides: u takes the right node it
// stepped to, and that node's old partner has already taken another.
func (m *matching) augment(u int) bool {
	g := m.g
	m.t.Enter("augment", "node", g.Label(u))
	for _, v := range m.adj[u] {
		if m.layer[v] == m.layer[u]+1 {
			g.MarkEdge(u, v, "tree")
			partner := m.mate[v]
			if partner == -1 {
				g.MarkNode(v, "done") // a free right node: the path ends here
			}
			// A matched right node leads on only along its matched edge, and only to the next layer.
			if partner == -1 || (m.layer[partner] == m.layer[v]+1 && m.augment(partner)) {
				if partner != -1 {
					g.MarkEdge(partner, v, "idle") // no longer in the matching
				}
				m.mate[u] = v
				m.mate[v] = u
				g.MarkEdge(u, v, "path")
				m.use(v)
				m.use(u)
				m.t.Exit()
				return true
			}
			g.MarkEdge(u, v, "idle")
			m.use(v) // nothing beyond v: no later search needs to try it
		}
	}
	m.use(u)
	m.t.Exit()
	return false
}

// grow runs phases until no augmenting path is left. It returns the number of phases.
func (m *matching) grow() int {
	phases := 0
	m.t.Set("matched", 0)
	for m.findLayers() {
		phases++
		m.t.Set("phase", phases)
		for u := 0; u < m.left; u++ {
			if m.mate[u] == -1 && m.augment(u) {
				m.g.MarkNode(u, "done")
				m.size++
				m.t.Set("matched", m.size)
			}
		}
	}
	return phases
}

// explain says why the matching cannot grow. It returns the left nodes the last search reached.
// If some left node is free, those nodes have fewer neighbours than there are of them.
func (m *matching) explain() []int {
	g := m.g
	var crowd []int
	for u := 0; u < m.left; u++ {
		if m.layer[u] != -1 {
			crowd = append(crowd, u)
		}
	}
	if len(crowd) == 0 {
		if 2*m.left == g.Size() {
			m.t.Note("Every node is matched: the matching is perfect")
		} else {
			m.t.Note("Every left node is matched, so no larger matching exists")
		}
		return crowd
	}
	var beside []int
	for v := m.left; v < g.Size(); v++ {
		if m.layer[v] != -1 {
			beside = append(beside, v)
		}
	}
	for _, u := range crowd {
		g.MarkNode(u, "target")
	}
	m.t.Note("No free right node can be reached, so no larger matching exists. On the left, " + m.names(crowd) +
		" can be matched only with " + m.names(beside) + ": " + strconv.Itoa(len(crowd)) + " into " +
		strconv.Itoa(len(beside)) + " does not go")
	return crowd
}

// names writes the labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if
// there are none.
func (m *matching) names(nodes []int) string {
	if len(nodes) == 0 {
		return "nothing"
	}
	var text strings.Builder
	text.WriteString(m.g.Label(nodes[0]))
	for k := 1; k < len(nodes); k++ {
		if k+1 == len(nodes) {
			text.WriteString(" and ")
		} else {
			text.WriteString(", ")
		}
		text.WriteString(m.g.Label(nodes[k]))
	}
	return text.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	m := newMatching(t.Graph("g", input.Get("graph")), t, input.Get("left").Int())
	m.grow()
	m.explain()
}
