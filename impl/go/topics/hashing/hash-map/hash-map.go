// A hash map with separate chaining, used to count how often each word of a text occurs.
package hashmap

import (
	"algoviz"
	"strconv"
	"strings"
)

// hashMap is a map from words to counts. An entry stores the word's hash code as its key and the
// count as its value. The word itself is only the label shown on screen, so entries are compared
// by hash code.
type hashMap struct {
	t     *algoviz.Tracer
	table *algoviz.Buckets
	count int
}

func newHashMap(t *algoviz.Tracer, buckets int) *hashMap {
	return &hashMap{t: t, table: t.Buckets("table", buckets)}
}

// hashOf is a number computed from every letter of the word, in order.
func hashOf(word string) int {
	h := 0
	for k := 0; k < len(word); k++ {
		// Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
		h = (h*31 + int(word[k])) & 0x7fffffff
	}
	return h
}

// findBucket reduces the hash code to a bucket number and goes to that bucket.
func (m *hashMap) findBucket(word string, code int) int {
	bucket := code % m.table.Count()
	m.t.Set("hash", word+": "+strconv.Itoa(code)+" mod "+strconv.Itoa(m.table.Count())+" = "+strconv.Itoa(bucket))
	m.table.Probe(bucket)
	return bucket
}

// position is where the entry with this hash code is in the bucket's chain, or -1.
func (m *hashMap) position(bucket, code int) int {
	for i := 0; i < m.table.Size(bucket); i++ {
		if m.table.Key(bucket, i) == code {
			return i
		}
	}
	return -1
}

// get returns the count stored for a word, and false if the word has no entry.
func (m *hashMap) get(word string) (int, bool) {
	code := hashOf(word)
	bucket := m.findBucket(word, code)
	i := m.position(bucket, code)
	if i == -1 {
		m.t.Note("No entry for " + word)
		return 0, false
	}
	return m.table.Value(bucket, i), true
}

// increment adds one to a word's count, starting a new entry at 1. It returns the new count.
func (m *hashMap) increment(word string) int {
	code := hashOf(word)
	bucket := m.findBucket(word, code)
	i := m.position(bucket, code)
	if i == -1 {
		m.table.PutValueLabelled(bucket, code, 1, word)
		m.count++
		return 1
	}
	value := m.table.Value(bucket, i) + 1
	m.table.SetValue(bucket, i, value)
	return value
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	counts := newHashMap(t, input.Get("buckets").Int())
	for _, word := range strings.Split(input.Get("text").Str(), " ") {
		if word != "" {
			counts.increment(word)
		}
	}
	for _, word := range input.Get("lookups").Items() {
		counts.get(word.Str())
	}
}
