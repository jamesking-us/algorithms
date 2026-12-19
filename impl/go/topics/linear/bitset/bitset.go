// Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
// testing touch one bit; union, intersection and difference combine a whole word at a time.
package bitset

import (
	"algoviz"
	"math/bits"
	"slices"
	"strconv"
	"strings"
)

const (
	word  = 8    // bits per word: 64 on a real machine, 8 here so that every bit fits on screen
	value = word // the table's last column holds each word as a number
)

var names = []string{"A", "B", "C"}

// bitset holds three sets of the integers 0 to universe-1: A, B and C, the result of combining
// A and B.
//
// Each set is words rows of the table, one per word. Element x lives in word x / word, at bit
// x % word; the row shows the word's bits, the highest on the left, and then the word as a number.
type bitset struct {
	t      *algoviz.Tracer
	words  int
	table  *algoviz.Grid
	marked [][2]int // {row, column} of each cell marked since the last clear
}

func newBitset(t *algoviz.Tracer, universe int, a, b []int) *bitset {
	s := &bitset{t: t, words: (universe + word - 1) / word}
	// The starting words, worked out before the table is drawn.
	start := make([]int, 3*s.words)
	for _, x := range a {
		start[s.rowOf(0, x/word)] |= 1 << (x % word)
	}
	for _, x := range b {
		start[s.rowOf(1, x/word)] |= 1 << (x % word)
	}
	var values []string
	for _, w := range start {
		var cells []string
		for bit := word - 1; bit >= 0; bit-- {
			if (w>>bit)&1 == 1 {
				cells = append(cells, "1")
			} else {
				cells = append(cells, "null")
			}
		}
		cells = append(cells, strconv.Itoa(w))
		values = append(values, "["+strings.Join(cells, ", ")+"]")
	}
	var rows []string
	for _, name := range names {
		for w := 0; w < s.words; w++ {
			rows = append(rows, "\""+name+" word "+strconv.Itoa(w)+"\"")
		}
	}
	var columns []string
	for bit := word - 1; bit >= 0; bit-- {
		columns = append(columns, "\""+strconv.Itoa(bit)+"\"")
	}
	columns = append(columns, "\"value\"")
	s.table = t.Grid("bits", algoviz.MustParseJSON("{\"values\": ["+strings.Join(values, ", ")+"], \"row_labels\": ["+
		strings.Join(rows, ", ")+"], \"col_labels\": ["+strings.Join(columns, ", ")+"]}"))
	return s
}

func (s *bitset) rowOf(set, w int) int {
	return set*s.words + w
}

func column(bit int) int {
	return word - 1 - bit
}

// store writes a word back, and shows each bit that changed.
func (s *bitset) store(row, w int) {
	old := s.table.Value(row, value)
	s.table.Set(row, value, w)
	for bit := 0; bit < word; bit++ {
		mask := 1 << bit
		if old&mask != w&mask {
			if w&mask != 0 {
				s.table.Set(row, column(bit), 1)
			} else {
				s.table.Clear(row, column(bit))
			}
		}
	}
}

func (s *bitset) mark(row, bit int, state string) {
	s.table.Mark(row, column(bit), state)
	s.marked = append(s.marked, [2]int{row, column(bit)})
}

func (s *bitset) clearMarks() {
	for _, cell := range s.marked {
		s.table.Mark(cell[0], cell[1], "idle")
	}
	s.marked = s.marked[:0]
}

// add sets bit x % word of word x / word.
func (s *bitset) add(set, x int) {
	row := s.rowOf(set, x/word)
	w := s.table.Get(row, value)
	s.store(row, w|(1<<(x%word)))
	s.mark(row, x%word, "active")
}

// remove clears bit x % word of word x / word: AND with a mask that has every other bit set.
func (s *bitset) remove(set, x int) {
	row := s.rowOf(set, x/word)
	w := s.table.Get(row, value)
	s.store(row, w&^(1<<(x%word)))
	s.mark(row, x%word, "active")
}

// contains tests bit x % word of word x / word.
func (s *bitset) contains(set, x int) bool {
	row := s.rowOf(set, x/word)
	w := s.table.Get(row, value)
	found := (w>>(x%word))&1 == 1
	if found {
		s.mark(row, x%word, "path")
	} else {
		s.mark(row, x%word, "rejected")
	}
	return found
}

// combine sets C = A | B, A & B or A & ~B, one word at a time: a single instruction covers word
// elements.
func (s *bitset) combine(operation string) {
	for w := 0; w < s.words; w++ {
		a := s.table.Get(s.rowOf(0, w), value)
		b := s.table.Get(s.rowOf(1, w), value)
		var combined int
		switch operation {
		case "union":
			combined = a | b
		case "intersection":
			combined = a & b
		default:
			combined = a &^ b
		}
		s.store(s.rowOf(2, w), combined)
	}
}

// count returns the number of elements: in each word, it clears the lowest set bit until none
// is left.
func (s *bitset) count(set int) int {
	total := 0
	for w := 0; w < s.words; w++ {
		row := s.rowOf(set, w)
		x := s.table.Get(row, value)
		for x != 0 {
			bit := bits.TrailingZeros(uint(x)) // the number of zeros below the lowest set bit
			s.mark(row, bit, "done")
			x &= x - 1 // subtracting 1 turns the lowest set bit off and the zeros below it on
			total++
			s.t.Set("count", total)
		}
	}
	return total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Changed")
	t.Legend("path", "Present")
	t.Legend("rejected", "Absent")
	t.Legend("done", "Counted")
	sets := newBitset(t, input.Get("universe").Int(), input.Get("a").Ints(), input.Get("b").Ints())
	for _, operation := range input.Get("operations").Items() {
		sets.clearMarks()
		name := operation.At(0).Str()
		if name == "union" || name == "intersection" || name == "difference" {
			var symbol string
			switch name {
			case "union":
				symbol = "A | B"
			case "intersection":
				symbol = "A & B"
			default:
				symbol = "A & ~B"
			}
			t.Note("C = " + symbol + ": " + strconv.Itoa(sets.words) + " word operations")
			sets.combine(name)
			continue
		}
		setName := operation.At(1).Str()
		set := slices.Index(names, setName)
		if name == "add" {
			sets.add(set, operation.At(2).Int())
		} else if name == "remove" {
			sets.remove(set, operation.At(2).Int())
		} else if name == "contains" {
			x := operation.At(2).Int()
			found := sets.contains(set, x)
			not := "not "
			if found {
				not = ""
			}
			t.Note(strconv.Itoa(x) + " is " + not + "in " + setName)
		} else {
			total := sets.count(set)
			t.Note(setName + " has " + strconv.Itoa(total) + " elements")
		}
	}
}
