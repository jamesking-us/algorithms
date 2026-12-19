// Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
// bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed.
package linearhashing

import (
	"algoviz"
	"strconv"
)

// linearHashing is a set of non-negative integers in buckets of capacity keys, plus overflow chains.
//
// The table starts with initial buckets and may grow to room. In round level the hash is key mod
// (initial * 2^level); buckets before the split pointer have already been split this round, and
// their keys are placed by the next round's hash instead.
type linearHashing struct {
	t        *algoviz.Tracer
	initial  int
	capacity int
	level    int
	split    int // the next bucket to split
	table    *algoviz.Buckets
}

func newLinearHashing(t *algoviz.Tracer, initial, capacity, room int) *linearHashing {
	l := &linearHashing{t: t, initial: initial, capacity: capacity, table: t.Buckets("table", room)}
	t.Legend("pivot", "Next to split")
	l.table.Mark(0, "pivot")
	l.show()
	return l
}

// buckets is the number of buckets in use.
func (l *linearHashing) buckets() int {
	return (l.initial << l.level) + l.split
}

func (l *linearHashing) show() {
	l.t.Set("level", l.level)
	l.t.Set("split pointer", l.split)
	l.t.Set("buckets in use", l.buckets())
}

// address is the key's bucket: by this round's hash, or the next round's if that bucket is
// already split.
func (l *linearHashing) address(key int) int {
	size := l.initial << l.level
	bucket := key % size
	if bucket < l.split {
		bucket = key % (2 * size)
		l.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(size)+" = "+strconv.Itoa(key%size)+", already split: "+
			strconv.Itoa(key)+" mod "+strconv.Itoa(2*size)+" = "+strconv.Itoa(bucket))
	} else {
		l.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(size)+" = "+strconv.Itoa(bucket))
	}
	return bucket
}

func (l *linearHashing) find(bucket, key int) bool {
	l.table.Probe(bucket)
	for i := 0; i < l.table.Size(bucket); i++ {
		if l.table.Key(bucket, i) == key {
			return true
		}
	}
	return false
}

func (l *linearHashing) contains(key int) bool {
	return l.find(l.address(key), key)
}

// add adds a key. It returns false if it was already there. An overflow triggers one split.
func (l *linearHashing) add(key int) bool {
	bucket := l.address(key)
	if l.find(bucket, key) {
		return false
	}
	overflow := l.table.Size(bucket) >= l.capacity
	l.table.Put(bucket, key)
	if overflow {
		l.t.Note("Bucket " + strconv.Itoa(bucket) + " holds more than " + strconv.Itoa(l.capacity) + " keys: " +
			strconv.Itoa(key) + " goes on its overflow chain")
		l.splitNext()
	}
	return true
}

// splitNext splits the bucket at the split pointer into itself and one new bucket at the end.
func (l *linearHashing) splitNext() {
	size := l.initial << l.level
	if size+l.split == l.table.Count() {
		l.t.Note("There is no room for another bucket, so the table does not grow")
		return
	}
	old := l.split
	fresh := old + size
	l.t.Note("Split bucket " + strconv.Itoa(old) + ", the one at the split pointer: its keys are rehashed mod " +
		strconv.Itoa(2*size) + ", into " + strconv.Itoa(old) + " or " + strconv.Itoa(fresh))
	l.table.Probe(old)
	i := 0
	for i < l.table.Size(old) {
		key := l.table.Key(old, i)
		if key%(2*size) == fresh {
			l.table.Remove(old, i)
			l.table.Put(fresh, key)
		} else {
			i++
		}
	}
	l.table.Mark(old, "idle")
	l.split++
	if l.split == size {
		l.level++
		l.split = 0
		l.t.Note("Every bucket of the round is split: the table has " + strconv.Itoa(2*size) +
			" buckets and the pointer goes back to 0")
	}
	l.table.Mark(l.split, "pivot")
	l.show()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	table := newLinearHashing(t, input.Get("buckets").Int(), input.Get("capacity").Int(), input.Get("room").Int())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		key := operation.At(1).Int()
		switch name {
		case "add":
			table.add(key)
		case "contains":
			table.contains(key)
		default:
			panic("unknown operation: " + name)
		}
	}
}
