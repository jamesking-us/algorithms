// Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.
//
// Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
// coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
// separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
// path length, averaged over several trees and compared with what a random point of a sample this size would
// need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.
package isolationforest

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const euler = 0.5772156649015329
const ln2 = 0.6931471805599453

// averagePath is c(n): the average path length of an unsuccessful search in a binary search tree of n points.
func averagePath(n int) float64 {
	if n <= 1 {
		return 0.0
	}
	harmonic := fmath.Log(float64(n)-1.0) + euler
	return 2.0*harmonic - 2.0*(float64(n)-1.0)/float64(n)
}

type forest struct {
	plane    *algoviz.Plane
	lengths  *algoviz.Grid
	points   []int
	prng     *algoviz.Prng
	maxDepth int
	cuts     int // cuts drawn in the current tree
}

// grow isolates the points members (indices into the data) inside box = {x_lo, x_hi, y_lo, y_hi}.
func (f *forest) grow(tree int, members []int, box [4]float64, depth int) {
	if len(members) == 1 || depth == f.maxDepth {
		f.leaf(tree, members, depth)
		return
	}
	var lo, hi [2]float64
	for a := 0; a < 2; a++ {
		lo[a] = f.coordinate(members[0], a)
		hi[a] = lo[a]
		for _, i := range members {
			value := f.coordinate(i, a)
			lo[a] = min(lo[a], value)
			hi[a] = max(hi[a], value)
		}
	}
	if lo[0] == hi[0] && lo[1] == hi[1] {
		f.leaf(tree, members, depth) // identical points: no cut can separate them
		return
	}
	axis := f.prng.NextInt(2)
	if lo[axis] == hi[axis] {
		axis = 1 - axis // every point has the same value here: cut the other way
	}
	cut := lo[axis] + f.prng.NextDouble()*(hi[axis]-lo[axis])
	f.draw(axis, cut, box)
	var left, right []int
	for _, i := range members {
		if f.coordinate(i, axis) < cut {
			left = append(left, i)
		} else {
			right = append(right, i)
		}
	}
	leftBox := box
	rightBox := box
	leftBox[2*axis+1] = cut
	rightBox[2*axis] = cut
	if len(left) > 0 {
		f.grow(tree, left, leftBox, depth+1)
	}
	if len(right) > 0 {
		f.grow(tree, right, rightBox, depth+1)
	}
}

func (f *forest) coordinate(i, axis int) float64 {
	if axis == 0 {
		return f.plane.X(f.points[i])
	}
	return f.plane.Y(f.points[i])
}

// draw shows the cut as a segment across the box it splits.
func (f *forest) draw(axis int, cut float64, box [4]float64) {
	f.cuts++
	ends := [][2]float64{{box[0], cut}, {box[1], cut}}
	if axis == 0 {
		ends = [][2]float64{{cut, box[2]}, {cut, box[3]}}
	}
	f.plane.Path("cut "+strconv.Itoa(f.cuts), ends, false, nil)
}

// leaf records the points that reached this leaf: their path length is the depth, plus c(size) if several remain.
func (f *forest) leaf(tree int, members []int, depth int) {
	length := float64(depth) + averagePath(len(members))
	for _, i := range members {
		f.plane.Probe(f.points[i])
		f.lengths.SetReal(i, tree, length)
	}
}

// clear removes the cuts of the tree just finished.
func (f *forest) clear() {
	for k := 1; k <= f.cuts; k++ {
		f.plane.Path("cut "+strconv.Itoa(k), nil, false, nil)
	}
	f.cuts = 0
}

// isolate grows the trees, then scores every point from its average path length. Returns the scores.
func isolate(plane *algoviz.Plane, lengths *algoviz.Grid, t *algoviz.Tracer, points []int, trees int,
	seed uint64, maxDepth int, threshold float64) []float64 {
	f := &forest{plane: plane, lengths: lengths, points: points, prng: algoviz.NewPrng(seed), maxDepth: maxDepth}
	n := len(points)
	whole := [4]float64{plane.XMin(), plane.XMax(), plane.YMin(), plane.YMax()}
	for tree := 0; tree < trees; tree++ {
		t.Set("tree", tree+1)
		if tree > 0 {
			f.clear()
		}
		var everyone []int
		for i := 0; i < n; i++ {
			everyone = append(everyone, i)
		}
		f.grow(tree, everyone, whole, 0)
	}
	norm := averagePath(n)
	t.Set("c(n)", norm)
	var scores []float64
	for i := 0; i < n; i++ {
		total := 0.0
		for tree := 0; tree < trees; tree++ {
			total += lengths.RealValue(i, tree)
		}
		mean := total / float64(trees)
		lengths.SetReal(i, trees, mean)
		score := 0.5
		if norm > 0.0 {
			score = fmath.Exp(-mean / norm * ln2)
		}
		lengths.SetReal(i, trees+1, score)
		scores = append(scores, score)
		if score > threshold {
			plane.Mark(points[i], "target")
			lengths.Mark(i, trees+1, "target")
		}
	}
	return scores
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Anomaly")
	plane := t.Plane("data", input.Get("plane"))
	var names []string
	var points []int
	for _, item := range input.Get("points").Items() {
		names = append(names, string(rune('A'+len(names))))
		points = append(points, plane.AddPoint(item.At(0).Float(), item.At(1).Float(), names[len(names)-1], "dot"))
	}
	trees := input.Get("trees").Int()
	var columns []string
	for k := 1; k <= trees; k++ {
		columns = append(columns, "tree "+strconv.Itoa(k))
	}
	columns = append(columns, "mean", "score")
	lengths := t.Table("path lengths", names, columns)
	isolate(plane, lengths, t, points, trees, uint64(input.Get("seed").Int()), input.Get("max_depth").Int(),
		input.Get("threshold").Float())
}
