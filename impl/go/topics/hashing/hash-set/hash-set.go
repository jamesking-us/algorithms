// What a hash set is for: asking "have I seen this value before?" without searching a list.
package hashset

import (
	"algoviz"
	"strconv"
)

// hashSet is a set of non-negative integers: a hash table with separate chaining.
type hashSet struct {
	t     *algoviz.Tracer
	table *algoviz.Buckets
	count int
}

func newHashSet(t *algoviz.Tracer, buckets int) *hashSet {
	return &hashSet{t: t, table: t.Buckets("set", buckets)}
}

// findBucket hashes the key and goes to its bucket.
func (s *hashSet) findBucket(key int) int {
	bucket := key % s.table.Count()
	s.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(s.table.Count())+" = "+strconv.Itoa(bucket))
	s.table.Probe(bucket)
	return bucket
}

// position is where the key is in the bucket's chain, or -1.
func (s *hashSet) position(bucket, key int) int {
	for i := 0; i < s.table.Size(bucket); i++ {
		if s.table.Key(bucket, i) == key {
			return i
		}
	}
	return -1
}

// add adds a key. It returns false if it was already there.
func (s *hashSet) add(key int) bool {
	bucket := s.findBucket(key)
	if s.position(bucket, key) != -1 {
		return false
	}
	s.table.Put(bucket, key)
	s.count++
	return true
}

// remove removes a key. It returns false if it was not there.
func (s *hashSet) remove(key int) bool {
	bucket := s.findBucket(key)
	i := s.position(bucket, key)
	if i == -1 {
		return false
	}
	s.table.Remove(bucket, i)
	s.count--
	return true
}

// unique copies the values of a to result, keeping only the first occurrence of each.
func unique(a *algoviz.Array, seen *hashSet, result *algoviz.List[int]) {
	for i := 0; i < a.Len(); i++ {
		a.Pointer("i", i)
		value := a.Get(i)
		if seen.add(value) {
			result.Append(value)
			a.Mark(i, "path")
		} else {
			a.Mark(i, "rejected") // seen before
		}
	}
	a.Pointer("i", -1)
}

// intersection puts the values found in both a and b in result, each one once, in the order of b.
func intersection(a, b *algoviz.Array, seen *hashSet, result *algoviz.List[int]) {
	for i := 0; i < a.Len(); i++ {
		a.Pointer("i", i)
		value := a.Get(i)
		seen.add(value)
	}
	a.Pointer("i", -1)
	for j := 0; j < b.Len(); j++ {
		b.Pointer("j", j)
		value := b.Get(j)
		if seen.remove(value) { // taken out, so a repeat in b is not reported again
			result.Append(value)
			b.Mark(j, "path")
		} else {
			b.Mark(j, "rejected")
		}
	}
	b.Pointer("j", -1)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	a := t.Array("a", input.Get("a").Ints())
	buckets := input.Get("buckets").Int()
	task := input.Get("task").Str()
	switch task {
	case "unique":
		seen := newHashSet(t, buckets)
		unique(a, seen, t.List("result"))
	case "intersection":
		b := t.Array("b", input.Get("b").Ints())
		seen := newHashSet(t, buckets)
		intersection(a, b, seen, t.List("result"))
	}
}
