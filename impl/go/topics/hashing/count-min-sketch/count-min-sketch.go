// A Count-Min sketch: a small table of counters that says how often each item of a stream
// has occurred, never too low and seldom much too high, without storing the items.
package countminsketch

import (
	"algoviz"
	"strconv"
	"strings"
)

const prime = 2147483647 // 2^31 - 1

// Row r hashes with ((a[r] * code + b[r]) mod prime) mod columns: a different function for each
// row. The products stay below 2^63.
var (
	a = []int{742938285, 950706376, 1226874159, 62089911}
	b = []int{11, 23, 37, 59}
)

// sketch counts the items of a stream, in rows of counters. At most four rows.
type sketch struct {
	t        *algoviz.Tracer
	rows     int
	columns  int
	counters *algoviz.Grid
	touched  []int // the columns marked for the last item, one in each row
}

func newSketch(t *algoviz.Tracer, rows, columns int) *sketch {
	var rowNames []string
	for row := 0; row < rows; row++ {
		rowNames = append(rowNames, "h"+strconv.Itoa(row+1))
	}
	var columnNames []string
	for column := 0; column < columns; column++ {
		columnNames = append(columnNames, strconv.Itoa(column))
	}
	counters := t.Table("counters", rowNames, columnNames) // an empty cell is a counter at zero
	return &sketch{t: t, rows: rows, columns: columns, counters: counters}
}

// codeOf is a number computed from every letter of the word, in order.
func codeOf(word string) int {
	h := 0
	for i := 0; i < len(word); i++ {
		h = (h*31 + int(word[i])) & 0x7FFFFFFF // keep 31 bits: the same in every language
	}
	return h
}

// column is the hash function of a row: which of the row's counters belongs to the word.
func (s *sketch) column(row int, word string) int {
	return ((a[row]*codeOf(word) + b[row]) % prime) % s.columns
}

// locate hashes the word once for each row and marks its counter in every row.
func (s *sketch) locate(word string) []int {
	for row, column := range s.touched {
		s.counters.Mark(row, column, "idle")
	}
	s.touched = make([]int, s.rows)
	listed := make([]string, s.rows)
	for row := 0; row < s.rows; row++ {
		s.touched[row] = s.column(row, word)
		listed[row] = strconv.Itoa(s.touched[row])
	}
	s.t.Set("hash", word+": columns "+strings.Join(listed, ", "))
	for row := 0; row < s.rows; row++ {
		s.counters.Mark(row, s.touched[row], "active")
	}
	return s.touched
}

// add counts one more occurrence of the word: it adds one to its counter in every row.
func (s *sketch) add(word string) {
	columns := s.locate(word)
	for row := 0; row < s.rows; row++ {
		s.counters.Set(row, columns[row], s.counters.Value(row, columns[row])+1)
	}
}

// estimate is how often the word was added: the smallest of its counters. Never less than the truth.
func (s *sketch) estimate(word string) int {
	columns := s.locate(word)
	smallest := s.counters.Get(0, columns[0])
	seen := strconv.Itoa(smallest)
	for row := 1; row < s.rows; row++ {
		count := s.counters.Get(row, columns[row])
		seen += ", " + strconv.Itoa(count)
		if count < smallest {
			smallest = count
		}
	}
	s.t.Set("estimate", "min("+seen+") = "+strconv.Itoa(smallest))
	return smallest
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sk := newSketch(t, input.Get("rows").Int(), input.Get("columns").Int())
	truth := map[string]int{} // the exact counts, which the sketch exists to avoid storing
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		word := operation.At(1).Str()
		switch name {
		case "add":
			sk.add(word)
			truth[word]++
		case "estimate":
			estimate := sk.estimate(word)
			count := truth[word]
			if estimate == count {
				t.Note(word + ": the estimate is " + strconv.Itoa(estimate) + " and the true count is " + strconv.Itoa(count) + ": exact")
			} else {
				t.Note(word + ": the estimate is " + strconv.Itoa(estimate) + " and the true count is " + strconv.Itoa(count) + ": " +
					strconv.Itoa(estimate-count) + " too high")
			}
		}
	}
}
