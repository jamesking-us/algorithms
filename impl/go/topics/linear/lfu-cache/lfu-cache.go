// An LFU cache: when it is full, it evicts the key that has been used least often, and among
// those the one that has gone longest without being used. Every operation takes constant time.
package lfucache

import (
	"algoviz"
	"slices"
	"strconv"
)

// lfuCache holds at most capacity keys with their values, for a capacity of at least 1. Keys
// and values are integers.
//
// A table entry holds a key, its value, how often the key has been used, and the key's node.
// The traced table shows the first two; the others are kept beside it in usesAt and nodeAt.
//
// For every number of uses there is a doubly linked list of the keys used that often, from the
// least to the most recently used. Each list starts with a header node that holds no key, so
// that linking and unlinking never meet an empty list: "newer" links lead from the header down
// the list and "parent" links lead back.
type lfuCache struct {
	t        *algoviz.Tracer
	capacity int
	table    *algoviz.Buckets
	// usesAt[bucket][i] and nodeAt[bucket][i] go with entry i of the bucket.
	usesAt  [][]int
	nodeAt  [][]*algoviz.Node
	nodes   *algoviz.Nodes
	headers []*algoviz.Node // headers[u-1] starts the list of the keys used u times
	last    []*algoviz.Node // last[u-1] ends that list: its header, while the list is empty
	least   int             // the smallest number of uses of any key in the cache
	size    int
}

func newLfuCache(t *algoviz.Tracer, capacity, buckets int) *lfuCache {
	c := &lfuCache{t: t, capacity: capacity, table: t.Buckets("table", buckets)}
	c.usesAt = make([][]int, buckets)
	c.nodeAt = make([][]*algoviz.Node, buckets)
	c.nodes = t.Nodes("lists", "tree")
	c.addList()
	return c
}

// addList starts the list for one more use than the longest-used key has had so far.
func (c *lfuCache) addList() {
	uses := len(c.headers) + 1
	header := c.nodes.Create(uses, "×"+strconv.Itoa(uses))
	c.headers = append(c.headers, header)
	c.last = append(c.last, header)
}

// findBucket hashes the key and goes to its bucket.
func (c *lfuCache) findBucket(key int) int {
	bucket := key % c.table.Count()
	c.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(c.table.Count())+" = "+strconv.Itoa(bucket))
	c.table.Probe(bucket)
	return bucket
}

// position is where the key is in the bucket's chain, or -1.
func (c *lfuCache) position(bucket, key int) int {
	for i := 0; i < c.table.Size(bucket); i++ {
		if c.table.Key(bucket, i) == key {
			return i
		}
	}
	return -1
}

// get returns the value cached for a key, and false if there is none. A hit counts as one
// more use of the key.
func (c *lfuCache) get(key int) (int, bool) {
	bucket := c.findBucket(key)
	i := c.position(bucket, key)
	if i == -1 {
		c.t.Note("Miss: " + strconv.Itoa(key) + " is not in the cache")
		return 0, false
	}
	c.use(bucket, i)
	return c.table.Value(bucket, i), true
}

// put caches a value for a key. Changing the value of a cached key counts as a use of it.
func (c *lfuCache) put(key, value int) {
	bucket := c.findBucket(key)
	i := c.position(bucket, key)
	if i != -1 {
		c.table.SetValue(bucket, i, value)
		c.use(bucket, i)
		return
	}
	if c.size == c.capacity {
		c.evict() // before the new key goes in: with its single use, it would be the victim itself
	}
	c.table.PutValue(bucket, key, value)
	node := c.nodes.Create(key)
	c.usesAt[bucket] = append(c.usesAt[bucket], 1)
	c.nodeAt[bucket] = append(c.nodeAt[bucket], node)
	c.append(node, 1)
	c.setLeast(1)
	c.size++
}

// use counts one more use of an entry: it moves its node to the end of the next list.
func (c *lfuCache) use(bucket, i int) {
	node := c.nodeAt[bucket][i]
	uses := c.usesAt[bucket][i]
	before := node.Parent()
	after := node.Child("newer")
	if uses == len(c.headers) {
		c.addList()
	}
	c.append(node, uses+1) // join the next list first, then close the gap in the old one
	c.closeGap(before, after, uses)
	if after != nil {
		node.SetChild("newer", nil)
	}
	c.usesAt[bucket][i] = uses + 1
	if uses == c.least && c.last[uses-1] == c.headers[uses-1] {
		c.setLeast(uses + 1) // that was the last of the least used keys
	}
}

// setLeast remembers the smallest number of uses of any key.
func (c *lfuCache) setLeast(uses int) {
	if uses != c.least {
		c.least = uses
		c.t.Set("least uses", uses)
	}
}

// append links a node in at the end of the list for uses: it is the most recently used key there.
func (c *lfuCache) append(node *algoviz.Node, uses int) {
	end := c.last[uses-1]
	end.SetChild("newer", node)
	node.SetParent(end)
	c.last[uses-1] = node
}

// closeGap joins the two neighbours of a node that leaves the list for uses. Nothing is
// searched for.
func (c *lfuCache) closeGap(before, after *algoviz.Node, uses int) {
	before.SetChild("newer", after)
	if after == nil {
		c.last[uses-1] = before
	} else {
		after.SetParent(before)
	}
}

// evict drops the first key of the list for the smallest number of uses.
func (c *lfuCache) evict() {
	c.t.Note("The cache is full: of the keys used least often, evict the least recently used")
	node := c.headers[c.least-1].Child("newer")
	node.Mark("rejected")
	key := node.Value()
	bucket := c.findBucket(key)
	i := c.position(bucket, key)
	c.table.Remove(bucket, i)
	c.usesAt[bucket] = slices.Delete(c.usesAt[bucket], i, i+1)
	c.nodeAt[bucket] = slices.Delete(c.nodeAt[bucket], i, i+1)
	c.closeGap(c.headers[c.least-1], node.Child("newer"), c.least)
	c.nodes.Free(node)
	c.size--
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	cache := newLfuCache(t, input.Get("capacity").Int(), input.Get("buckets").Int())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		key := operation.At(1).Int()
		if name == "get" {
			cache.get(key)
		} else if name == "put" {
			cache.put(key, operation.At(2).Int())
		}
	}
}
