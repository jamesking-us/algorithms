// Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote.
package randomforest

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
)

var axes = []string{"x", "y"}

// rule is what one node of a tree does: the test axis < threshold, or in a leaf (axis -1) only a
// prediction.
type rule struct {
	axis       int
	threshold  float64
	prediction int
}

// box is the part of the plane that reaches a node.
type box struct {
	xLow, xHigh, yLow, yHigh float64
}

// forest holds classification trees over points of the plane, each grown on a bootstrap sample
// with one random feature per split.
type forest struct {
	plane    *algoviz.Plane
	nodes    *algoviz.Nodes
	t        *algoviz.Tracer
	points   []int
	labels   []int
	classes  int
	maxDepth int
	prng     *algoviz.Prng
	rules    []rule // indexed by node id
	roots    []*algoviz.Node
	lines    []string // the split lines of the tree being grown
}

func newForest(plane *algoviz.Plane, nodes *algoviz.Nodes, t *algoviz.Tracer, points, labels []int, maxDepth int,
	prng *algoviz.Prng) *forest {
	return &forest{plane: plane, nodes: nodes, t: t, points: points, labels: labels, classes: slices.Max(labels) + 1,
		maxDepth: maxDepth, prng: prng}
}

func sum(counts []int) int {
	total := 0
	for _, count := range counts {
		total += count
	}
	return total
}

// gini is the Gini impurity: the chance that two points drawn at random from the node are of
// different classes.
func gini(counts []int) float64 {
	total := sum(counts)
	impurity := 1.0
	for _, count := range counts {
		share := float64(count) / float64(total)
		impurity -= share * share
	}
	return impurity
}

// majority returns the class with the most votes or points; the earliest of several equally common.
func majority(counts []int) int {
	best := 0
	for c := range counts {
		if counts[c] > counts[best] {
			best = c
		}
	}
	return best
}

// decimal writes the number to two decimal places without trailing zeros, the same way in every
// language.
func decimal(value float64) string {
	hundredths := int(math.Floor(math.Abs(value)*100.0 + 0.5))
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// boundary returns the two ends of the line axis = threshold where it crosses the box.
func boundary(axis int, threshold float64, b box) [][2]float64 {
	if axis == 0 {
		return [][2]float64{{threshold, b.yLow}, {threshold, b.yHigh}}
	}
	return [][2]float64{{b.xLow, threshold}, {b.xHigh, threshold}}
}

func outline(b box) [][2]float64 {
	return [][2]float64{{b.xLow, b.yLow}, {b.xHigh, b.yLow}, {b.xHigh, b.yHigh}, {b.xLow, b.yHigh}}
}

func (f *forest) coordinate(i, axis int) float64 {
	if axis == 0 {
		return f.plane.X(f.points[i])
	}
	return f.plane.Y(f.points[i])
}

// count returns how many of the points belong to each class, counting a point drawn twice twice.
func (f *forest) count(members []int) []int {
	counts := make([]int, f.classes)
	for _, i := range members {
		counts[f.labels[i]]++
	}
	return counts
}

// side returns the members on one side of a threshold: below it, or at and above it.
func (f *forest) side(members []int, axis int, threshold float64, below bool) []int {
	var chosen []int
	for _, i := range members {
		if (f.coordinate(i, axis) < threshold) == below {
			chosen = append(chosen, i)
		}
	}
	return chosen
}

// bestThreshold returns the threshold on one axis, halfway between two neighbouring values, that
// leaves the purest two sides.
//
// Of equally good thresholds the lowest wins. False if every point has the same value on this axis.
func (f *forest) bestThreshold(members []int, axis int) (float64, bool) {
	sorted := make([]float64, len(members))
	for m := range sorted {
		sorted[m] = f.coordinate(members[m], axis)
	}
	slices.Sort(sorted)
	var values []float64
	for _, value := range sorted {
		if len(values) == 0 || value != values[len(values)-1] {
			values = append(values, value)
		}
	}
	best := 0.0
	found := false
	bestImpurity := 0.0
	for k := 0; k+1 < len(values); k++ {
		threshold := (values[k] + values[k+1]) / 2.0
		below := f.count(f.side(members, axis, threshold, true))
		above := f.count(f.side(members, axis, threshold, false))
		impurity := (float64(sum(below))*gini(below) + float64(sum(above))*gini(above)) / float64(len(members))
		if !found || impurity < bestImpurity {
			best = threshold
			found = true
			bestImpurity = impurity
		}
	}
	return best, found
}

func (f *forest) leaf(members, counts []int, prediction int) *algoviz.Node {
	node := f.nodes.Create(len(members), strconv.Itoa(prediction+1))
	node.Note(strconv.Itoa(counts[prediction]) + " of " + strconv.Itoa(len(members)))
	node.Mark("done")
	f.rules = append(f.rules, rule{-1, 0.0, prediction})
	return node
}

// grow builds the subtree for the sample members, which all lie in b, and hangs it under parent.
func (f *forest) grow(members []int, b box, depth int, parent *algoviz.Node, side string) *algoviz.Node {
	t, plane := f.t, f.plane
	t.Enter("grow", "depth", depth, "points", len(members))
	plane.Path("region", outline(b), true, "active")
	counts := f.count(members)
	prediction := majority(counts)
	axis := 0
	cut := 0.0
	found := false
	if counts[prediction] < len(members) && depth < f.maxDepth {
		// The random part of a random forest: this split may only look at one feature, drawn at random.
		axis = f.prng.NextInt(2)
		t.Set("feature", axes[axis])
		cut, found = f.bestThreshold(members, axis)
	}
	if !found {
		leaf := f.leaf(members, counts, prediction)
		parent.SetChild(side, leaf)
		t.Exit()
		return leaf
	}

	test := axes[axis] + " < " + decimal(cut)
	node := f.nodes.Create(len(members), test)
	f.rules = append(f.rules, rule{axis, cut, prediction})
	parent.SetChild(side, node)
	name := "tree " + strconv.Itoa(len(f.roots)+1) + ": " + test
	f.lines = append(f.lines, name)
	plane.Path(name, boundary(axis, cut, b), false, nil)

	below := f.side(members, axis, cut, true)
	above := f.side(members, axis, cut, false)
	if axis == 0 {
		f.grow(below, box{b.xLow, cut, b.yLow, b.yHigh}, depth+1, node, "left")
		f.grow(above, box{cut, b.xHigh, b.yLow, b.yHigh}, depth+1, node, "right")
	} else {
		f.grow(below, box{b.xLow, b.xHigh, b.yLow, cut}, depth+1, node, "left")
		f.grow(above, box{b.xLow, b.xHigh, cut, b.yHigh}, depth+1, node, "right")
	}
	t.Exit()
	return node
}

// addVoteNode: the node that gathers the trees' votes is not a test.
func (f *forest) addVoteNode() {
	f.rules = append(f.rules, rule{-1, 0.0, 0})
}

// plant grows one more tree on a bootstrap sample: n points drawn at random with replacement.
// Returns which were drawn.
func (f *forest) plant(vote *algoviz.Node, whole box) []bool {
	plane := f.plane
	var sample []int
	for k := 0; k < len(f.points); k++ {
		sample = append(sample, f.prng.NextInt(len(f.points)))
	}
	drawn := make([]bool, len(f.points))
	for _, i := range sample {
		drawn[i] = true
	}
	// Points never drawn are "out of bag": this tree does not see them.
	var out []int
	for i := range f.points {
		if !drawn[i] {
			out = append(out, f.points[i])
		}
	}
	plane.MarkAll(f.points, "idle")
	plane.MarkAll(out, "rejected")
	f.t.Set("out of bag", len(out))
	f.lines = nil
	root := f.grow(sample, whole, 0, vote, "tree "+strconv.Itoa(len(f.roots)+1))
	f.roots = append(f.roots, root)
	plane.Path("region", nil, false, nil)
	for _, name := range f.lines {
		plane.Path(name, nil, false, nil)
	}
	return drawn
}

// predictTree walks one tree from its root to a leaf, going left whenever the node's test passes.
// A non-empty name shows the walk.
func (f *forest) predictTree(root *algoviz.Node, x, y float64, name string) int {
	node := root
	for {
		if name != "" {
			f.nodes.Pointer(name, node)
		}
		r := f.rules[node.ID()]
		if r.axis < 0 {
			return r.prediction
		}
		value := y
		if r.axis == 0 {
			value = x
		}
		if value < r.threshold {
			node = node.Left()
		} else {
			node = node.Right()
		}
	}
}

// share is the fraction of the trees so far that vote for class 2 at (x, y).
func (f *forest) share(x, y float64) float64 {
	votes := 0
	for _, root := range f.roots {
		if f.predictTree(root, x, y, "") == 1 {
			votes++
		}
	}
	return float64(votes) / float64(len(f.roots))
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points, labels []int
	for _, item := range input.Get("points").Items() {
		label := item.At(2).Int()
		point := plane.Add(item.At(0).Float(), item.At(1).Float())
		plane.Group(point, label)
		points = append(points, point)
		labels = append(labels, label)
	}
	trees := input.Get("trees").Int()
	nodes := t.Nodes("forest", "tree")
	queries := input.Get("queries").Items()
	rows := []string{}
	for q := range queries {
		rows = append(rows, "query "+strconv.Itoa(q+1))
	}
	var columns []string
	for k := 0; k < trees; k++ {
		columns = append(columns, "tree "+strconv.Itoa(k+1))
	}
	columns = append(columns, "forest")
	votes := t.Table("votes", rows, columns)
	maxDepth := input.Get("max_depth").Int()
	t.Set("depth limit", maxDepth)

	f := newForest(plane, nodes, t, points, labels, maxDepth, algoviz.NewPrng(uint64(input.Get("seed").Int())))
	vote := nodes.Create(trees, "vote")
	f.addVoteNode()
	whole := box{plane.XMin(), plane.XMax(), plane.YMin(), plane.YMax()}
	var inBag [][]bool
	for k := 0; k < trees; k++ {
		t.Set("tree", k+1)
		inBag = append(inBag, f.plant(vote, whole))
		plane.SetField(21, 21, f.share, false)
	}
	plane.MarkAll(points, "idle")
	t.Set("feature", nil)

	// Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
	wrong := 0
	judged := 0
	for i := range points {
		ballot := make([]int, f.classes)
		for k := 0; k < trees; k++ {
			if !inBag[k][i] {
				ballot[f.predictTree(f.roots[k], plane.X(points[i]), plane.Y(points[i]), "")]++
			}
		}
		if sum(ballot) > 0 {
			judged++
			if majority(ballot) != labels[i] {
				wrong++
			}
		}
	}
	t.Set("out of bag", nil)
	t.Set("out-of-bag errors", strconv.Itoa(wrong)+" of "+strconv.Itoa(judged))

	for q := range queries {
		x := queries[q].At(0).Float()
		y := queries[q].At(1).Float()
		query := plane.AddPoint(x, y, "query "+strconv.Itoa(q+1), "diamond")
		ballot := make([]int, f.classes)
		for k := 0; k < trees; k++ {
			choice := f.predictTree(f.roots[k], x, y, "query")
			votes.Set(q, k, choice+1)
			ballot[choice]++
		}
		winner := majority(ballot)
		votes.Set(q, trees, winner+1)
		votes.Mark(q, trees, "done")
		plane.Group(query, winner)
	}
	if len(queries) > 0 {
		nodes.Drop("query")
	}
}
