// Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
// holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
// other item is kept, from a random first position, and the kept items move up a level with double
// the weight. The median or the 99th percentile is then read off the weighted items in order.
//
// Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
// bound on the rank error that holds for every stream; the random offsets make most errors cancel.
package streamingquantiles

import (
	"cmp"
	"fmt"
	"slices"
	"strconv"

	"algoviz"
)

// item is one stored item: its value and its point on the plane.
type item struct {
	value int
	point int
}

type weighted struct {
	value  int
	weight int
	point  int
}

// sketch holds levels of at most k items; an item at level h weighs 2^h. k is even.
type sketch struct {
	k             int
	plane         *algoviz.Plane
	prng          *algoviz.Prng
	randomOffsets bool
	t             *algoviz.Tracer
	levels        [][]item // each item: (value, point on the plane)
	bound         int      // the most any rank can be off by: the weight of every compaction so far
}

func newSketch(k int, plane *algoviz.Plane, prng *algoviz.Prng, randomOffsets bool, t *algoviz.Tracer) *sketch {
	return &sketch{k: k, plane: plane, prng: prng, randomOffsets: randomOffsets, t: t, levels: make([][]item, 1)}
}

func (s *sketch) size() int {
	count := 0
	for _, level := range s.levels {
		count += len(level)
	}
	return count
}

func (s *sketch) insert(value int) {
	point := s.plane.Add(float64(value), 0.0)
	s.levels[0] = append(s.levels[0], item{value, point})
	h := 0
	for len(s.levels[h]) >= s.k {
		s.compact(h)
		h++
	}
}

// compact sorts a full level, keeps every other item from a random start and moves those up a level.
func (s *sketch) compact(h int) {
	items := slices.Clone(s.levels[h])
	// by value, ties by point: the same order in every language
	slices.SortFunc(items, func(a, b item) int {
		return cmp.Or(cmp.Compare(a.value, b.value), cmp.Compare(a.point, b.point))
	})
	offset := 0
	if s.randomOffsets {
		offset = s.prng.NextInt(2)
	}
	var kept []item
	var dropped []int
	for i := offset; i < len(items); i += 2 {
		kept = append(kept, items[i])
	}
	for i := 1 - offset; i < len(items); i += 2 {
		dropped = append(dropped, items[i].point)
	}
	s.t.Set("compaction", fmt.Sprintf("level %d: keep positions %d, %d, %d, ...", h, offset, offset+2, offset+4))
	s.plane.MarkAll(dropped, "rejected")
	s.plane.RemoveAll(dropped)
	if h+1 == len(s.levels) {
		s.levels = append(s.levels, nil)
	}
	for _, it := range kept {
		s.plane.Move(it.point, float64(it.value), float64(h)+1.0)
	}
	s.levels[h] = nil
	s.levels[h+1] = append(s.levels[h+1], kept...)
	s.bound += 1 << h
	s.t.Set("rank error bound", s.bound)
}

// weighted returns every stored item as (value, weight, point), in order of value; ties by
// level, then point.
func (s *sketch) weighted() []weighted {
	type entry struct{ value, h, point int }
	var items []entry
	for h, level := range s.levels {
		for _, it := range level {
			items = append(items, entry{it.value, h, it.point})
		}
	}
	slices.SortFunc(items, func(a, b entry) int {
		return cmp.Or(cmp.Compare(a.value, b.value), cmp.Compare(a.h, b.h), cmp.Compare(a.point, b.point))
	})
	var out []weighted
	for _, e := range items {
		out = append(out, weighted{e.value, 1 << e.h, e.point})
	}
	return out
}

// rank is the estimated number of stream items at or below the value.
func (s *sketch) rank(value int) int {
	total := 0
	for _, it := range s.weighted() {
		if it.value <= value {
			total += it.weight
		}
	}
	return total
}

// quantile returns the first stored item whose weighted rank reaches percent% of n, and its point.
func (s *sketch) quantile(percent, n int) (int, int) {
	total := 0
	for _, it := range s.weighted() {
		total += it.weight
		if total*100 >= percent*n {
			return it.value, it.point
		}
	}
	panic("the weights add up to less than n")
}

// topLevel is the highest level n items can reach: level h appears once k items of weight
// 2^(h-1) have been seen.
func topLevel(k, n int) int {
	h := 0
	for k*(1<<h) <= n {
		h++
	}
	return h
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	k := input.Get("k").Int()
	stream := input.Get("stream").Ints()
	n := len(stream)
	t.Legend("rejected", "Discarded")
	t.Legend("path", "Sketch answer")
	t.Legend("target", "Exact answer")
	levels := topLevel(k, n)
	top := float64(levels) + 0.5
	plane := t.Plane("sketch", algoviz.MustParseJSON(`{"x_min": 0, "x_max": 1000, "y_min": -0.5, "y_max": `+
		strconv.FormatFloat(top, 'g', -1, 64)+`, "x_label": "value", "y_label": "level"}`))
	memory := t.Plot("memory", []string{"stream", "sketch"}, "items seen", "items stored", algoviz.Steps("sketch"))
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	sk := newSketch(k, plane, prng, input.Get("random_offsets").Bool(), t)
	var seen []int // the whole stream, which the sketch exists to avoid keeping: for comparison only
	for _, value := range stream {
		sk.insert(value)
		seen = append(seen, value)
		count := len(seen)
		memory.Add("stream", float64(count), float64(count))
		memory.Add("sketch", float64(count), float64(sk.size()))
	}

	ordered := slices.Clone(seen)
	slices.Sort(ordered)
	for _, percent := range input.Get("queries").Ints() {
		value, point := sk.quantile(percent, n)
		exact := ordered[(percent*n+99)/100-1]
		left := float64(value)
		right := float64(exact)
		plane.Path("sketch answer", [][2]float64{{left, -0.5}, {left, top}}, false, "path")
		plane.Path("exact answer", [][2]float64{{right, -0.5}, {right, top}}, false, "target")
		plane.Probe(point)
		estimated := sk.rank(value)
		trueRank := 0
		for _, v := range seen {
			if v <= value {
				trueRank++
			}
		}
		t.Note(fmt.Sprintf("p%d: the sketch says %d, exactly it is %d. Rank of %d: %d in the sketch, %d in the stream, off by %d (bound %d)",
			percent, value, exact, value, estimated, trueRank, abs(estimated-trueRank), sk.bound))
	}
	t.Note(fmt.Sprintf("%d items seen, %d stored", n, sk.size()))
}
