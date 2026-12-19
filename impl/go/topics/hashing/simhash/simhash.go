// SimHash: a short fingerprint of a document in which similar documents get fingerprints that
// differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
// each total is the bit.
package simhash

import (
	"algoviz"
	"strconv"
	"strings"
)

const names = "ABCDEFGH"

// simhash holds fingerprints of several documents. Each has two rows in the table: the running
// total for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
// so a row reads like the binary number.
type simhash struct {
	t     *algoviz.Tracer
	bits  int
	texts []*algoviz.Text
	table *algoviz.Grid
}

// feature is a word of a document, where it first appears, and how often it appears: its weight.
type feature struct {
	word   string
	start  int
	weight int
}

func newSimhash(t *algoviz.Tracer, documents []string, bits int) *simhash {
	s := &simhash{t: t, bits: bits}
	for d, document := range documents {
		s.texts = append(s.texts, t.Text("document "+name(d), document))
	}
	var rows []string
	for d := range documents {
		rows = append(rows, name(d)+" totals")
		rows = append(rows, name(d))
	}
	var columns []string
	for bit := bits - 1; bit >= 0; bit-- {
		columns = append(columns, strconv.Itoa(bit))
	}
	s.table = t.Table("bits", rows, columns)
	t.Legend("rejected", "Differ")
	return s
}

func name(d int) string {
	return names[d : d+1]
}

// hashOf is a number computed from every letter of the word.
func hashOf(word string) int {
	h := 0
	for k := 0; k < len(word); k++ {
		h = (h*31 + int(word[k])) & 0x7FFFFFFF // keep 31 bits: the same in every language
	}
	return h
}

// wordHash is the word's hash cut to bits bits: the top bits after multiplying by a constant to
// mix the letters.
func wordHash(word string, bits int) int {
	mixed := hashOf(word) * 2654435761 % 4294967296
	return mixed >> (32 - bits)
}

// binary is x written in width binary digits.
func binary(x, width int) string {
	var digits strings.Builder
	for k := width - 1; k >= 0; k-- {
		if (x>>k)&1 == 1 {
			digits.WriteByte('1')
		} else {
			digits.WriteByte('0')
		}
	}
	return digits.String()
}

// features is each different word of the document, in order of first appearance.
func features(document string) []feature {
	var found []feature
	start := 0
	for _, word := range strings.Split(document, " ") {
		if word != "" {
			seen := false
			for k := range found {
				if found[k].word == word {
					found[k].weight++
					seen = true
				}
			}
			if !seen {
				found = append(found, feature{word, start, 1})
			}
		}
		start += len(word) + 1
	}
	return found
}

// fingerprint adds up the words' votes on every bit, then keeps the bits whose total is positive.
func (s *simhash) fingerprint(d int) int {
	text := s.texts[d]
	totals := 2 * d
	first := true
	for _, f := range features(text.String()) {
		text.Range("word", f.start, f.start+len(f.word)-1)
		h := wordHash(f.word, s.bits)
		s.t.Set("hash", f.word+": "+binary(h, s.bits)+", weight "+strconv.Itoa(f.weight))
		for c := 0; c < s.bits; c++ {
			vote := -f.weight
			if (h>>(s.bits-1-c))&1 == 1 {
				vote = f.weight
			}
			if first {
				s.table.Set(totals, c, vote)
			} else {
				s.table.Set(totals, c, s.table.Value(totals, c)+vote)
			}
		}
		first = false
	}
	text.Range("word", 1, 0)
	s.t.Set("hash", nil)
	fingerprint := 0
	for c := 0; c < s.bits; c++ {
		bit := 0
		if s.table.Value(totals, c) > 0 {
			bit = 1
		}
		s.table.Set(totals+1, c, bit)
		fingerprint = fingerprint*2 + bit
	}
	s.t.Set(name(d), binary(fingerprint, s.bits))
	return fingerprint
}

// distance is the Hamming distance: in how many bits the two fingerprints differ. It marks those bits.
func (s *simhash) distance(first, second int) int {
	differ := 0
	for c := 0; c < s.bits; c++ {
		a := s.table.Get(2*first+1, c)
		b := s.table.Get(2*second+1, c)
		if a != b {
			s.table.Mark(2*first+1, c, "rejected")
			s.table.Mark(2*second+1, c, "rejected")
			differ++
		}
	}
	return differ
}

func (s *simhash) clearMarks(first, second int) {
	for c := 0; c < s.bits; c++ {
		if s.table.Value(2*first+1, c) != s.table.Value(2*second+1, c) {
			s.table.Mark(2*first+1, c, "idle")
			s.table.Mark(2*second+1, c, "idle")
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	documents := input.Get("documents").Strs()
	bits := input.Get("bits").Int()
	s := newSimhash(t, documents, bits)
	for d := range documents {
		s.fingerprint(d)
	}
	var previous []int
	for first := 0; first < len(documents); first++ {
		for second := first + 1; second < len(documents); second++ {
			if previous != nil {
				s.clearMarks(previous[0], previous[1])
			}
			differ := s.distance(first, second)
			pair := name(first) + " and " + name(second)
			t.Set(pair, strconv.Itoa(differ)+" of "+strconv.Itoa(bits)+" bits differ")
			t.Note(pair + ": the fingerprints differ in " + strconv.Itoa(differ) + " of " + strconv.Itoa(bits) + " bits")
			previous = []int{first, second}
		}
	}
}
