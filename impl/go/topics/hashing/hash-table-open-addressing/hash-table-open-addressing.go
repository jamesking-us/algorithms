// A hash table with open addressing: every key lives in the bucket array itself, and a
// collision is resolved by trying the next bucket (linear probing).
package hashtableopenaddressing

import (
	"algoviz"
	"strconv"
)

const maxLoad = 0.5 // grow when more than half the buckets hold a key or a tombstone

// hashTable is a set of non-negative integers.
type hashTable struct {
	t         *algoviz.Tracer
	table     *algoviz.Buckets
	tombstone []bool // buckets a key was removed from
	count     int    // keys
	used      int    // keys and tombstones
}

func newHashTable(t *algoviz.Tracer, buckets int) *hashTable {
	return &hashTable{t: t, table: t.Buckets("table", buckets), tombstone: make([]bool, buckets)}
}

// bucketOf is the hash function: the bucket a key is tried in first, its home.
func (h *hashTable) bucketOf(key int) int {
	return key % h.table.Count()
}

// search probes bucket after bucket from the key's home. It returns the bucket holding the key
// (or -1), and the bucket a new key should go in: the first tombstone passed, otherwise the
// empty bucket that ended the search.
func (h *hashTable) search(key int) (found, free int) {
	bucket := h.bucketOf(key)
	h.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(h.table.Count())+" = "+strconv.Itoa(bucket))
	free = -1
	for {
		h.table.Probe(bucket)
		if h.table.Size(bucket) == 1 {
			if h.table.Key(bucket, 0) == key {
				return bucket, free
			}
		} else if h.tombstone[bucket] {
			h.t.Note("A tombstone: a key was removed here, so the search goes on")
			if free == -1 {
				free = bucket
			}
		} else {
			if free == -1 { // an empty bucket ends the search
				free = bucket
			}
			return -1, free
		}
		bucket = (bucket + 1) % h.table.Count()
	}
}

func (h *hashTable) contains(key int) bool {
	found, _ := h.search(key)
	return found != -1
}

// add adds a key. It returns false if it was already there.
func (h *hashTable) add(key int) bool {
	found, free := h.search(key)
	if found != -1 {
		return false
	}
	if h.tombstone[free] {
		h.tombstone[free] = false
		h.table.Mark(free, "idle") // reuse the tombstone
	} else {
		h.used++
	}
	h.table.Put(free, key)
	h.count++
	if float64(h.used) > maxLoad*float64(h.table.Count()) {
		h.grow()
	}
	return true
}

// remove removes a key, leaving a tombstone. It returns false if it was not there.
func (h *hashTable) remove(key int) bool {
	found, _ := h.search(key)
	if found == -1 {
		return false
	}
	h.table.Remove(found, 0)
	h.table.Mark(found, "rejected")
	h.tombstone[found] = true
	h.count--
	return true
}

// grow doubles the number of buckets and puts every key back. Tombstones are not kept.
func (h *hashTable) grow() {
	keys := h.keys()
	h.t.Note("More than half used: double the buckets and rehash every key")
	h.table.Resize(2 * h.table.Count())
	h.tombstone = make([]bool, h.table.Count())
	h.used = len(keys)
	for _, key := range keys {
		bucket := h.bucketOf(key)
		for h.table.Size(bucket) == 1 {
			bucket = (bucket + 1) % h.table.Count()
		}
		h.table.Put(bucket, key)
	}
}

// keys returns every key, bucket by bucket, untraced.
func (h *hashTable) keys() []int {
	var keys []int
	for bucket := 0; bucket < h.table.Count(); bucket++ {
		if h.table.Size(bucket) == 1 {
			keys = append(keys, h.table.PeekKey(bucket, 0))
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
