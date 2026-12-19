// A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
// or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
// a Bloom filter it can remove a word again.
package cuckoofilter

import (
	"algoviz"
	"strconv"
)

const (
	fingerprints = 15 // fingerprints run from 1 to 15: four bits, with 0 kept for "empty"
	maxKicks     = 8  // fingerprints one insert may push out before the filter counts as full
)

// cuckooFilter is a multiset of words stored as fingerprints in buckets of slots entries each.
//
// The number of buckets must be a power of two, at least 2, so that i xor offset(f) always names
// another bucket and applying it twice leads back to i.
type cuckooFilter struct {
	t           *algoviz.Tracer
	slots       int
	prng        *algoviz.Prng
	table       *algoviz.Buckets
	stash       int // a fingerprint with no bucket after a failed insert; 0 when there is none
	stashBucket int
}

func newCuckooFilter(t *algoviz.Tracer, buckets, slots int, seed uint64) *cuckooFilter {
	return &cuckooFilter{t: t, slots: slots, prng: algoviz.NewPrng(seed), table: t.Buckets("filter", buckets)}
}

// hashOf is a number computed from every letter of the word. Each multiplier gives a different
// function.
func hashOf(word string, multiplier int) int {
	h := 0
	for k := 0; k < len(word); k++ {
		h = (h*multiplier + int(word[k])) & 0x7FFFFFFF // keep 31 bits: the same in every language
	}
	return h
}

// fingerprintHash is a hash of the fingerprint alone, so that either bucket can be found from
// the other.
func fingerprintHash(fingerprint int) int {
	return fingerprint * 2654435761 % 4294967296 / 65536
}

func fingerprint(word string) int {
	return hashOf(word, 37)%fingerprints + 1
}

func (f *cuckooFilter) firstBucket(word string) int {
	return hashOf(word, 31) % f.table.Count()
}

// offset is what to xor a bucket number with to reach the other bucket: from 1 to buckets - 1,
// never 0.
func (f *cuckooFilter) offset(fingerprint int) int {
	return 1 + fingerprintHash(fingerprint)%(f.table.Count()-1)
}

// otherBucket is the fingerprint's other bucket, worked out from this one and the fingerprint alone.
func (f *cuckooFilter) otherBucket(bucket, fingerprint int) int {
	return bucket ^ f.offset(fingerprint)
}

// locate returns the word's fingerprint and its two buckets, and shows them in the variables
// panel: {fingerprint, first, second}.
func (f *cuckooFilter) locate(word string) [3]int {
	fp := fingerprint(word)
	first := f.firstBucket(word)
	second := f.otherBucket(first, fp)
	f.t.Set("fingerprint", word+": "+strconv.Itoa(fp))
	f.t.Set("buckets", "i1 = "+strconv.Itoa(first)+", i2 = "+strconv.Itoa(first)+" xor "+strconv.Itoa(f.offset(fp))+
		" = "+strconv.Itoa(second))
	return [3]int{fp, first, second}
}

// find returns where the fingerprint is in the bucket, or -1.
func (f *cuckooFilter) find(bucket, fingerprint int) int {
	f.table.Probe(bucket)
	for i := 0; i < f.table.Size(bucket); i++ {
		if f.table.Key(bucket, i) == fingerprint {
			return i
		}
	}
	return -1
}

// add stores the word's fingerprint. It returns false if the filter is already full.
func (f *cuckooFilter) add(word string) bool {
	if f.stash != 0 {
		f.t.Note("The filter is full: a fingerprint is already waiting in the stash")
		return false
	}
	at := f.locate(word)
	fp := at[0]
	for _, home := range []int{at[1], at[2]} {
		f.table.Probe(home)
		if f.table.Size(home) < f.slots {
			f.table.Put(home, fp)
			return true
		}
	}
	// Both buckets are full: push a fingerprint out and send it to its other bucket.
	bucket := at[2]
	if f.prng.NextInt(2) == 0 {
		bucket = at[1]
	}
	for kick := 0; kick < maxKicks; kick++ {
		victimSlot := f.prng.NextInt(f.slots)
		victim := f.table.Key(bucket, victimSlot)
		f.table.Remove(bucket, victimSlot)
		f.table.Put(bucket, fp)
		fp = victim
		bucket = f.otherBucket(bucket, fp)
		f.t.Note("Fingerprint " + strconv.Itoa(fp) + " is pushed out and goes to its other bucket, " + strconv.Itoa(bucket))
		f.table.Probe(bucket)
		if f.table.Size(bucket) < f.slots {
			f.table.Put(bucket, fp)
			return true
		}
	}
	f.t.Note(strconv.Itoa(maxKicks) + " fingerprints moved and " + strconv.Itoa(fp) + " still has no room: keep it in the stash")
	f.stash = fp
	f.stashBucket = bucket
	f.t.Set("stash", strconv.Itoa(fp)+" (bucket "+strconv.Itoa(bucket)+")")
	return true
}

func (f *cuckooFilter) inStash(at [3]int) bool {
	return f.stash == at[0] && (f.stashBucket == at[1] || f.stashBucket == at[2])
}

// mightContain returns false if the word was never added, and true if it probably was.
func (f *cuckooFilter) mightContain(word string) bool {
	at := f.locate(word)
	if f.find(at[1], at[0]) != -1 || f.find(at[2], at[0]) != -1 {
		f.t.Note(word + ": probably added, because fingerprint " + strconv.Itoa(at[0]) + " is in one of its buckets")
		return true
	}
	if f.inStash(at) {
		f.t.Note(word + ": probably added, because fingerprint " + strconv.Itoa(at[0]) + " is in the stash")
		return true
	}
	f.t.Note(word + ": definitely not added, because neither bucket holds fingerprint " + strconv.Itoa(at[0]))
	return false
}

// remove removes one copy of the word's fingerprint. Only remove words that were added.
func (f *cuckooFilter) remove(word string) bool {
	at := f.locate(word)
	for _, bucket := range []int{at[1], at[2]} {
		i := f.find(bucket, at[0])
		if i != -1 {
			f.table.Remove(bucket, i)
			return true
		}
	}
	if f.inStash(at) {
		f.stash = 0
		f.t.Set("stash", nil)
		return true
	}
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	words := newCuckooFilter(t, input.Get("buckets").Int(), input.Get("slots").Int(), uint64(input.Get("seed").Int()))
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		word := operation.At(1).Str()
		switch name {
		case "add":
			words.add(word)
		case "query":
			words.mightContain(word)
		case "remove":
			words.remove(word)
		default:
			panic("unknown operation: " + name)
		}
	}
}
