// Fractional cascading: search several sorted lists for the same value with one binary search,
// then a constant amount of work per list, by copying every second value of each list into the
// list above.
package fractionalcascading

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// level is one augmented list: the native values of its own list merged with every second value
// of the level below.
//
// values[p] is the value at position p; nativeValue[p] says whether it came from this level's own
// list. firstNative[p] is the index, in the level's own list, of the first native value at or
// after position p. bridge[p] is the position in the level below of the first promoted copy at or
// after p (or the end). Both have one more entry than values, for a search that runs off the end.
type level struct {
	values      []int
	nativeValue []bool
	source      []int // where a promoted copy came from in the level below; -1 for natives
	firstNative []int
	bridge      []int
	natives     int
}

func newLevel(own []int, below *level) *level {
	l := &level{}
	var promoted []int
	if below != nil {
		for s := 1; s < below.size(); s += 2 {
			promoted = append(promoted, s)
		}
	}
	i := 0
	j := 0
	for i < len(own) || j < len(promoted) {
		if j == len(promoted) || (i < len(own) && own[i] <= below.values[promoted[j]]) {
			l.values = append(l.values, own[i])
			l.nativeValue = append(l.nativeValue, true)
			l.source = append(l.source, -1)
			i++
		} else {
			l.values = append(l.values, below.values[promoted[j]])
			l.nativeValue = append(l.nativeValue, false)
			l.source = append(l.source, promoted[j])
			j++
		}
	}
	belowSize := 0
	if below != nil {
		belowSize = below.size()
	}
	count := 0
	copies := 0
	for p := 0; p <= len(l.values); p++ {
		l.firstNative = append(l.firstNative, count)
		l.bridge = append(l.bridge, min(2*copies+1, belowSize))
		if p < len(l.values) {
			if l.nativeValue[p] {
				count++
			} else {
				copies++
			}
		}
	}
	l.natives = count
	return l
}

func (l *level) size() int { return len(l.values) }

func (l *level) isNative(p int) bool { return l.nativeValue[p] }

// build returns the augmented lists, from the bottom up: the last list as it is, each one above
// merged with every second value of the one below.
func build(lists [][]int) []*level {
	var levels []*level
	var below *level
	for k := len(lists) - 1; k >= 0; k-- {
		below = newLevel(lists[k], below)
		levels = append(levels, below)
	}
	slices.Reverse(levels)
	return levels
}

// searchAll returns, for each list, the index of its first value >= x (its length if there is
// none).
func searchAll(levels []*level, g *algoviz.Graph, first []int, answers *algoviz.Grid, t *algoviz.Tracer,
	query, x int) []int {
	t.Set("x", x)
	found := make([]int, len(levels))
	var nodes [][2]int   // {level, position} of every node whose mark changed, to put back
	var bridges [][2]int // {level, position} of every bridge followed
	// One binary search, in the top augmented list only.
	top := levels[0]
	lo := 0
	hi := top.size()
	for lo < hi {
		mid := lo + (hi-lo)/2
		g.MarkNode(first[0]+mid, "active")
		if top.values[mid] < x {
			lo = mid + 1
		} else {
			hi = mid
		}
		g.MarkNode(first[0]+mid, base(top, mid))
	}
	p := lo
	for k := 0; k < len(levels); k++ {
		lv := levels[k]
		if k > 0 {
			// Follow the bridge down: the first value >= x in this level is at d or just before it.
			above := levels[k-1]
			d := above.bridge[p]
			if d < lv.size() {
				copy := bridgeFrom(above, p)
				g.MarkEdge(first[k-1]+copy, first[k]+d, "path")
				bridges = append(bridges, [2]int{k - 1, copy})
			}
			p = d
			if d > 0 {
				g.MarkNode(first[k]+d-1, "active")
				if lv.values[d-1] >= x {
					p = d - 1 // its mark changes again just below
				} else {
					g.MarkNode(first[k]+d-1, base(lv, d-1))
				}
			}
		}
		answer := lv.firstNative[p]
		found[k] = answer
		at := nativePosition(lv, answer)
		if p < lv.size() && p != at {
			g.MarkNode(first[k]+p, "pivot")
			nodes = append(nodes, [2]int{k, p})
		}
		if answer < lv.natives {
			g.MarkNode(first[k]+at, "path")
			nodes = append(nodes, [2]int{k, at})
			answers.Set(k, query, lv.values[at])
		} else {
			answers.SetText(k, query, "none")
		}
	}
	// Put the picture back for the next query.
	for _, bridge := range bridges {
		k := bridge[0]
		q := bridge[1]
		g.MarkEdge(first[k]+q, first[k+1]+levels[k].source[q], "tree")
	}
	for _, node := range nodes {
		g.MarkNode(first[node[0]]+node[1], base(levels[node[0]], node[1]))
	}
	return found
}

// base is the mark a node has between queries: promoted copies stand out, native values do not.
func base(l *level, p int) string {
	if l.isNative(p) {
		return "idle"
	}
	return "frontier"
}

// bridgeFrom returns the position of the first promoted copy at or after p.
func bridgeFrom(l *level, p int) int {
	for l.isNative(p) {
		p++
	}
	return p
}

// nativePosition returns the position in the augmented list of the native value with this index
// in the level's own list.
func nativePosition(l *level, index int) int {
	for p := 0; p < l.size(); p++ {
		if l.isNative(p) {
			if index == 0 {
				return p
			}
			index--
		}
	}
	return l.size()
}

func formatFloat(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

// graphSpec lays out each augmented list as a row of nodes, top to bottom, joined left to right;
// each promoted copy joined by a bridge to the value it copies in the row below.
func graphSpec(levels []*level) algoviz.JSON {
	widest := 0
	for _, l := range levels {
		widest = max(widest, l.size())
	}
	var nodes []string
	var edges []string
	first := 0
	for k := 0; k < len(levels); k++ {
		size := levels[k].size()
		for p := 0; p < size; p++ {
			x := (float64(p) + 0.5 + float64(widest-size)/2.0) / float64(widest)
			y := 0.1 + 0.8*float64(k)/float64(max(1, len(levels)-1))
			nodes = append(nodes, "{\"label\": \""+strconv.Itoa(levels[k].values[p])+"\", \"x\": "+
				formatFloat(x)+", \"y\": "+formatFloat(y)+"}")
			if p > 0 {
				edges = append(edges, "["+strconv.Itoa(first+p-1)+", "+strconv.Itoa(first+p)+", 1]")
			}
		}
		if k > 0 {
			above := levels[k-1]
			aboveFirst := first - above.size()
			for q := 0; q < above.size(); q++ {
				source := above.source[q]
				if source >= 0 {
					edges = append(edges, "["+strconv.Itoa(aboveFirst+q)+", "+strconv.Itoa(first+source)+", 1]")
				}
			}
		}
		first += size
	}
	return algoviz.MustParseJSON("{\"directed\": false, \"nodes\": [" + strings.Join(nodes, ", ") +
		"], \"edges\": [" + strings.Join(edges, ", ") + "]}")
}

// search returns, for each query x, the index in each list of its first value >= x.
func search(lists [][]int, queries []int, t *algoviz.Tracer) [][]int {
	levels := build(lists)
	t.Legend("frontier", "Promoted copy")
	t.Legend("tree", "Bridge")
	t.Legend("pivot", "First value >= x")
	t.Legend("path", "Answer")
	g := t.Graph("lists", graphSpec(levels))
	first := make([]int, len(levels))
	total := 0
	for k := 0; k < len(levels); k++ {
		first[k] = total
		total += levels[k].size()
	}
	var rows []string
	for k := 0; k < len(lists); k++ {
		rows = append(rows, "list "+strconv.Itoa(k+1))
	}
	var cols []string
	for _, x := range queries {
		cols = append(cols, "x = "+strconv.Itoa(x))
	}
	answers := t.Table("answers", rows, cols)
	// Show how the structure was built, bottom up.
	count := len(levels)
	t.Note("Row " + strconv.Itoa(count) + " is list " + strconv.Itoa(count) +
		" as it is; each row above adds copies of every second value below it")
	for k := count - 2; k >= 0; k-- {
		t.Note("Row " + strconv.Itoa(k+1) + ": list " + strconv.Itoa(k+1) +
			" merged with every second value of row " + strconv.Itoa(k+2))
		l := levels[k]
		for q := 0; q < l.size(); q++ {
			source := l.source[q]
			if source >= 0 {
				g.MarkNode(first[k]+q, "frontier")
				g.MarkEdge(first[k]+q, first[k+1]+source, "tree")
			}
		}
	}
	results := make([][]int, len(queries))
	for query, x := range queries {
		t.Note("Find the first value >= " + strconv.Itoa(x) +
			" in every list: binary search the top row, then follow bridges down")
		results[query] = searchAll(levels, g, first, answers, t, query, x)
	}
	return results
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := input.Get("lists").Items()
	lists := make([][]int, len(items))
	for k, item := range items {
		lists[k] = item.Ints()
	}
	search(lists, input.Get("queries").Ints(), t)
}
