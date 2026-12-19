// Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
// places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
// b^2 slots and its own hash, drawn at random until no two of its keys collide.
package perfecthashing

import (
	"algoviz"
	"strconv"
)

// prime bounds the keys: they must be smaller than this.
const prime = 101

var columns = []string{"keys", "slots", "a", "b", "tries"}

// perfectHashing is a set of distinct keys below 101, fixed when it is built.
type perfectHashing struct {
	t      *algoviz.Tracer
	prng   *algoviz.Prng
	first  *algoviz.Buckets
	a      int
	b      int
	params *algoviz.Grid
	starts []int // where each bucket's table begins in the second level
	sizes  []int
	second *algoviz.Buckets
}

func newPerfectHashing(t *algoviz.Tracer, keys []int, seed uint64) *perfectHashing {
	p := &perfectHashing{t: t, prng: algoviz.NewPrng(seed)}
	n := len(keys)
	p.first = t.Buckets("first level", n)
	p.a, p.b = p.firstLevel(keys)
	var rows []string
	for j := 0; j < n; j++ {
		rows = append(rows, strconv.Itoa(j))
	}
	p.params = t.Table("second-level hashes", rows, columns)
	var labels []string
	for j := 0; j < n; j++ {
		size := p.first.Size(j) * p.first.Size(j)
		p.starts = append(p.starts, len(labels))
		p.sizes = append(p.sizes, size)
		for s := 0; s < size; s++ {
			labels = append(labels, strconv.Itoa(j)+"."+strconv.Itoa(s))
		}
	}
	p.second = t.Buckets("second level", len(labels), labels...)
	for j := 0; j < n; j++ {
		p.secondLevel(j)
	}
	return p
}

// universal is a member of the universal family: ((a * key + b) mod 101) mod size.
func universal(a, b, key, size int) int {
	return (a*key + b) % prime % size
}

// draw picks a random member of the universal family: 1 <= a < 101, 0 <= b < 101.
func (p *perfectHashing) draw() (int, int) {
	a := 1 + p.prng.NextInt(prime-1)
	b := p.prng.NextInt(prime)
	return a, b
}

func formula(a, b int) string {
	return "((" + strconv.Itoa(a) + "*x + " + strconv.Itoa(b) + ") mod " + strconv.Itoa(prime) + ") mod "
}

// firstLevel hashes every key into one of n chains, again until the squares of their lengths sum
// to at most 4n.
func (p *perfectHashing) firstLevel(keys []int) (int, int) {
	n := len(keys)
	for {
		a, b := p.draw()
		p.t.Set("h", formula(a, b)+strconv.Itoa(n))
		for _, key := range keys {
			p.first.Put(universal(a, b, key, n), key)
		}
		space := 0
		for j := 0; j < n; j++ {
			space += p.first.Size(j) * p.first.Size(j)
		}
		p.t.Set("second-level slots", "sum of squares = "+strconv.Itoa(space)+", at most "+strconv.Itoa(4*n))
		if space <= 4*n {
			return a, b
		}
		p.t.Note("The buckets are too uneven: " + strconv.Itoa(space) + " slots would be more than " + strconv.Itoa(4*n) +
			". Draw another first hash")
		p.first.Resize(n)
	}
}

// secondLevel gives bucket j a table of b^2 slots and draws hashes until its keys land in
// different slots.
func (p *perfectHashing) secondLevel(j int) {
	count := p.first.Size(j)
	size := p.sizes[j]
	start := p.starts[j]
	p.params.Set(j, 0, count)
	p.params.Set(j, 1, size)
	if count == 0 {
		return
	}
	tries := 0
	for {
		tries++
		a, b := p.draw()
		p.params.Set(j, 2, a)
		p.params.Set(j, 3, b)
		p.params.Set(j, 4, tries)
		p.t.Set("h", formula(a, b)+strconv.Itoa(size))
		var placed []int
		for i := 0; i < count; i++ {
			key := p.first.Key(j, i)
			slot := start + universal(a, b, key, size)
			p.second.Probe(slot)
			if p.second.Size(slot) == 1 {
				p.t.Note(strconv.Itoa(key) + " collides with " + strconv.Itoa(p.second.PeekKey(slot, 0)) + " in slot " +
					strconv.Itoa(j) + "." + strconv.Itoa(slot-start) + ": empty this table and draw again")
				for _, taken := range placed {
					p.second.Remove(taken, 0)
				}
				break
			}
			p.second.Put(slot, key)
			placed = append(placed, slot)
		}
		if len(placed) == count {
			return
		}
	}
}

// contains makes two reads: the key's row of parameters, then one slot of the second level.
func (p *perfectHashing) contains(key int) bool {
	n := p.first.Count()
	j := universal(p.a, p.b, key, n)
	p.t.Set("h", "(("+strconv.Itoa(p.a)+"*"+strconv.Itoa(key)+" + "+strconv.Itoa(p.b)+") mod "+strconv.Itoa(prime)+
		") mod "+strconv.Itoa(n)+" = "+strconv.Itoa(j))
	size := p.sizes[j]
	if size == 0 {
		p.params.Get(j, 1)
		p.t.Note("Bucket " + strconv.Itoa(j) + " has no keys, so " + strconv.Itoa(key) + " is not in the set")
		return false
	}
	ja := p.params.Get(j, 2)
	jb := p.params.Get(j, 3)
	slot := universal(ja, jb, key, size)
	p.t.Set("h", "(("+strconv.Itoa(ja)+"*"+strconv.Itoa(key)+" + "+strconv.Itoa(jb)+") mod "+strconv.Itoa(prime)+
		") mod "+strconv.Itoa(size)+" = "+strconv.Itoa(slot))
	at := p.starts[j] + slot
	p.second.Probe(at)
	if p.second.Size(at) == 1 && p.second.Key(at, 0) == key {
		return true
	}
	p.t.Note(strconv.Itoa(key) + " is not in the set: slot " + strconv.Itoa(j) + "." + strconv.Itoa(slot) +
		" is the only place it could be")
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	set := newPerfectHashing(t, input.Get("keys").Ints(), uint64(input.Get("seed").Int()))
	for _, key := range input.Get("lookups").Items() {
		set.contains(key.Int())
	}
}
