// HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
// neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
// hops greedily through the upper layers, then explores layer 0 with a small beam.
package hnsw

import (
	"slices"
	"strconv"

	"algoviz"
)

const names = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"

// hnsw is a hierarchical navigable small world graph over points in the plane.
//
// A point has at most m links in each upper layer and 2 x m in layer 0. Links go both ways.
type hnsw struct {
	t              *algoviz.Tracer
	m              int
	efConstruction int
	prng           *algoviz.Prng
	planes         []*algoviz.Plane
	xs, ys         []float64
	links          [][][]int // links[layer][p]: p's neighbours there
	dot            [][]int   // dot[layer][p]: p's number on that layer's plane
	entry          int       // where every search starts: a point of the top layer in use
	top            int       // the top layer in use
	far            []float64 // squared distance from the query of the search in progress, or -1
	marker         []int     // the query's dot on each plane
	measured       int
}

func newHnsw(t *algoviz.Tracer, extent, layers, m, efConstruction int, prng *algoviz.Prng) *hnsw {
	h := &hnsw{t: t, m: m, efConstruction: efConstruction, prng: prng, entry: -1, top: -1}
	// One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
	h.planes = make([]*algoviz.Plane, layers)
	for layer := layers - 1; layer >= 0; layer-- {
		spec := algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": " + strconv.Itoa(extent) + ", \"y_min\": 0, \"y_max\": " +
			strconv.Itoa(extent) + ", \"x_label\": \"layer " + strconv.Itoa(layer) + "\"}")
		h.planes[layer] = t.Plane("layer "+strconv.Itoa(layer), spec)
	}
	h.links = make([][][]int, layers)
	h.dot = make([][]int, layers)
	h.marker = make([]int, layers)
	for layer := range h.marker {
		h.marker[layer] = -1
	}
	return h
}

// -- distances -----------------------------------------------------------------

// between is the squared distance between two points of the index.
func (h *hnsw) between(a, b int) float64 {
	dx := h.xs[a] - h.xs[b]
	dy := h.ys[a] - h.ys[b]
	return dx*dx + dy*dy
}

// measure works out how far point p is from the query, unless this search has done so already.
func (h *hnsw) measure(p int, qx, qy float64, layer int) {
	if h.far[p] >= 0.0 {
		return
	}
	dx := h.xs[p] - qx
	dy := h.ys[p] - qy
	h.far[p] = dx*dx + dy*dy
	h.measured++
	h.planes[layer].Pair(h.marker[layer], h.dot[layer][p])
	h.t.Set("distances measured", h.measured)
}

// nearer tells whether a is nearer the query than b. Of two equally near, the one added first counts as nearer.
func (h *hnsw) nearer(a, b int) bool {
	return h.far[a] < h.far[b] || (h.far[a] == h.far[b] && a < b)
}

// putInOrder inserts p into a list kept nearest first.
func (h *hnsw) putInOrder(items []int, p int) []int {
	place := len(items)
	for place > 0 && h.nearer(p, items[place-1]) {
		place--
	}
	return slices.Insert(items, place, p)
}

// -- searching one layer -------------------------------------------------------

// searchLayer returns the up to ef nearest points to the query that a walk from entries finds in one layer,
// nearest first.
//
// beam holds the best found so far and candidates the points whose links are still to
// be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none.
func (h *hnsw) searchLayer(qx, qy float64, entries []int, ef, layer int) []int {
	plane := h.planes[layer]
	dots := h.dot[layer]
	seen := make([]bool, len(h.xs))
	var beam, candidates []int
	for _, p := range entries {
		h.measure(p, qx, qy, layer)
		seen[p] = true
		beam = h.putInOrder(beam, p)
		candidates = h.putInOrder(candidates, p)
		plane.Mark(dots[p], "frontier")
	}
	for len(candidates) > 0 {
		c := candidates[0]
		candidates = candidates[1:]
		if len(beam) >= ef && h.nearer(beam[len(beam)-1], c) {
			break // every point still waiting is farther than the worst of the beam
		}
		plane.Mark(dots[c], "active")
		for _, e := range h.links[layer][c] {
			if seen[e] {
				continue
			}
			seen[e] = true
			h.measure(e, qx, qy, layer)
			if len(beam) < ef || h.nearer(e, beam[len(beam)-1]) {
				beam = h.putInOrder(beam, e)
				candidates = h.putInOrder(candidates, e)
				plane.Mark(dots[e], "frontier")
				if len(beam) > ef {
					dropped := beam[len(beam)-1]
					beam = beam[:len(beam)-1]
					if dropped != c {
						plane.Mark(dots[dropped], "visited")
					}
				}
			} else {
				plane.Mark(dots[e], "visited")
			}
		}
		if slices.Contains(beam, c) {
			plane.Mark(dots[c], "frontier")
		} else {
			plane.Mark(dots[c], "visited")
		}
	}
	return beam
}

// -- building ------------------------------------------------------------------

// tossLevel picks the top layer of a new point: one layer higher with probability 1/m, again and again.
func (h *hnsw) tossLevel() int {
	level := 0
	for level < len(h.planes)-1 && h.prng.NextInt(h.m) == 0 {
		level++
	}
	return level
}

func (h *hnsw) capacity(layer int) int {
	if layer == 0 {
		return 2 * h.m
	}
	return h.m
}

// linkName is a link's name, the same whichever end it is seen from.
func linkName(a, b int) string {
	lo, hi := min(a, b), max(a, b)
	return names[lo:lo+1] + "-" + names[hi:hi+1]
}

func (h *hnsw) link(a, b, layer int) {
	h.links[layer][a] = append(h.links[layer][a], b)
	h.links[layer][b] = append(h.links[layer][b], a)
	h.planes[layer].Path(linkName(a, b), [][2]float64{{h.xs[a], h.ys[a]}, {h.xs[b], h.ys[b]}}, false, nil)
}

func removeFirst(items []int, value int) []int {
	if i := slices.Index(items, value); i >= 0 {
		return slices.Delete(items, i, i+1)
	}
	return items
}

func (h *hnsw) unlink(a, b, layer int) {
	h.links[layer][a] = removeFirst(h.links[layer][a], b)
	h.links[layer][b] = removeFirst(h.links[layer][b], a)
	h.planes[layer].Path(linkName(a, b), nil, false, nil)
}

// connect links the new point p to e. If e then has too many links, it gives up its longest one.
func (h *hnsw) connect(p, e, layer int) {
	h.link(p, e, layer)
	from := h.links[layer][e]
	if len(from) > h.capacity(layer) {
		longest := from[0]
		for _, other := range from {
			if h.between(e, other) >= h.between(e, longest) {
				longest = other
			}
		}
		h.unlink(e, longest, layer)
	}
}

// insert adds a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them.
func (h *hnsw) insert(x, y float64) int {
	p := len(h.xs)
	h.xs = append(h.xs, x)
	h.ys = append(h.ys, y)
	level := h.tossLevel()
	for layer := 0; layer < len(h.planes); layer++ {
		h.links[layer] = append(h.links[layer], nil)
		h.dot[layer] = append(h.dot[layer], -1)
	}
	for layer := level; layer >= 0; layer-- {
		h.dot[layer][p] = h.planes[layer].AddPoint(x, y, names[p:p+1], "dot")
	}
	if h.entry < 0 {
		h.entry = p
		h.top = level
		return p
	}

	h.far = make([]float64, len(h.xs))
	for i := range h.far {
		h.far[i] = -1.0
	}
	nearest := []int{h.entry}
	h.t.Pause() // the searches of an insertion are not shown; the query at the end is shown in full
	for layer := h.top; layer > level; layer-- {
		nearest = h.searchLayer(x, y, nearest, 1, layer)
	}
	h.t.Resume()
	for layer := min(level, h.top); layer >= 0; layer-- {
		h.t.Pause()
		nearest = h.searchLayer(x, y, nearest, h.efConstruction, layer)
		h.t.Resume()
		for i := 0; i < h.m && i < len(nearest); i++ {
			h.connect(p, nearest[i], layer)
		}
	}
	if level > h.top {
		h.entry = p
		h.top = level
	}
	return p
}

// -- querying ------------------------------------------------------------------

// search returns the up to ef nearest points the index finds for the query, nearest first.
func (h *hnsw) search(qx, qy float64, ef int) []int {
	h.far = make([]float64, len(h.xs))
	for i := range h.far {
		h.far[i] = -1.0
	}
	h.measured = 0
	for layer := h.top; layer >= 0; layer-- {
		h.marker[layer] = h.planes[layer].AddPoint(qx, qy, "q", "diamond")
		h.planes[layer].Mark(h.marker[layer], "target")
	}
	nearest := []int{h.entry}
	for layer := h.top; layer > 0; layer-- {
		nearest = h.searchLayer(qx, qy, nearest, 1, layer)
	}
	return h.searchLayer(qx, qy, nearest, ef, 0)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "In the beam")
	t.Legend("active", "Following its links")
	t.Legend("visited", "Measured and passed over")
	t.Legend("path", "Answer")
	t.Legend("done", "True nearest, missed")
	t.Legend("target", "Query")
	index := newHnsw(t, input.Get("extent").Int(), input.Get("layers").Int(), input.Get("m").Int(),
		input.Get("ef_construction").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
	for _, point := range input.Get("points").Items() {
		index.insert(point.At(0).Float(), point.At(1).Float())
	}
	count := len(index.xs)
	t.Set("points", count)
	if index.entry < 0 {
		return
	}

	qx := input.Get("query").At(0).Float()
	qy := input.Get("query").At(1).Float()
	ef := input.Get("ef").Int()
	t.Set("ef", ef)
	found := index.search(qx, qy, ef)
	answer := found[0]
	index.planes[0].Mark(index.dot[0][answer], "path")

	// Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
	xs := index.xs
	ys := index.ys
	truth := answer
	for p := 0; p < count; p++ {
		dp := (xs[p]-qx)*(xs[p]-qx) + (ys[p]-qy)*(ys[p]-qy)
		dt := (xs[truth]-qx)*(xs[truth]-qx) + (ys[truth]-qy)*(ys[truth]-qy)
		if dp < dt {
			truth = p
		}
	}
	t.Set("brute force measures", count)
	if truth == answer {
		t.Note(names[answer:answer+1] + " is the true nearest neighbour, found after measuring " +
			strconv.Itoa(index.measured) + " of " + strconv.Itoa(count) + " points")
	} else {
		index.planes[0].Mark(index.dot[0][truth], "done")
		t.Note("The search settled on " + names[answer:answer+1] + ", but " + names[truth:truth+1] +
			" is nearer: no link led from the beam to it")
	}
}
