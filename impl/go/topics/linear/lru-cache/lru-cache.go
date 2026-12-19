// An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
// in order of use, so the least recently used one can be evicted when the cache is full.
package lrucache

import (
	"algoviz"
	"slices"
	"strconv"
)

// lruCache holds at most capacity keys with their values. Keys and values are integers.
//
// A table entry holds a key, its value and the key's node in the list. The traced table shows
// the first two; the nodes are kept beside it in nodeAt.
type lruCache struct {
	t        *algoviz.Tracer
	capacity int
	table    *algoviz.Buckets
	nodeAt   [][]*algoviz.Node // nodeAt[bucket][i] goes with entry i
	nodes    *algoviz.Nodes
	head     *algoviz.Node // the most recently used key
	tail     *algoviz.Node // the least recently used key
	size     int
}

func newLruCache(t *algoviz.Tracer, capacity, buckets int) *lruCache {
	c := &lruCache{t: t, capacity: capacity, table: t.Buckets("table", buckets)}
	c.nodeAt = make([][]*algoviz.Node, buckets)
	c.nodes = t.Nodes("list", "list")
	return c
}

// findBucket hashes the key and goes to its bucket.
func (c *lruCache) findBucket(key int) int {
	bucket := key % c.table.Count()
	c.t.Set("hash", strconv.Itoa(key)+" mod "+strconv.Itoa(c.table.Count())+" = "+strconv.Itoa(bucket))
	c.table.Probe(bucket)
	return bucket
}

// position is where the key is in the bucket's chain, or -1.
func (c *lruCache) position(bucket, key int) int {
	for i := 0; i < c.table.Size(bucket); i++ {
		if c.table.Key(bucket, i) == key {
			return i
		}
	}
	return -1
}

// get returns the value cached for a key, and false if there is none. A hit makes the key the
// most recently used.
func (c *lruCache) get(key int) (int, bool) {
	bucket := c.findBucket(key)
	i := c.position(bucket, key)
	if i == -1 {
		c.t.Note("Miss: " + strconv.Itoa(key) + " is not in the cache")
		return 0, false
	}
	c.moveToFront(c.nodeAt[bucket][i])
	return c.table.Value(bucket, i), true
}

// put caches a value for a key, making the key the most recently used.
func (c *lruCache) put(key, value int) {
	bucket := c.findBucket(key)
	i := c.position(bucket, key)
	if i != -1 {
		c.table.SetValue(bucket, i, value)
		c.moveToFront(c.nodeAt[bucket][i])
		return
	}
	c.table.PutValue(bucket, key, value)
	node := c.nodes.Create(key)
	c.nodeAt[bucket] = append(c.nodeAt[bucket], node)
	c.pushFront(node)
	c.size++
	if c.size > c.capacity {
		c.evict()
	}
}

// pushFront links a new node in before the head.
func (c *lruCache) pushFront(node *algoviz.Node) {
	if c.head == nil {
		c.tail = node
		c.nodes.Pointer("tail", c.tail)
	} else {
		node.SetNext(c.head)
		c.head.SetPrev(node)
	}
	c.head = node
	c.nodes.Pointer("head", c.head)
}

// moveToFront unlinks a node from where it is and links it in before the head. Nothing is
// searched for.
func (c *lruCache) moveToFront(node *algoviz.Node) {
	if node == c.head {
		return
	}
	before := node.Prev()
	after := node.Next()
	before.SetNext(after)
	if after == nil {
		c.tail = before
		c.nodes.Pointer("tail", c.tail)
	} else {
		after.SetPrev(before)
	}
	node.SetPrev(nil)
	node.SetNext(c.head)
	c.head.SetPrev(node)
	c.head = node
	c.nodes.Pointer("head", c.head)
}

// evict drops the least recently used key: the one in the tail node.
func (c *lruCache) evict() {
	c.t.Note("One key too many: evict the least recently used, at the tail")
	node := c.tail
	key := node.Value()
	bucket := c.findBucket(key)
	i := c.position(bucket, key)
	c.table.Remove(bucket, i)
	c.nodeAt[bucket] = slices.Delete(c.nodeAt[bucket], i, i+1)
	c.tail = node.Prev()
	c.nodes.Pointer("tail", c.tail)
	if c.tail == nil {
		c.head = nil
		c.nodes.Pointer("head", c.head)
	} else {
		c.tail.SetNext(nil)
	}
	c.nodes.Free(node)
	c.size--
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	cache := newLruCache(t, input.Get("capacity").Int(), input.Get("buckets").Int())
	for _, operation := range input.Get("operations").Items() {
		switch name := operation.At(0).Str(); name {
		case "get":
			cache.get(operation.At(1).Int())
		case "put":
			cache.put(operation.At(1).Int(), operation.At(2).Int())
		default:
			panic("unknown operation: " + name)
		}
	}
}
