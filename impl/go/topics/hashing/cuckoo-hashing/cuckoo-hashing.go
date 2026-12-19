// Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
// so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home.
package cuckoohashing

import (
	"algoviz"
	"strconv"
)

// maxMoves is the number of placements one insert may make before the tables are rebuilt.
const maxMoves = 6

// cuckoo is a set of non-negative integers in two tables of the same size, one key to a bucket.
type cuckoo struct {
	t      *algoviz.Tracer
	tables [2]*algoviz.Buckets
	count  int
}

func newCuckoo(t *algoviz.Tracer, buckets int) *cuckoo {
	first := t.Buckets("first table", buckets)
	second := t.Buckets("second table", buckets)
	return &cuckoo{t: t, tables: [2]*algoviz.Buckets{first, second}}
}

// buckets is the number of buckets in each table.
func (c *cuckoo) buckets() int {
	return c.tables[0].Count()
}

// home is the two hash functions: a key's home in the first table (0) and in the second (1).
func (c *cuckoo) home(which, key int) int {
	if which == 0 {
		return key % c.buckets()
	}
	return (key / c.buckets()) % c.buckets()
}

// showHomes puts both hash values of a key in the variables panel.
func (c *cuckoo) showHomes(key int) {
	n := strconv.Itoa(c.buckets())
	c.t.Set("h1", strconv.Itoa(key)+" mod "+n+" = "+strconv.Itoa(c.home(0, key)))
	c.t.Set("h2", "("+strconv.Itoa(key)+" div "+n+") mod "+n+" = "+strconv.Itoa(c.home(1, key)))
}

// find returns which table holds the key, or -1. It reads the key's two homes and nothing else.
func (c *cuckoo) find(key int) int {
	c.showHomes(key)
	for which := 0; which < 2; which++ {
		bucket := c.home(which, key)
		c.tables[which].Probe(bucket)
		if c.tables[which].Size(bucket) == 1 && c.tables[which].Key(bucket, 0) == key {
			return which
		}
	}
	return -1
}

func (c *cuckoo) contains(key int) bool {
	return c.find(key) != -1
}

// add adds a key. It returns false if it was already there.
func (c *cuckoo) add(key int) bool {
	if c.find(key) != -1 {
		return false
	}
	homeless := c.place(key)
	if homeless != -1 {
		c.rebuild(homeless)
	}
	c.count++
	return true
}

// place puts a key in its home in the first table, pushing out whatever is there.
//
// The key pushed out goes to its home in the other table, and so on. It returns -1 once a key
// lands in an empty bucket, or the key left without a bucket after maxMoves placements.
func (c *cuckoo) place(key int) int {
	carried := key
	which := 0
	for move := 0; move < maxMoves; move++ {
		table := c.tables[which]
		bucket := c.home(which, carried)
		table.Probe(bucket)
		if table.Size(bucket) == 0 {
			table.Put(bucket, carried)
			return -1
		}
		evicted := table.Key(bucket, 0)
		table.Remove(bucket, 0)
		table.Put(bucket, carried)
		carried = evicted
		which = 1 - which
		name := "second"
		if which == 0 {
			name = "first"
		}
		c.t.Note(strconv.Itoa(carried) + " is pushed out and goes to its home in the " + name + " table")
		c.showHomes(carried)
	}
	return carried
}

// rebuild doubles both tables and places every key again, until every key has a bucket.
func (c *cuckoo) rebuild(homeless int) {
	keys := append(c.keys(), homeless)
	for {
		c.t.Note(strconv.Itoa(maxMoves) + " placements and " + strconv.Itoa(homeless) +
			" still has no bucket: grow both tables to " + strconv.Itoa(2*c.buckets()) + " buckets and place every key again")
		size := 2 * c.buckets()
		c.tables[0].Resize(size)
		c.tables[1].Resize(size)
		homeless = -1
		for _, key := range keys {
			c.showHomes(key)
			homeless = c.place(key)
			if homeless != -1 {
				break
			}
		}
		if homeless == -1 {
			return
		}
	}
}

// remove removes a key. It returns false if it was not there.
func (c *cuckoo) remove(key int) bool {
	which := c.find(key)
	if which == -1 {
		return false
	}
	c.tables[which].Remove(c.home(which, key), 0)
	c.count--
	return true
}

// keys returns every key: the first table bucket by bucket, then the second. Untraced.
func (c *cuckoo) keys() []int {
	var keys []int
	for _, table := range c.tables {
		for bucket := 0; bucket < table.Count(); bucket++ {
			if table.Size(bucket) == 1 {
				keys = append(keys, table.PeekKey(bucket, 0))
			}
		}
	}
	return keys
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	keys := newCuckoo(t, input.Get("buckets").Int())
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
