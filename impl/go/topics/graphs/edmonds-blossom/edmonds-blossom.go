// Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found.
package edmondsblossom

import (
	"strings"

	"algoviz"
)

// blossom is an undirected graph and a matching in it, grown one augmenting path at a time.
//
// A search from a free root builds a tree of alternating paths. Even nodes are an even number of steps from the
// root (the root itself, and nodes reached along a matched edge); odd nodes are reached along an unmatched edge. An
// edge between two even nodes closes an odd cycle, a blossom: every node on it can be reached with an even number
// of steps one way round or the other, so the whole cycle is treated as one even node, its base. base[v] is
// the base of the outermost blossom holding v, and parent remembers how to walk round it when the path is
// finally flipped.
type blossom struct {
	g         *algoviz.Graph
	t         *algoviz.Tracer
	match     []int // each node's partner, or -1 if it is free
	parent    []int // an odd node's predecessor on the alternating path back to the root
	base      []int
	even      []bool
	inBlossom []bool
	root      int
	queue     *algoviz.Queue[int]
	nodeShown []string
	edgeShown [][]string
}

func newBlossom(g *algoviz.Graph, t *algoviz.Tracer) *blossom {
	n := g.Size()
	b := &blossom{g: g, t: t, root: -1}
	b.match = make([]int, n)
	b.parent = make([]int, n)
	b.base = make([]int, n)
	b.nodeShown = make([]string, n)
	b.edgeShown = make([][]string, n)
	for v := 0; v < n; v++ {
		b.match[v] = -1
		b.parent[v] = -1
		b.base[v] = v
		b.nodeShown[v] = "idle"
		b.edgeShown[v] = make([]string, n)
		for w := range b.edgeShown[v] {
			b.edgeShown[v][w] = "idle"
		}
	}
	b.even = make([]bool, n)
	b.inBlossom = make([]bool, n)
	b.queue = t.Queue("queue", "g")
	return b
}

// -- what the picture shows ----------------------------------------------------------------

// paint marks node v by its role in the search, if that changed.
func (b *blossom) paint(v int) {
	var state string
	switch {
	case v == b.root:
		state = "pivot"
	case b.inBlossom[v]:
		state = "target"
	case b.even[v]:
		state = "frontier"
	case b.parent[v] != -1:
		state = "visited"
	case b.match[v] != -1:
		state = "path"
	default:
		state = "idle"
	}
	if b.nodeShown[v] != state {
		b.nodeShown[v] = state
		b.g.MarkNode(v, state)
	}
}

func (b *blossom) paintEdge(u, v int, state string) {
	if b.edgeShown[u][v] != state {
		b.edgeShown[u][v] = state
		b.edgeShown[v][u] = state
		b.g.MarkEdge(u, v, state)
	}
}

func (b *blossom) names(nodes []int) string {
	var labels []string
	for _, v := range nodes {
		labels = append(labels, b.g.Label(v))
	}
	return strings.Join(labels, " ")
}

// -- the search ----------------------------------------------------------------------------

// commonBase is the base where the tree paths from two even nodes back to the root first meet.
func (b *blossom) commonBase(x, y int) int {
	seen := make([]bool, b.g.Size())
	for {
		x = b.base[x]
		seen[x] = true
		if b.match[x] == -1 {
			break // x is the root
		}
		x = b.parent[b.match[x]]
	}
	for {
		y = b.base[y]
		if seen[y] {
			return y
		}
		y = b.parent[b.match[y]]
	}
}

// markCycle walks from even node v up to the base top, flagging the blossoms passed.
//
// Each odd node on the way gets child as its new parent, so that later a path can leave it in the
// other direction round the cycle.
func (b *blossom) markCycle(v, top, child int, cycle []bool) {
	for b.base[v] != top {
		cycle[b.base[v]] = true
		cycle[b.base[b.match[v]]] = true
		b.parent[v] = child
		child = b.match[v]
		v = b.parent[b.match[v]]
	}
}

// shrink: edge v-w joins two even nodes, so shrink the odd cycle it closes into one blossom.
func (b *blossom) shrink(v, w int) {
	n := b.g.Size()
	top := b.commonBase(v, w)
	cycle := make([]bool, n)
	b.markCycle(v, top, w, cycle)
	b.markCycle(w, top, v, cycle)
	b.paintEdge(v, w, "target")
	for i := 0; i < n; i++ {
		if cycle[b.base[i]] {
			b.base[i] = top
			if !b.even[i] {
				b.even[i] = true // an odd node of the blossom can now be left by an unmatched edge
				b.queue.Push(i)
			}
		}
	}
	var members []int
	for i := 0; i < n; i++ {
		if b.base[i] == top {
			members = append(members, i)
		}
	}
	for _, i := range members {
		b.inBlossom[i] = true
		b.paint(i)
	}
	b.t.Note("Odd cycle: blossom " + b.names(members) + " shrinks into its base " + b.g.Label(top) + ", an even node")
}

// findPath searches from a free root. Returns the free node an augmenting path reaches, or -1.
func (b *blossom) findPath(start int) int {
	g := b.g
	b.root = start
	b.even[start] = true
	b.paint(start)
	b.queue.Push(start)
	for !b.queue.Empty() {
		v := b.queue.Pop()
		g.MarkNode(v, "active")
		b.nodeShown[v] = "active"
		for w := range g.Neighbors(v) {
			if b.base[v] == b.base[w] || b.match[v] == w {
				continue // inside one blossom, or the matched edge already in the tree
			}
			if w == start || (b.match[w] != -1 && b.parent[b.match[w]] != -1) {
				b.shrink(v, w) // w is even too
			} else if b.parent[w] == -1 {
				b.parent[w] = v
				b.paintEdge(v, w, "tree")
				b.paint(w)
				if b.match[w] == -1 {
					for !b.queue.Empty() {
						b.queue.Pop()
					}
					return w
				}
				partner := b.match[w]
				b.even[partner] = true
				b.paint(partner)
				b.queue.Push(partner)
			}
		}
		b.paint(v)
	}
	return -1
}

// augment flips every edge on the path from the root to the free node end.
func (b *blossom) augment(end int) {
	var path []int
	for v := end; v != -1; v = b.match[b.parent[v]] {
		path = append(path, v, b.parent[v])
	}
	b.t.Note("Augmenting path " + b.names(path) + ": every edge on it changes sides")
	v := end
	for v != -1 {
		previous := b.parent[v]
		after := b.match[previous]
		if after != -1 {
			b.paintEdge(previous, after, "idle")
		}
		b.match[v] = previous
		b.match[previous] = v
		b.paintEdge(v, previous, "path")
		v = after
	}
}

// reset forgets the search: only the matching stays on screen.
func (b *blossom) reset() {
	n := b.g.Size()
	b.root = -1
	for v := 0; v < n; v++ {
		b.parent[v] = -1
		b.base[v] = v
		b.even[v] = false
		b.inBlossom[v] = false
	}
	for v := 0; v < n; v++ {
		b.paint(v)
	}
	for _, e := range b.g.Edges() {
		if b.match[e.U] == e.V {
			b.paintEdge(e.U, e.V, "path")
		} else {
			b.paintEdge(e.U, e.V, "idle")
		}
	}
}

// grow starts from the given matched pairs and searches from every free node. Returns the number of pairs.
func (b *blossom) grow(start [][]int) int {
	g, t := b.g, b.t
	for _, pair := range start {
		b.match[pair[0]] = pair[1]
		b.match[pair[1]] = pair[0]
		b.paintEdge(pair[0], pair[1], "path")
	}
	for v := 0; v < g.Size(); v++ {
		b.paint(v)
	}
	pairs := len(start)
	t.Set("pairs", pairs)
	for free := 0; free < g.Size(); free++ {
		if b.match[free] == -1 {
			end := b.findPath(free)
			if end != -1 {
				b.augment(end)
				pairs += 1
				t.Set("pairs", pairs)
			} else {
				t.Note("No augmenting path starts at " + g.Label(free) + ": it stays free")
			}
			b.reset()
		}
	}
	return pairs
}

// maximumMatching returns each node's partner in a largest matching (-1 if it has none), starting
// from the pairs given.
func maximumMatching(g *algoviz.Graph, t *algoviz.Tracer, start [][]int) []int {
	b := newBlossom(g, t)
	b.grow(start)
	return b.match
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Root")
	t.Legend("frontier", "Even")
	t.Legend("visited", "Odd")
	t.Legend("target", "Blossom")
	t.Legend("path", "Matched")
	g := t.Graph("g", input.Get("graph"))
	var start [][]int
	for _, pair := range input.Get("matching").Items() {
		start = append(start, pair.Ints())
	}
	maximumMatching(g, t, start)
}
