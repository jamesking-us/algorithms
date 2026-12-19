// A hash table with separate chaining: each bucket holds a list of the keys that hash to it.
package hashtablechaining

import (
	"algoviz"
	"strconv"
)

const maxLoad = 1.0 // grow when there are more keys than buckets

// hashTable is a set of non-negative integers.
type hashTable struct {
	t     *algoviz.Tracer
	table *algoviz.Buckets
	count int
}

func newHashTable(t *algoviz.Tracer, buckets int) *hashTable {
	return &hashTable{t: t, table: t.Buckets("table", buckets)}
}

// bucketOf is the hash function: which bucket a key belongs in.
func (h *hashTable) bucketOf(key int) int {
	return key % h.table.Count()
}

// position is where the key is in the bucket's chain, or -1. Compares one entry at a time.
func (h *hashTable) position(bucket, key int) int {
	for i := 0; i < h.table.Size(bucket); i++ {
		if h.table.Key(bucket, i) == key {
			return i
		}
	}
	return -1
}

// findBucket hashes the key and goes to its bucket.
func (h *hashTable) findBucket(key int) int {
	bucket := h.bucketOf(key)
	h.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(h.table.Count())+" = "+strconv.Itoa(bucket))
	h.table.Probe(bucket)
	return bucket
}

func (h *hashTable) contains(key int) bool {
	bucket := h.findBucket(key)
	return h.position(bucket, key) != -1
}

// add adds a key. It returns false if it was already there.
func (h *hashTable) add(key int) bool {
	bucket := h.findBucket(key)
	if h.position(bucket, key) != -1 {
		return false
	}
	h.table.Put(bucket, key)
	h.count++
	if float64(h.count) > maxLoad*float64(h.table.Count()) {
		h.grow()
	}
	return true
}

// remove removes a key. It returns false if it was not there.
func (h *hashTable) remove(key int) bool {
	bucket := h.findBucket(key)
	i := h.position(bucket, key)
	if i == -1 {
		return false
	}
	h.table.Remove(bucket, i)
	h.count--
	return true
}

// grow doubles the number of buckets and puts every key in its new bucket.
func (h *hashTable) grow() {
	keys := h.keys()
	h.t.Note("Too full: double the buckets and rehash every key")
	h.table.Resize(2 * h.table.Count())
	for _, key := range keys {
		h.table.Put(h.bucketOf(key), key)
	}
}

// keys returns every key, bucket by bucket, untraced.
func (h *hashTable) keys() []int {
	var keys []int
	for bucket := 0; bucket < h.table.Count(); bucket++ {
		for i := 0; i < h.table.Size(bucket); i++ {
			keys = append(keys, h.table.PeekKey(bucket, i))
		}
	}
	return keys
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	keys := newHashTable(t, input.Get("buckets").Int())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		key := operation.At(1).Int()
		switch name {
		case "add":
			keys.add(key)
		case "contains":
			keys.contains(key)
		case "remove":
			keys.remove(key)
		default:
			panic("unknown operation: " + name)
		}
	}
}
