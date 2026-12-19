// A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
// or "probably yes", without storing the keys.
package bloomfilter

import (
	"algoviz"
	"strconv"
)

var multipliers = []int{31, 37, 41} // one hash function for each multiplier

// bloomFilter is a set of words that can be added to and asked about, but never listed or
// removed from.
type bloomFilter struct {
	t    *algoviz.Tracer
	bits *algoviz.Array
}

func newBloomFilter(t *algoviz.Tracer, size int) *bloomFilter {
	return &bloomFilter{t: t, bits: t.Array("bits", make([]int, size))}
}

// hashOf is a number computed from every letter of the word. Each multiplier gives a different
// function.
func hashOf(word string, multiplier int) int {
	h := 0
	for k := 0; k < len(word); k++ {
		// Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
		h = (h*multiplier + int(word[k])) & 0x7fffffff
	}
	return h
}

// positions returns the three bits that belong to a word: one from each hash function.
func (f *bloomFilter) positions(word string) []int {
	positions := make([]int, len(multipliers))
	for k, multiplier := range multipliers {
		positions[k] = hashOf(word, multiplier) % f.bits.Len()
	}
	return positions
}

// locate hashes the word three ways and points at its three bits.
func (f *bloomFilter) locate(word string) []int {
	positions := f.positions(word)
	f.t.Set("hash", word+": bits "+strconv.Itoa(positions[0])+", "+strconv.Itoa(positions[1])+", "+strconv.Itoa(positions[2]))
	for k, position := range positions {
		f.bits.Pointer("h"+strconv.Itoa(k+1), position)
	}
	return positions
}

// add sets the word's three bits.
func (f *bloomFilter) add(word string) {
	for _, position := range f.locate(word) {
		f.bits.Set(position, 1)
	}
}

// mightContain returns false if the word was never added, and true if it probably was.
func (f *bloomFilter) mightContain(word string) bool {
	for _, position := range f.locate(word) {
		if f.bits.Get(position) == 0 {
			f.t.Note(word + ": definitely not added, because bit " + strconv.Itoa(position) + " is 0")
			return false
		}
	}
	f.t.Note(word + ": probably added, because all three bits are 1")
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	words := newBloomFilter(t, input.Get("bits").Int())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		word := operation.At(1).Str()
		switch name {
		case "add":
			words.add(word)
		case "query":
			words.mightContain(word)
		default:
			panic("unknown operation: " + name)
		}
	}
}
