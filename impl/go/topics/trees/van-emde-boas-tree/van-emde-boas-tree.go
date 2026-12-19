// A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u).
package vanemdeboastree

import (
	"slices"
	"strconv"

	"algoviz"
)

// veb is one van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...
//
// Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
// The minimum is kept only here; every other value x is also in cluster high(x), as low(x).
// The summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use.
// Clusters and the summary are made the first time something goes into them.
type veb struct {
	u        int
	rootU    int
	box      *algoviz.Node
	summary  *veb
	clusters []*veb
}

func newVeb(nodes *algoviz.Nodes, universe int) *veb {
	v := &veb{u: universe, rootU: 2, box: nodes.CreateKeys([]int{})}
	for v.rootU*v.rootU < v.u {
		v.rootU *= v.rootU // sqrt(u): u is 2 to the power of a power of two
	}
	v.box.Note("u=" + strconv.Itoa(v.u))
	if v.u > 2 {
		v.clusters = make([]*veb, v.rootU)
	}
	return v
}

func (v *veb) empty() bool  { return v.box.KeyCount() == 0 }
func (v *veb) minimum() int { return v.box.Key(0) }
func (v *veb) maximum() int { return v.box.Key(v.box.KeyCount() - 1) }
func (v *veb) setMinMax(lo, hi int) {
	if lo == hi {
		v.box.SetKeys([]int{lo})
	} else {
		v.box.SetKeys([]int{lo, hi})
	}
}

func (v *veb) high(x int) int          { return x / v.rootU } // which cluster x belongs to
func (v *veb) low(x int) int           { return x % v.rootU } // where x is within its cluster
func (v *veb) index(high, low int) int { return high*v.rootU + low }

type tree struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	root   *veb
	marked []*algoviz.Node // boxes the last operation visited
}

func newTree(t *algoviz.Tracer, universe int) *tree {
	tr := &tree{t: t, nodes: t.Nodes("tree", "tree")}
	tr.root = newVeb(tr.nodes, universe)
	tr.nodes.Pointer("root", tr.root.box)
	return tr
}

func (tr *tree) insert(x int) {
	tr.clearMarks()
	tr.t.Note("Insert " + strconv.Itoa(x))
	tr.insertInto(tr.root, x)
}

// successor returns the smallest value in the set that is larger than x; false if there is none.
func (tr *tree) successor(x int) (int, bool) {
	tr.clearMarks()
	tr.t.Note("Successor of " + strconv.Itoa(x))
	found, ok := tr.successorIn(tr.root, x)
	if ok {
		tr.t.Set("successor", found)
	} else {
		tr.t.Set("successor", "none")
	}
	return found, ok
}

func (tr *tree) insertInto(v *veb, x int) {
	tr.visit(v)
	if v.empty() {
		v.setMinMax(x, x) // an empty structure takes x as its minimum and maximum, and nothing below changes
		return
	}
	lo := v.minimum()
	hi := v.maximum()
	if x == lo || x == hi {
		return // already in the set
	}
	if x < lo {
		tr.t.Note(strconv.Itoa(x) + " is the new minimum here; the old minimum, " + strconv.Itoa(lo) +
			", goes down instead")
		v.setMinMax(x, hi)
		x = lo
	}
	if v.u > 2 {
		h := v.high(x)
		cluster := tr.clusterOf(v, h)
		if cluster.empty() {
			// The only recursive call that does real work: the cluster's own insert is O(1).
			tr.t.Note(strconv.Itoa(x) + " goes to cluster " + strconv.Itoa(h) + " as " + strconv.Itoa(v.low(x)) +
				". The cluster is empty: record " + strconv.Itoa(h) + " in the summary")
			tr.insertInto(tr.summaryOf(v), h)
			tr.visit(cluster)
			cluster.setMinMax(v.low(x), v.low(x))
		} else {
			tr.t.Note(strconv.Itoa(x) + " goes to cluster " + strconv.Itoa(h) + " as " + strconv.Itoa(v.low(x)))
			tr.insertInto(cluster, v.low(x))
		}
	}
	if x > hi {
		lowest := v.minimum()
		v.setMinMax(lowest, x)
	}
}

// clusterOf returns cluster h of v, made now if it has never been used.
func (tr *tree) clusterOf(v *veb, h int) *veb {
	if v.clusters[h] == nil {
		v.clusters[h] = newVeb(tr.nodes, v.rootU)
		v.box.SetChild("c"+strconv.Itoa(h), v.clusters[h].box)
	}
	return v.clusters[h]
}

func (tr *tree) summaryOf(v *veb) *veb {
	if v.summary == nil {
		v.summary = newVeb(tr.nodes, v.rootU)
		v.box.SetChild("summary", v.summary.box)
	}
	return v.summary
}

func (tr *tree) successorIn(v *veb, x int) (int, bool) {
	tr.visit(v)
	if v.empty() {
		return 0, false
	}
	if v.u == 2 {
		if x == 0 && v.maximum() == 1 {
			return 1, true
		}
		return 0, false
	}
	lo := v.minimum()
	if x < lo {
		tr.t.Note(strconv.Itoa(x) + " is below the minimum here: the answer is the minimum, " + strconv.Itoa(lo))
		return lo, true
	}
	h := v.high(x)
	l := v.low(x)
	cluster := v.clusters[h]
	if cluster != nil && !cluster.empty() {
		tr.visit(cluster)
		if l < cluster.maximum() {
			// The answer is in x's own cluster: one recursive call, and the summary is not needed.
			tr.t.Note(strconv.Itoa(x) + " is " + strconv.Itoa(l) + " in cluster " + strconv.Itoa(h) +
				", below the cluster's maximum: look inside the cluster")
			offset, _ := tr.successorIn(cluster, l)
			return v.index(h, offset), true
		}
	}
	// Otherwise it is the minimum of the next cluster in use, which the summary knows.
	tr.t.Note("Nothing after " + strconv.Itoa(x) + " in cluster " + strconv.Itoa(h) +
		": ask the summary for the next cluster in use")
	if v.summary == nil {
		return 0, false
	}
	nextCluster, ok := tr.successorIn(v.summary, h)
	if !ok {
		return 0, false
	}
	next := v.clusters[nextCluster]
	tr.visit(next)
	tr.t.Note("The answer is the minimum of cluster " + strconv.Itoa(nextCluster))
	offset := next.minimum()
	return v.index(nextCluster, offset), true
}

func (tr *tree) visit(v *veb) {
	if !slices.Contains(tr.marked, v.box) {
		v.box.Mark("active")
		tr.marked = append(tr.marked, v.box)
	}
}

func (tr *tree) clearMarks() {
	for _, box := range tr.marked {
		box.Mark("idle")
	}
	tr.marked = tr.marked[:0]
}

func apply(tr *tree, operation algoviz.JSON) {
	switch operation.At(0).Str() {
	case "insert":
		tr.insert(operation.At(1).Int())
	case "successor":
		tr.successor(operation.At(1).Int())
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t, input.Get("universe").Int())
	for _, operation := range input.Get("operations").Items() {
		apply(tr, operation)
	}
}
