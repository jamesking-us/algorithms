// A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma).
package wavelettree

import (
	"strconv"

	"algoviz"
)

// ordinal writes 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
func ordinal(k int) string {
	if k%100 >= 11 && k%100 <= 13 {
		return strconv.Itoa(k) + "th"
	}
	switch k % 10 {
	case 1:
		return strconv.Itoa(k) + "st"
	case 2:
		return strconv.Itoa(k) + "nd"
	case 3:
		return strconv.Itoa(k) + "rd"
	default:
		return strconv.Itoa(k) + "th"
	}
}

func rowLabels(levels int) []string {
	var rows []string
	for d := 0; d < levels; d++ {
		number := strconv.Itoa(d)
		rows = append(rows, "level "+number, "bits "+number, "ones "+number)
	}
	rows = append(rows, "level "+strconv.Itoa(levels))
	return rows
}

func columnLabels(n int) []string {
	var cols []string
	for i := 0; i <= n; i++ {
		cols = append(cols, strconv.Itoa(i))
	}
	return cols
}

// tree is a wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.
//
// Level 0 is the sequence. A node splits its values by one bit, the most significant first:
// bit 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out
// level by level, every node is a contiguous stretch of its level, with the left child's
// values first. Row "bits d" holds each value's bit at level d, and "ones d" counts the ones in
// "bits d" before each position, so that the ones in any stretch take two reads.
type tree struct {
	t      *algoviz.Tracer
	n      int
	levels int
	table  *algoviz.Grid
	marked [][2]int // cells the last query marked
}

func newTree(t *algoviz.Tracer, sigma int, values []int) *tree {
	tr := &tree{t: t, n: len(values), levels: levelsFor(sigma)}
	tr.table = t.Table("levels", rowLabels(tr.levels), columnLabels(tr.n))
	tr.build(values)
	return tr
}

// kthSmallest returns the k-th smallest (k from 1) of values[lo..hi]: go left if the range has
// at least k zeros.
func (tr *tree) kthSmallest(lo, hi, k int) int {
	tr.clearMarks()
	tr.t.Note("The " + ordinal(k) + " smallest of positions " + strconv.Itoa(lo) + " to " + strconv.Itoa(hi))
	l := lo
	r := hi + 1 // the range, as positions start <= l <= r <= end in the current node
	start := 0
	end := tr.n
	value := 0
	for d := 0; d < tr.levels; d++ {
		tr.markRange(d, l, r, "active")
		onesStart := tr.table.Get(ones(d), start)
		onesL := tr.table.Get(ones(d), l)
		onesR := tr.table.Get(ones(d), r)
		onesEnd := tr.table.Get(ones(d), end)
		zerosHere := (r - l) - (onesR - onesL)
		zerosNode := (end - start) - (onesEnd - onesStart)
		lvl := "Level " + strconv.Itoa(d) + ": " + strconv.Itoa(zerosHere) +
			" of the range have bit 0, and k = " + strconv.Itoa(k)
		if k <= zerosHere {
			tr.t.Note(lvl + " ≤ " + strconv.Itoa(zerosHere) + ": go left")
			l = start + (l - start) - (onesL - onesStart) // zeros before l in the node
			r = l + zerosHere
			end = start + zerosNode
		} else {
			tr.t.Note(lvl + " > " + strconv.Itoa(zerosHere) + ": skip them and go right")
			k -= zerosHere                              // the zeros are all smaller
			l = start + zerosNode + (onesL - onesStart) // ones before l in the node
			r = l + (onesR - onesL)
			start += zerosNode
			value |= 1 << (tr.levels - 1 - d)
		}
		tr.t.Set("k", k)
	}
	tr.markRange(tr.levels, l, r, "path")
	tr.t.Set("answer", value)
	return value
}

// rank returns how many times c occurs in values[lo..hi]: follow c's bits down, keeping the
// part of the range that matches.
func (tr *tree) rank(c, lo, hi int) int {
	tr.clearMarks()
	tr.t.Note("How many " + strconv.Itoa(c) + "s in positions " + strconv.Itoa(lo) + " to " + strconv.Itoa(hi))
	l := lo
	r := hi + 1
	start := 0
	end := tr.n
	for d := 0; d < tr.levels; d++ {
		tr.markRange(d, l, r, "active")
		bit := (c >> (tr.levels - 1 - d)) & 1
		onesStart := tr.table.Get(ones(d), start)
		onesL := tr.table.Get(ones(d), l)
		onesR := tr.table.Get(ones(d), r)
		onesEnd := tr.table.Get(ones(d), end)
		zerosNode := (end - start) - (onesEnd - onesStart)
		tr.t.Note("Bit " + strconv.Itoa(tr.levels-1-d) + " of " + strconv.Itoa(c) + " is " + strconv.Itoa(bit) +
			": keep the part of the range with bit " + strconv.Itoa(bit))
		if bit == 0 {
			l = start + (l - start) - (onesL - onesStart)
			r = start + (r - start) - (onesR - onesStart)
			end = start + zerosNode
		} else {
			l = start + zerosNode + (onesL - onesStart)
			r = start + zerosNode + (onesR - onesStart)
			start += zerosNode
		}
		tr.t.Set("count", r-l)
	}
	tr.markRange(tr.levels, l, r, "path")
	tr.t.Set("answer", r-l)
	return r - l
}

func levelsFor(sigma int) int {
	levels := 0
	for (1 << levels) < sigma {
		levels++
	}
	return levels
}

func level(d int) int { return 3 * d }
func bits(d int) int  { return 3*d + 1 }
func ones(d int) int  { return 3*d + 2 }

func (tr *tree) build(values []int) {
	tr.t.Note("Level 0 is the sequence itself")
	for i := 0; i < tr.n; i++ {
		tr.table.Set(level(0), i, values[i])
	}
	nodes := [][2]int{{0, tr.n}}
	for d := 0; d < tr.levels; d++ {
		shift := tr.levels - 1 - d
		tr.t.Note("Level " + strconv.Itoa(d) + ": bit " + strconv.Itoa(shift) + " of each value; 0 goes left, 1 goes right")
		tr.table.Set(ones(d), 0, 0)
		count := 0
		for i := 0; i < tr.n; i++ {
			value := tr.table.Get(level(d), i)
			bit := (value >> shift) & 1
			tr.table.Set(bits(d), i, bit)
			count += bit
			tr.table.Set(ones(d), i+1, count)
		}
		// Each node passes its 0s, then its 1s, to the next level, each group in its order.
		var children [][2]int
		for _, node := range nodes {
			start, end := node[0], node[1]
			at := start
			for want := 0; want <= 1; want++ {
				first := at
				for i := start; i < end; i++ {
					if tr.table.Value(bits(d), i) == want {
						tr.table.Set(level(d+1), at, tr.table.Value(level(d), i))
						at++
					}
				}
				children = append(children, [2]int{first, at})
			}
		}
		nodes = children
	}
	tr.t.Note("Level " + strconv.Itoa(tr.levels) + " holds the values in sorted order")
}

// markRange marks positions l..r-1 of level d: where the query's values are at this level.
func (tr *tree) markRange(d, l, r int, state string) {
	for i := l; i < r; i++ {
		tr.table.Mark(level(d), i, state)
		tr.marked = append(tr.marked, [2]int{level(d), i})
	}
}

func (tr *tree) clearMarks() {
	for _, cell := range tr.marked {
		tr.table.Mark(cell[0], cell[1], "idle")
	}
	tr.marked = tr.marked[:0]
}

func apply(tr *tree, operation algoviz.JSON) {
	switch operation.At(0).Str() {
	case "kth_smallest":
		tr.kthSmallest(operation.At(1).Int(), operation.At(2).Int(), operation.At(3).Int())
	case "rank":
		tr.rank(operation.At(1).Int(), operation.At(2).Int(), operation.At(3).Int())
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t, input.Get("sigma").Int(), input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		apply(tr, operation)
	}
}
