// Double hashing: open addressing in which a second hash function chooses each key's step,
// so keys that collide in their first bucket go on to different buckets.
package doublehashing

import (
	"algoviz"
	"strconv"
)

// doubleHashing is a set of non-negative integers in a table whose number of buckets is prime.
//
// Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
// h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with m,
// so the sequence visits every bucket before it repeats.
type doubleHashing struct {
	t         *algoviz.Tracer
	table     *algoviz.Buckets
	tombstone []bool // buckets a key was removed from
	count     int    // keys
}

func newDoubleHashing(t *algoviz.Tracer, buckets int) *doubleHashing {
	return &doubleHashing{t: t, table: t.Buckets("table", buckets), tombstone: make([]bool, buckets)}
}

// home is the first hash: the bucket a key is tried in first.
func (d *doubleHashing) home(key int) int {
	return key % d.table.Count()
}

// step is the second hash: how far apart the buckets a key tries are. From 1 to m - 1.
func (d *doubleHashing) step(key int) int {
	return 1 + key%(d.table.Count()-1)
}

// search probes the key's sequence of buckets. It returns the bucket holding the key (or -1),
// and the bucket a new key should go in (or -1): the first tombstone passed, otherwise the empty
// bucket that ended the search; if there is neither, nowhere.
func (d *doubleHashing) search(key int) (found, free int) {
	m := d.table.Count()
	home := d.home(key)
	step := d.step(key)
	d.t.Set("h1", strconv.Itoa(key)+" mod "+strconv.Itoa(m)+" = "+strconv.Itoa(home))
	d.t.Set("h2", "1 + "+strconv.Itoa(key)+" mod "+strconv.Itoa(m-1)+" = "+strconv.Itoa(step))
	bucket := home
	free = -1
	sequence := ""
	for i := 0; i < m; i++ {
		d.table.Probe(bucket)
		if i > 0 {
			sequence += ", "
		}
		sequence += strconv.Itoa(bucket)
		d.t.Set("probe", "("+strconv.Itoa(home)+" + "+strconv.Itoa(i)+" × "+strconv.Itoa(step)+") mod "+strconv.Itoa(m)+
			" = "+strconv.Itoa(bucket))
		d.t.Set("sequence", sequence)
		if d.table.Size(bucket) == 1 {
			if d.table.Key(bucket, 0) == key {
				return bucket, free
			}
		} else if d.tombstone[bucket] {
			d.t.Note("A tombstone: a key was removed here, so the search goes on")
			if free == -1 {
				free = bucket
			}
		} else {
			if free == -1 { // an empty bucket ends the search
				free = bucket
			}
			return -1, free
		}
		bucket = (bucket + step) % m
	}
	d.t.Note("All " + strconv.Itoa(m) + " buckets probed: there is no empty bucket to stop at")
	return -1, free
}

func (d *doubleHashing) contains(key int) bool {
	found, _ := d.search(key)
	return found != -1
}

// add adds a key. It returns false if it was already there or the table is full.
func (d *doubleHashing) add(key int) bool {
	found, free := d.search(key)
	if found != -1 {
		return false
	}
	if free == -1 {
		d.t.Note("No bucket is free: " + strconv.Itoa(key) + " cannot be added")
		return false
	}
	if d.tombstone[free] {
		d.tombstone[free] = false
		d.table.Mark(free, "idle") // reuse the tombstone
	}
	d.table.Put(free, key)
	d.count++
	return true
}

// remove removes a key, leaving a tombstone. It returns false if it was not there.
func (d *doubleHashing) remove(key int) bool {
	found, _ := d.search(key)
	if found == -1 {
		return false
	}
	d.table.Remove(found, 0)
	d.table.Mark(found, "rejected")
	d.tombstone[found] = true
	d.count--
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	keys := newDoubleHashing(t, input.Get("buckets").Int())
	t.Legend("rejected", "Tombstone")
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
