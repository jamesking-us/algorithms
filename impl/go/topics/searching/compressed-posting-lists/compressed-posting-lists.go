// Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
// gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
// intersected by merging, or by galloping through the long one when the other is short. Last, the
// first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
// array of offsets or as a bitmap, as Roaring bitmaps do.
package compressedpostinglists

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const idRow, gapRow, vbyteRow, gammaRow = 0, 1, 2, 3 // the rows of a posting list's table
const kindColumn, bitsColumn = 0, 1                  // the first columns of the containers table; offsets or bitmap bits follow
const window = 24                                    // the stream shows only its last bits, so that a long list stays readable

// vbyteBits sizes a gap in variable-byte: seven bits of the number per byte, the eighth says
// whether another byte follows.
func vbyteBits(gap int) int {
	size := 8
	for gap >= 128 {
		gap /= 128
		size += 8
	}
	return size
}

// gammaCode writes a gap in Elias gamma: the number in binary, after as many 0s as it has digits
// after the first.
func gammaCode(gap int) string {
	digits := ""
	for gap > 0 {
		digits = strconv.Itoa(gap%2) + digits
		gap /= 2
	}
	return strings.Repeat("0", len(digits)-1) + digits
}

// postingTable makes a table with the ids in its first row; the gaps and their code sizes are
// filled in by encode.
func postingTable(word string, ids []int, t *algoviz.Tracer) *algoviz.Grid {
	var first, empty, columns strings.Builder
	for i := range ids {
		comma := ""
		if i > 0 {
			comma = ", "
		}
		first.WriteString(comma + strconv.Itoa(ids[i]))
		empty.WriteString(comma + "null")
		columns.WriteString(comma + "\"" + strconv.Itoa(i) + "\"")
	}
	row := "[" + empty.String() + "]"
	return t.Grid(word, algoviz.MustParseJSON("{\"values\": [["+first.String()+"], "+row+", "+row+", "+row+"], "+
		"\"row_labels\": [\"id\", \"gap\", \"vbyte bits\", \"gamma bits\"], \"col_labels\": ["+columns.String()+"]}"))
}

// encode writes each id as its gap from the one before, and sizes the gap in both codes.
func encode(word string, table *algoviz.Grid, stream *algoviz.Text, t *algoviz.Tracer) {
	stream.Clear()
	previous := 0
	vbyte := 0
	gamma := 0
	for i := 0; i < table.Cols(); i++ {
		doc := table.Get(idRow, i)
		gap := doc - previous
		previous = doc
		table.Set(gapRow, i, gap)
		table.Set(vbyteRow, i, vbyteBits(gap))
		code := gammaCode(gap)
		table.Set(gammaRow, i, len(code))
		overflow := min(stream.Len(), stream.Len()+len(code)-window)
		if overflow > 0 {
			stream.Remove(0, overflow) // the oldest bits scroll off the front
		}
		stream.Append(code)
		vbyte += vbyteBits(gap)
		gamma += len(code)
	}
	t.Note(word + ": " + strconv.Itoa(table.Cols()) + " ids take " + strconv.Itoa(32*table.Cols()) +
		" bits as 32-bit numbers, " + strconv.Itoa(vbyte) + " as variable bytes, " + strconv.Itoa(gamma) +
		" in Elias gamma")
}

// merge walks both lists together, always advancing the one with the smaller id.
func merge(a, b *algoviz.Grid, t *algoviz.Tracer) []int {
	var found []int
	comparisons := 0
	i := 0
	j := 0
	for i < a.Cols() && j < b.Cols() {
		x := a.Get(idRow, i)
		y := b.Get(idRow, j)
		comparisons++
		t.Set("comparisons", comparisons)
		if x == y {
			a.Mark(idRow, i, "target")
			b.Mark(idRow, j, "target")
			found = append(found, x)
			i++
			j++
		} else if x < y {
			i++
		} else {
			j++
		}
	}
	t.Note("Merging: " + strconv.Itoa(comparisons) + " comparisons, at most one per id of the two lists")
	return found
}

// gallop looks ahead in the long list 1, 2, 4, 8 ... places for each id of the short list, then
// binary searches.
func gallop(longList, shortList *algoviz.Grid, t *algoviz.Tracer) []int {
	var found []int
	probes := 0
	lo := 0 // everything in the long list before lo is smaller than the ids still to find
	n := longList.Cols()
	for j := 0; j < shortList.Cols(); j++ {
		y := shortList.Get(idRow, j)
		below := lo - 1 // the last position known to hold an id smaller than y
		step := 1
		high := n // the first position known to hold an id of at least y, or n
		for lo+step-1 < n {
			probe := lo + step - 1
			probes++
			longList.Mark(idRow, probe, "visited")
			if longList.Get(idRow, probe) >= y {
				high = probe
				break
			}
			below = probe
			step *= 2
		}
		left := below + 1
		right := high
		for left < right {
			middle := (left + right) / 2
			probes++
			longList.Mark(idRow, middle, "visited")
			if longList.Get(idRow, middle) >= y {
				right = middle
			} else {
				left = middle + 1
			}
		}
		t.Set("probes", probes)
		if left < n && longList.Value(idRow, left) == y {
			longList.Mark(idRow, left, "target")
			found = append(found, y)
			lo = left + 1
		} else {
			lo = left
		}
	}
	t.Note("Galloping: " + strconv.Itoa(probes) + " probes of the long list")
	return found
}

// containers splits the ids into blocks of 2^b and stores each block as an array of offsets or as
// a bitmap.
func containers(word string, table *algoviz.Grid, blockBits int, t *algoviz.Tracer) {
	size := 1 << blockBits
	columns := []string{"kind", "bits"}
	for offset := 0; offset < size; offset++ {
		columns = append(columns, strconv.Itoa(offset))
	}
	store := t.Table(word+" containers", []string{}, columns)
	total := 0
	i := 0
	for i < table.Cols() {
		block := table.Value(idRow, i) / size
		var members []int
		for i < table.Cols() && table.Value(idRow, i)/size == block {
			members = append(members, table.Value(idRow, i)%size)
			i++
		}
		row := store.AddRow(strconv.Itoa(block*size) + "-" + strconv.Itoa(block*size+size-1))
		// An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
		if len(members)*blockBits <= size {
			store.SetText(row, kindColumn, "array")
			store.Set(row, bitsColumn, len(members)*blockBits)
			for k := range members {
				store.Set(row, bitsColumn+1+k, members[k])
			}
			total += len(members) * blockBits
		} else {
			store.SetText(row, kindColumn, "bitmap")
			store.Set(row, bitsColumn, size)
			for _, offset := range members {
				store.Set(row, bitsColumn+1+offset, 1)
			}
			total += size
		}
	}
	t.Note(strconv.Itoa(store.Rows()) + " containers hold the " + strconv.Itoa(table.Cols()) + " ids of " + word +
		" in " + strconv.Itoa(total) + " bits")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "In both")
	t.Legend("visited", "Probed")
	first := input.Get("lists").At(0)
	second := input.Get("lists").At(1)
	firstWord := first.Get("word").Str()
	secondWord := second.Get("word").Str()
	a := postingTable(firstWord, first.Get("ids").Ints(), t)
	b := postingTable(secondWord, second.Get("ids").Ints(), t)
	stream := t.Text("gamma stream", "")
	encode(firstWord, a, stream, t)
	encode(secondWord, b, stream, t)
	found := merge(a, b, t)
	longList, shortList := a, b
	if a.Cols() < b.Cols() {
		longList, shortList = b, a
	}
	again := gallop(longList, shortList, t)
	if !slices.Equal(again, found) {
		panic("galloping and merging disagree")
	}
	var shown []string
	for _, doc := range found {
		shown = append(shown, strconv.Itoa(doc))
	}
	if len(found) == 0 {
		t.Set("in both", "none")
	} else {
		t.Set("in both", strings.Join(shown, ", "))
	}
	containers(firstWord, a, input.Get("block_bits").Int(), t)
}
