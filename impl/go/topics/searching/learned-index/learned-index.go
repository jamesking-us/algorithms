// Learned index: a model of "where in the sorted array is this key?" in place of a search tree.
//
// Fit a straight line of position against key by least squares and record the largest error it
// makes on the stored keys. A lookup predicts a position and binary-searches only the window of
// that many slots either side. The two-stage version uses the first line to choose one of a few
// second-stage lines, each fitted to its own stretch of keys and each with its own, smaller, error
// bound.
package learnedindex

import (
	"slices"
	"strconv"

	"algoviz"
)

const keysColumn, errorColumn = 0, 1 // columns of the models table

// line is position = slope * key + intercept, fitted to count keys, and wrong by at most error
// slots on them.
type line struct {
	slope     float64
	intercept float64
	count     int
	error     int
}

// predict returns the slot the line predicts for a key, rounded and kept inside an array of size
// slots.
func predict(l *line, key, size int) int {
	p := l.slope*float64(key) + l.intercept
	if p <= 0.0 {
		return 0
	}
	if p >= float64(size-1) {
		return size - 1
	}
	return int(p + 0.5)
}

// fit returns the least-squares line through the points (keys[i], i) for the count slots from
// first on.
func fit(keys []int, first, count, size int) *line {
	if count == 0 {
		return &line{}
	}
	meanKey := 0.0
	meanSlot := 0.0
	for i := first; i < first+count; i++ {
		meanKey += float64(keys[i])
		meanSlot += float64(i)
	}
	meanKey /= float64(count)
	meanSlot /= float64(count)
	spread := 0.0   // the sum of (key - mean)^2
	together := 0.0 // the sum of (key - mean) * (slot - mean)
	for i := first; i < first+count; i++ {
		spread += (float64(keys[i]) - meanKey) * (float64(keys[i]) - meanKey)
		together += (float64(keys[i]) - meanKey) * (float64(i) - meanSlot)
	}
	slope := 0.0
	if spread > 0.0 {
		slope = together / spread
	}
	l := &line{slope: slope, intercept: meanSlot - slope*meanKey, count: count}
	for i := first; i < first+count; i++ {
		miss := i - predict(l, keys[i], size)
		if miss < 0 {
			miss = -miss
		}
		if miss > l.error {
			l.error = miss
		}
	}
	return l
}

type learnedIndex struct {
	t           *algoviz.Tracer
	plane       *algoviz.Plane
	stages      int
	leaves      int
	size        int
	keys        *algoviz.Array
	models      *algoviz.Grid
	points      []int
	root        *line
	leafLines   []*line
	trainedSize int
	stale       int    // inserts since the models were fitted
	slack       int    // how many of those the error bounds have been widened for
	probes      [3]int // by binary search, by the one line, by the two stages
	marked      []int  // slots marked as found or missed
	lastProbes  int    // the number of keys the last search looked at
}

func newLearnedIndex(initial []int, capacity, stages, leaves int, plane *algoviz.Plane, t *algoviz.Tracer) *learnedIndex {
	ix := &learnedIndex{t: t, plane: plane, stages: stages, leaves: leaves, size: len(initial), root: &line{}}
	slots := make([]int, capacity)
	copy(slots, initial)
	ix.keys = t.Array("keys", slots)
	if capacity > len(initial) {
		ix.keys.Extent(len(initial), capacity)
	}
	var rows []string
	if stages == 2 {
		rows = append(rows, "one line")
		for leaf := 0; leaf < leaves; leaf++ {
			rows = append(rows, "leaf "+strconv.Itoa(leaf))
		}
	} else {
		rows = append(rows, "line")
	}
	ix.models = t.Table("models", rows, []string{"keys", "max error"})
	for i := range initial {
		ix.points = append(ix.points, plane.Add(float64(initial[i]), float64(i)))
	}
	ix.train()
	return ix
}

func (ix *learnedIndex) stored() []int {
	now := make([]int, ix.size)
	for i := 0; i < ix.size; i++ {
		now[i] = ix.keys.Peek(i)
	}
	return now
}

// segment returns the line between two keys, moved up by shift slots, for drawing.
func segment(l *line, low, high, shift int) [][2]float64 {
	return [][2]float64{
		{float64(low), l.slope*float64(low) + l.intercept + float64(shift)},
		{float64(high), l.slope*float64(high) + l.intercept + float64(shift)},
	}
}

func (ix *learnedIndex) showRoot() {
	now := ix.stored()
	bound := ix.root.error + ix.slack
	ix.models.Set(0, keysColumn, ix.root.count)
	ix.models.Set(0, errorColumn, bound)
	ix.plane.Path("line", segment(ix.root, now[0], now[len(now)-1], 0), false, "active")
	ix.plane.Path("upper bound", segment(ix.root, now[0], now[len(now)-1], bound), false, "frontier")
	ix.plane.Path("lower bound", segment(ix.root, now[0], now[len(now)-1], -bound), false, "frontier")
}

// train fits the line to the keys as they are now and, with two stages, a line for each leaf.
func (ix *learnedIndex) train() {
	now := ix.stored()
	ix.trainedSize = ix.size
	ix.stale = 0
	ix.slack = 0
	ix.root = fit(now, 0, ix.size, ix.size)
	ix.showRoot()
	ix.leafLines = nil
	if ix.stages == 2 {
		// The first line is never steeper downhill than flat, so the keys of one leaf are next to
		// each other.
		start := 0
		for leaf := 0; leaf < ix.leaves; leaf++ {
			end := start
			for end < ix.size && ix.leafOf(now[end]) == leaf {
				end++
			}
			l := fit(now, start, end-start, ix.size)
			ix.leafLines = append(ix.leafLines, l)
			ix.models.Set(1+leaf, keysColumn, l.count)
			ix.models.Set(1+leaf, errorColumn, l.error)
			for i := start; i < end; i++ {
				ix.plane.Group(ix.points[i], leaf)
			}
			if end > start {
				ix.plane.Path("leaf "+strconv.Itoa(leaf), segment(l, now[start], now[end-1], 0), false, "path")
			} else {
				ix.plane.Path("leaf "+strconv.Itoa(leaf), nil, false, nil)
			}
			start = end
		}
	}
}

// leafOf returns the second-stage line the first line sends a key to.
func (ix *learnedIndex) leafOf(key int) int {
	return predict(ix.root, key, ix.trainedSize) * ix.leaves / ix.trainedSize
}

// search binary searches for the key in slots from..to. It returns its slot, or -1; lastProbes
// counts the keys looked at.
func (ix *learnedIndex) search(name string, key, from, to int) int {
	lo := from
	hi := to
	count := 0
	found := -1
	ix.keys.Range(name, lo, hi)
	for lo <= hi && found < 0 {
		mid := (lo + hi) / 2
		count++
		value := ix.keys.Get(mid)
		if value == key {
			found = mid
		} else if value < key {
			lo = mid + 1
			ix.keys.Range(name, lo, hi)
		} else {
			hi = mid - 1
			ix.keys.Range(name, lo, hi)
		}
	}
	ix.keys.Range(name, 0, -1)
	ix.lastProbes = count
	return found
}

// window predicts a slot for the key and searches only within bound slots of it.
func (ix *learnedIndex) window(name string, key int, l *line, bound int) int {
	guess := predict(l, key, ix.size)
	ix.keys.Pointer("predicted", guess)
	lo := 0
	if guess-bound > 0 {
		lo = guess - bound
	}
	hi := ix.size - 1
	if guess+bound < ix.size-1 {
		hi = guess + bound
	}
	found := ix.search(name, key, lo, hi)
	ix.keys.Pointer("predicted", -1)
	return found
}

// lookup looks the key up by binary search, by the one line and, with two stages, by a leaf's
// line. It returns the slot each of them found, -1 for none.
func (ix *learnedIndex) lookup(key int) []int {
	t := ix.t
	t.Set("looking for", key)
	found := ix.search("binary search", key, 0, ix.size-1)
	answers := []int{found}
	ix.probes[0] += ix.lastProbes
	t.Set("probes: binary search", ix.probes[0])
	found = ix.window("one line", key, ix.root, ix.root.error+ix.slack)
	answers = append(answers, found)
	ix.probes[1] += ix.lastProbes
	t.Set("probes: one line", ix.probes[1])
	if ix.stages == 2 {
		l := ix.leafLines[ix.leafOf(key)]
		if l.count == 0 {
			found = -1 // no stored key is sent to this leaf, so this one is not stored
			ix.lastProbes = 0
		} else {
			found = ix.window("two stages", key, l, l.error)
		}
		answers = append(answers, found)
		ix.probes[2] += ix.lastProbes
		t.Set("probes: two stages", ix.probes[2])
	}
	last := answers[len(answers)-1]
	plain := answers[0]
	if last >= 0 {
		ix.keys.Mark(last, "done")
		ix.marked = append(ix.marked, last)
	} else if plain >= 0 {
		ix.keys.Mark(plain, "target")
		ix.marked = append(ix.marked, plain)
		t.Note(strconv.Itoa(key) + " is stored in slot " + strconv.Itoa(plain) +
			", but the model looked only where its old error bound allowed: the key is missed")
	}
	return answers
}

// insert puts a new key in its sorted place. Every later key moves up one slot, and the models
// know nothing of it.
func (ix *learnedIndex) insert(key int) {
	for _, i := range ix.marked {
		ix.keys.Mark(i, "idle") // the marks would stay behind while the keys move on
	}
	ix.marked = nil
	at := 0
	for at < ix.size && ix.keys.Peek(at) < key {
		at++
	}
	for i := ix.size; i > at; i-- {
		ix.keys.Set(i, ix.keys.Peek(i-1))
	}
	ix.keys.Set(at, key)
	ix.size++
	for i := at; i < len(ix.points); i++ {
		ix.plane.Move(ix.points[i], ix.plane.X(ix.points[i]), float64(i+1))
	}
	ix.points = slices.Insert(ix.points, at, ix.plane.Add(float64(key), float64(at)))
	ix.stale++
	if ix.stages == 2 {
		ix.t.Note("A leaf's bound says nothing about a new key at its edge, so the two-stage model is fitted again")
		ix.train()
	}
}

// widen allows for the inserts since training: each moved a stored key by at most one slot.
func (ix *learnedIndex) widen() {
	ix.slack = ix.stale
	ix.showRoot()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Fitted line")
	t.Legend("frontier", "Error bound")
	t.Legend("path", "Second-stage line")
	t.Legend("done", "Found")
	t.Legend("target", "Stored, but missed")
	operations := input.Get("operations").Items()
	inserts := 0
	for _, operation := range operations {
		if operation.At(0).Str() == "insert" {
			inserts++
		}
	}
	plane := t.Plane("positions", input.Get("plane"))
	keys := input.Get("keys").Ints()
	index := newLearnedIndex(keys, len(keys)+inserts, input.Get("stages").Int(),
		input.Get("leaves").Int(), plane, t)
	for _, operation := range operations {
		switch operation.At(0).Str() {
		case "lookup":
			index.lookup(operation.At(1).Int())
		case "insert":
			t.Note("Insert " + strconv.Itoa(operation.At(1).Int()) + ": the keys after it each move up one slot")
			index.insert(operation.At(1).Int())
		case "widen":
			t.Note("Widen the error bound by " + strconv.Itoa(index.stale) +
				", the number of inserts since the line was fitted")
			index.widen()
		case "retrain":
			t.Note("Fit the model again to the keys as they are now")
			index.train()
		default:
			panic("unknown operation")
		}
	}
}
