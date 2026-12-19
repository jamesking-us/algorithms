// Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another.
package decisiontree

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
)

var axes = []string{"x", "y"}

// rule is what one node of the tree does: the test axis < threshold, or in a leaf (axis -1) only a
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

// model is a classification tree over points of the plane, grown greedily by Gini impurity.
type model struct {
	plane    *algoviz.Plane
	tree     *algoviz.Nodes
	t        *algoviz.Tracer
	points   []int
	labels   []int
	classes  int
	maxDepth int
	rules    []rule // indexed by node id
	splits   int
}

func newModel(plane *algoviz.Plane, tree *algoviz.Nodes, t *algoviz.Tracer, points, labels []int, maxDepth int) *model {
	return &model{plane: plane, tree: tree, t: t, points: points, labels: labels, classes: slices.Max(labels) + 1,
		maxDepth: maxDepth}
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

// majority returns the class with the most points; the earliest of several equally common.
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

func (m *model) coordinate(i, axis int) float64 {
	if axis == 0 {
		return m.plane.X(m.points[i])
	}
	return m.plane.Y(m.points[i])
}

// count returns how many of the points belong to each class.
func (m *model) count(members []int) []int {
	counts := make([]int, m.classes)
	for _, i := range members {
		counts[m.labels[i]]++
	}
	return counts
}

// side returns the members on one side of a threshold: below it, or at and above it.
func (m *model) side(members []int, axis int, threshold float64, below bool) []int {
	var chosen []int
	for _, i := range members {
		if (m.coordinate(i, axis) < threshold) == below {
			chosen = append(chosen, i)
		}
	}
	return chosen
}

// bestSplit tries a threshold halfway between each two neighbouring values on each axis and keeps
// the purest split.
//
// The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
// Of equally good splits the first one tried wins. False if every point is in the same place.
func (m *model) bestSplit(members []int, b box) (rule, bool) {
	t, plane := m.t, m.plane
	var best rule
	found := false
	bestImpurity := 0.0
	for axis := 0; axis < 2; axis++ {
		sorted := make([]float64, len(members))
		for k := range sorted {
			sorted[k] = m.coordinate(members[k], axis)
		}
		slices.Sort(sorted)
		var values []float64
		for _, value := range sorted {
			if len(values) == 0 || value != values[len(values)-1] {
				values = append(values, value)
			}
		}
		for k := 0; k+1 < len(values); k++ {
			threshold := (values[k] + values[k+1]) / 2.0
			below := m.count(m.side(members, axis, threshold, true))
			above := m.count(m.side(members, axis, threshold, false))
			impurity := (float64(sum(below))*gini(below) + float64(sum(above))*gini(above)) / float64(len(members))
			plane.Path("candidate", boundary(axis, threshold, b), false, nil)
			t.Set("impurity", impurity)
			if !found || impurity < bestImpurity {
				best = rule{axis, threshold, -1}
				found = true
				bestImpurity = impurity
				plane.Path("best so far", boundary(axis, threshold, b), false, "path")
			}
		}
	}
	if found {
		plane.Path("candidate", nil, false, nil)
		plane.Path("best so far", nil, false, nil)
		t.Set("impurity", bestImpurity)
	}
	return best, found
}

// grow builds the subtree for the points members, which all lie in b, and hangs it under parent.
func (m *model) grow(members []int, b box, depth int, parent *algoviz.Node, side string) *algoviz.Node {
	t, plane := m.t, m.plane
	t.Enter("grow", "depth", depth, "points", len(members))
	plane.Path("region", outline(b), true, "active")
	counts := m.count(members)
	prediction := majority(counts)
	var split rule
	splitFound := false
	if counts[prediction] < len(members) && depth < m.maxDepth {
		split, splitFound = m.bestSplit(members, b)
	}

	if !splitFound {
		// A leaf: every point that arrives here is given the class most common among the training points.
		leaf := m.tree.Create(len(members), strconv.Itoa(prediction+1))
		leaf.Note(strconv.Itoa(counts[prediction]) + " of " + strconv.Itoa(len(members)))
		leaf.Mark("done")
		m.rules = append(m.rules, rule{-1, 0.0, prediction})
		if parent != nil {
			parent.SetChild(side, leaf)
		}
		t.Exit()
		return leaf
	}

	test := axes[split.axis] + " < " + decimal(split.threshold)
	node := m.tree.Create(len(members), test)
	m.rules = append(m.rules, rule{split.axis, split.threshold, prediction})
	if parent != nil {
		parent.SetChild(side, node)
	}
	m.splits++
	plane.Path("split "+strconv.Itoa(m.splits)+": "+test, boundary(split.axis, split.threshold, b), false, nil)

	// Points that pass the test go left, the rest go right, and each side is grown on its own.
	below := m.side(members, split.axis, split.threshold, true)
	above := m.side(members, split.axis, split.threshold, false)
	if split.axis == 0 {
		m.grow(below, box{b.xLow, split.threshold, b.yLow, b.yHigh}, depth+1, node, "left")
		m.grow(above, box{split.threshold, b.xHigh, b.yLow, b.yHigh}, depth+1, node, "right")
	} else {
		m.grow(below, box{b.xLow, b.xHigh, b.yLow, split.threshold}, depth+1, node, "left")
		m.grow(above, box{b.xLow, b.xHigh, split.threshold, b.yHigh}, depth+1, node, "right")
	}
	t.Exit()
	return node
}

// predict walks from the root to a leaf, going left whenever the node's test passes. A non-empty
// name shows the walk.
func (m *model) predict(root *algoviz.Node, x, y float64, name string) int {
	node := root
	for {
		if name != "" {
			m.tree.Pointer(name, node)
		}
		r := m.rules[node.ID()]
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

// trainingErrors counts the training points the tree gets wrong.
func (m *model) trainingErrors(root *algoviz.Node) int {
	wrong := 0
	for i := range m.points {
		if m.predict(root, m.coordinate(i, 0), m.coordinate(i, 1), "") != m.labels[i] {
			wrong++
		}
	}
	return wrong
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points, labels, everything []int
	for _, item := range input.Get("points").Items() {
		label := item.At(2).Int()
		point := plane.Add(item.At(0).Float(), item.At(1).Float())
		plane.Group(point, label)
		everything = append(everything, len(points))
		points = append(points, point)
		labels = append(labels, label)
	}
	tree := t.Nodes("tree", "tree")
	maxDepth := input.Get("max_depth").Int()
	t.Set("depth limit", maxDepth)

	m := newModel(plane, tree, t, points, labels, maxDepth)
	whole := box{plane.XMin(), plane.XMax(), plane.YMin(), plane.YMax()}
	root := m.grow(everything, whole, 0, nil, "")
	plane.Path("region", nil, false, nil)
	t.Set("impurity", nil)
	t.Set("training errors", m.trainingErrors(root))

	queries := input.Get("queries").Items()
	for _, at := range queries {
		query := plane.AddPoint(at.At(0).Float(), at.At(1).Float(), "query", "diamond")
		answer := m.predict(root, at.At(0).Float(), at.At(1).Float(), "query")
		plane.Group(query, answer)
	}
	if len(queries) > 0 {
		tree.Drop("query")
	}
}
