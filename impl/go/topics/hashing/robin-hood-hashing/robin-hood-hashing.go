// Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
// key that is closer to its own, so that no key ends up much further away than the rest.
package robinhoodhashing

import (
	"algoviz"
	"strconv"
)

// robinHood is a set of non-negative integers in a fixed number of buckets.
//
// Each bucket holds at most one key, and with it the key's distance from its home bucket: how
// many buckets past the one its hash names it had to go.
type robinHood struct {
	t     *algoviz.Tracer
	table *algoviz.Buckets
	count int
}

func newRobinHood(t *algoviz.Tracer, buckets int) *robinHood {
	return &robinHood{t: t, table: t.Buckets("table", buckets)}
}

// home is the hash function: the bucket a key is tried in first.
func (r *robinHood) home(key int) int {
	return key % r.table.Count()
}

func (r *robinHood) showHash(key, bucket int) {
	r.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(r.table.Count())+" = "+strconv.Itoa(bucket))
}

// find returns the bucket holding the key, or -1. It stops as soon as the key could not be
// further on.
func (r *robinHood) find(key int) int {
	bucket := r.home(key)
	r.showHash(key, bucket)
	distance := 0
	for distance < r.table.Count() {
		r.table.Probe(bucket)
		if r.table.Size(bucket) == 0 {
			return -1
		}
		if r.table.Key(bucket, 0) == key {
			return bucket
		}
		if r.table.Value(bucket, 0) < distance {
			r.t.Note(strconv.Itoa(r.table.PeekKey(bucket, 0)) + " is nearer its home than " + strconv.Itoa(key) +
				" would be here, so " + strconv.Itoa(key) + " cannot be further on")
			return -1
		}
		bucket = (bucket + 1) % r.table.Count()
		distance++
	}
	return -1
}

func (r *robinHood) contains(key int) bool {
	return r.find(key) != -1
}

// add adds a key. It returns false if it was already there or the table is full.
func (r *robinHood) add(key int) bool {
	if r.count == r.table.Count() {
		r.t.Note("The table is full")
		return false
	}
	bucket := r.home(key)
	r.showHash(key, bucket)
	carried := key
	distance := 0
	for {
		r.table.Probe(bucket)
		if r.table.Size(bucket) == 0 {
			r.table.PutValue(bucket, carried, distance)
			r.count++
			return true
		}
		resident := r.table.Key(bucket, 0)
		if resident == carried {
			return false
		}
		residentDistance := r.table.Value(bucket, 0)
		if residentDistance < distance {
			// Take from the rich and give to the poor: the key further from home gets the bucket.
			r.t.Note(strconv.Itoa(resident) + " is " + strconv.Itoa(residentDistance) + " from home and " +
				strconv.Itoa(carried) + " is " + strconv.Itoa(distance) + ": " + strconv.Itoa(carried) +
				" takes the bucket and " + strconv.Itoa(resident) + " moves on")
			r.table.Remove(bucket, 0)
			r.table.PutValue(bucket, carried, distance)
			carried = resident
			distance = residentDistance
		}
		bucket = (bucket + 1) % r.table.Count()
		distance++
	}
}

// remove removes a key and closes the gap by moving the keys after it one bucket back.
func (r *robinHood) remove(key int) bool {
	bucket := r.find(key)
	if bucket == -1 {
		return false
	}
	r.table.Remove(bucket, 0)
	r.count--
	following := (bucket + 1) % r.table.Count()
	for r.table.Size(following) == 1 && r.table.Value(following, 0) > 0 {
		moved := r.table.PeekKey(following, 0)
		distance := r.table.Value(following, 0)
		r.table.Remove(following, 0)
		r.table.PutValue(bucket, moved, distance-1)
		bucket = following
		following = (bucket + 1) % r.table.Count()
	}
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	keys := newRobinHood(t, input.Get("buckets").Int())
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
