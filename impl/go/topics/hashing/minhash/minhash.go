// MinHash: estimate how alike two documents are from a short signature of each. For every
// hash function a signature keeps the smallest hash of the document's shingles, and two
// documents agree on it with probability equal to their Jaccard similarity.
package minhash

import (
	"algoviz"
	"slices"
	"strconv"
)

const (
	prime = 1009 // hash values run from 0 to 1008
	names = "ABCDEFGH"
)

// minhash holds signatures of several documents: column d of the table is the signature of
// document d.
type minhash struct {
	t          *algoviz.Tracer
	width      int
	hashes     int
	texts      []*algoviz.Text
	signatures *algoviz.Grid
}

func newMinhash(t *algoviz.Tracer, documents []string, width, hashes int) *minhash {
	m := &minhash{t: t, width: width, hashes: hashes}
	for d, document := range documents {
		m.texts = append(m.texts, t.Text("document "+name(d), document))
	}
	var rows []string
	for row := 0; row < hashes; row++ {
		rows = append(rows, "h"+strconv.Itoa(row+1))
	}
	var columns []string
	for d := range documents {
		columns = append(columns, name(d))
	}
	m.signatures = t.Table("signatures", rows, columns)
	t.Legend("done", "Agree")
	t.Legend("rejected", "Differ")
	return m
}

func name(d int) string {
	return names[d : d+1]
}

// shingleCode is a distinct number for every shingle: its characters as digits in base 128.
func shingleCode(text string) int {
	code := 0
	for k := 0; k < len(text); k++ {
		code = code*128 + int(text[k])
	}
	return code
}

// hashValue is hash function number row: (a * code + b) mod 1009, with a and b fixed by a formula.
func hashValue(row, code int) int {
	a := 211 * (row + 1) % prime
	b := (97*(row+1) + 13) % prime
	return (a*code + b) % prime
}

// shingleSet is every run of width consecutive characters, each once, in order of first appearance.
func shingleSet(text string, width int) []string {
	var found []string
	for start := 0; start+width <= len(text); start++ {
		shingle := text[start : start+width]
		if !slices.Contains(found, shingle) {
			found = append(found, shingle)
		}
	}
	return found
}

// jaccard is the exact Jaccard similarity of two documents' shingle sets, as shared and together.
func jaccard(first, second string, width int) (shared, together int) {
	a := shingleSet(first, width)
	b := shingleSet(second, width)
	for _, shingle := range a {
		if slices.Contains(b, shingle) {
			shared++
		}
	}
	return shared, len(a) + len(b) - shared
}

// percent is numerator / denominator as a whole percentage, rounded half up, in integer arithmetic.
func percent(numerator, denominator int) int {
	return (200*numerator + denominator) / (2 * denominator)
}

// sign fills column d: for each hash function, the smallest hash over the document's shingles.
func (m *minhash) sign(d int) {
	text := m.texts[d]
	for start := 0; start < text.Len()-m.width+1; start++ {
		text.Range("shingle", start, start+m.width-1)
		shingle := text.String()[start : start+m.width]
		values := make([]int, m.hashes)
		shown := "\"" + shingle + "\": "
		for row := 0; row < m.hashes; row++ {
			values[row] = hashValue(row, shingleCode(shingle))
			if row > 0 {
				shown += ", "
			}
			shown += strconv.Itoa(values[row])
		}
		m.t.Set("hashes", shown)
		for row := 0; row < m.hashes; row++ {
			if start == 0 {
				m.signatures.Set(row, d, values[row])
			} else if values[row] < m.signatures.Get(row, d) {
				m.signatures.Set(row, d, values[row])
			}
		}
	}
	text.Range("shingle", 1, 0)
}

// compare returns in how many rows the two signatures agree. It marks each pair of cells.
func (m *minhash) compare(first, second int) int {
	agree := 0
	for row := 0; row < m.hashes; row++ {
		left := m.signatures.Get(row, first)
		right := m.signatures.Get(row, second)
		state := "rejected"
		if left == right {
			state = "done"
		}
		m.signatures.Mark(row, first, state)
		m.signatures.Mark(row, second, state)
		if left == right {
			agree++
		}
	}
	return agree
}

func (m *minhash) clearMarks(first, second int) {
	for row := 0; row < m.hashes; row++ {
		m.signatures.Mark(row, first, "idle")
		m.signatures.Mark(row, second, "idle")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	documents := input.Get("documents").Strs()
	width := input.Get("shingle").Int()
	hashes := input.Get("hashes").Int()
	m := newMinhash(t, documents, width, hashes)
	for d := range documents {
		m.sign(d)
	}
	var previous []int
	for first := 0; first < len(documents); first++ {
		for second := first + 1; second < len(documents); second++ {
			if previous != nil {
				m.clearMarks(previous[0], previous[1])
			}
			agree := m.compare(first, second)
			shared, together := jaccard(documents[first], documents[second], width)
			pair := name(first) + " and " + name(second)
			estimate := strconv.Itoa(agree) + "/" + strconv.Itoa(hashes) + " = " + strconv.Itoa(percent(agree, hashes)) + "%"
			exact := strconv.Itoa(shared) + "/" + strconv.Itoa(together) + " = " + strconv.Itoa(percent(shared, together)) + "%"
			t.Set(pair, "estimate "+estimate+", true "+exact)
			t.Note(pair + ": the signatures agree in " + estimate + " of rows; the shingle sets share " + exact)
			previous = []int{first, second}
		}
	}
}
