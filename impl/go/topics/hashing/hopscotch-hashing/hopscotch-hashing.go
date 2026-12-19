// Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
// An insert finds a free bucket further on and hops it back, key by key, into that range.
package hopscotchhashing

import (
	"algoviz"
	"strconv"
)

// hopscotch is a set of non-negative integers, one key to a bucket, each within reach buckets
// of its home.
//
// Each bucket also shows its key's distance from home, which is always less than reach.
type hopscotch struct {
	t     *algoviz.Tracer
	reach int // H, the size of a neighbourhood
	table *algoviz.Buckets
	count int
}

func newHopscotch(t *algoviz.Tracer, buckets, reach int) *hopscotch {
	return &hopscotch{t: t, reach: reach, table: t.Buckets("table", buckets)}
}

// home is the hash function: the first bucket of the key's neighbourhood.
func (h *hopscotch) home(key int) int {
	return key % h.table.Count()
}

func (h *hopscotch) showHome(key int) int {
	n := h.table.Count()
	home := h.home(key)
	last := (home + h.reach - 1) % n
	h.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(n)+" = "+strconv.Itoa(home)+": neighbourhood "+
		strconv.Itoa(home)+" to "+strconv.Itoa(last))
	return home
}

// find returns the bucket holding the key, or -1. It looks in the key's neighbourhood and
// nowhere else.
func (h *hopscotch) find(key int) int {
	home := h.showHome(key)
	for distance := 0; distance < h.reach; distance++ {
		bucket := (home + distance) % h.table.Count()
		h.table.Probe(bucket)
		if h.table.Size(bucket) == 1 && h.table.Key(bucket, 0) == key {
			return bucket
		}
	}
	return -1
}

func (h *hopscotch) contains(key int) bool {
	return h.find(key) != -1
}

// add adds a key. It returns false if it was already there or no free bucket can be brought near.
func (h *hopscotch) add(key int) bool {
	if h.find(key) != -1 {
		return false
	}
	n := h.table.Count()
	if h.count == n {
		h.t.Note("The table is full")
		return false
	}
	home := h.home(key)
	// Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
	distance := 0
	free := home
	h.table.Probe(free)
	for h.table.Size(free) == 1 {
		distance++
		free = (home + distance) % n
		h.table.Probe(free)
	}
	for distance >= h.reach {
		h.t.Note("Bucket " + strconv.Itoa(free) + " is free but " + strconv.Itoa(distance) + " from home: bring it nearer")
		hop := h.hopBack(free)
		if hop == 0 {
			h.t.Note("No key before bucket " + strconv.Itoa(free) + " may move into it: the table would have to grow")
			return false
		}
		free = (free - hop + n) % n
		distance -= hop
	}
	h.table.PutValue(free, key, distance)
	h.count++
	return true
}

// hopBack moves a key from one of the H - 1 buckets before free into it, the furthest that may go.
//
// A key may move only if it stays within reach of its own home. It returns how far back the free
// bucket went, or 0 if no key could move.
func (h *hopscotch) hopBack(free int) int {
	n := h.table.Count()
	for back := h.reach - 1; back > 0; back-- {
		bucket := (free - back + n) % n
		h.table.Probe(bucket)
		resident := h.table.Key(bucket, 0)
		moved := h.table.Value(bucket, 0) + back // its distance from home after the move
		if moved < h.reach {
			h.t.Note("Key " + strconv.Itoa(resident) + " moves from bucket " + strconv.Itoa(bucket) + " to " +
				strconv.Itoa(free) + ", " + strconv.Itoa(moved) + " from its home")
			h.table.Remove(bucket, 0)
			h.table.PutValue(free, resident, moved)
			return back
		}
	}
	return 0
}

// remove removes a key. Nothing else moves, and no tombstone is needed.
func (h *hopscotch) remove(key int) bool {
	bucket := h.find(key)
	if bucket == -1 {
		return false
	}
	h.table.Remove(bucket, 0)
	h.count--
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	keys := newHopscotch(t, input.Get("buckets").Int(), input.Get("reach").Int())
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
