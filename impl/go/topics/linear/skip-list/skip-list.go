// A skip list: a sorted linked list with express lanes, built by tossing coins.
package skiplist

import "algoviz"

// links is the name of the link at each level. Level 0 is the ordinary list; the others are
// express lanes.
var links = []string{"next", "L1", "L2", "L3"}

// skipList holds sorted keys in a linked list where some nodes also link far ahead.
//
// Every node is on level 0. Each node is also on level 1 with probability one half, on level 2
// with probability one quarter, and so on, decided by coin tosses when it is made.
type skipList struct {
	t         *algoviz.Tracer
	maxHeight int
	prng      *algoviz.Prng
	nodes     *algoviz.Nodes
	head      *algoviz.Node
	height    int // the number of levels in use
}

func newSkipList(t *algoviz.Tracer, maxHeight int, prng *algoviz.Prng) *skipList {
	s := &skipList{t: t, maxHeight: maxHeight, prng: prng, nodes: t.Nodes("list", "list"), height: 1}
	// A node before every key, tall enough to start every lane.
	s.head = s.nodes.Create(0, "start")
	s.nodes.Pointer("head", s.head)
	return s
}

// predecessors returns, at each level, the last node whose key is less than key. Found from the
// top lane down.
func (s *skipList) predecessors(key int) []*algoviz.Node {
	before := make([]*algoviz.Node, s.maxHeight)
	for i := range before {
		before[i] = s.head
	}
	cur := s.head
	s.nodes.Pointer("cur", cur)
	for level := s.height - 1; level >= 0; level-- {
		s.t.Set("level", level)
		ahead := cur.Child(links[level])
		for ahead != nil && ahead.Value() < key {
			cur = ahead
			s.nodes.Pointer("cur", cur)
			ahead = cur.Child(links[level])
		}
		before[level] = cur
	}
	return before
}

func (s *skipList) contains(key int) bool {
	before := s.predecessors(key)
	ahead := before[0].Next()
	s.nodes.Drop("cur")
	return ahead != nil && ahead.Peek() == key
}

// insert adds a key at a height chosen by coin tosses. It returns false if it was already there.
func (s *skipList) insert(key int) bool {
	before := s.predecessors(key)
	ahead := before[0].Next()
	if ahead != nil && ahead.Peek() == key {
		s.nodes.Drop("cur")
		return false
	}
	tossed := s.tossHeight()
	s.t.Set("height", tossed)
	if tossed > s.height {
		s.height = tossed // the lanes above start at the head, which `before` already holds
	}
	node := s.nodes.Create(key)
	for level := 0; level < tossed; level++ {
		after := before[level].Child(links[level])
		if after != nil {
			node.SetChild(links[level], after)
		}
		before[level].SetChild(links[level], node)
	}
	s.nodes.Drop("cur")
	return true
}

// remove unlinks a key from every lane it is on. It returns false if it was not there.
func (s *skipList) remove(key int) bool {
	before := s.predecessors(key)
	target := before[0].Next()
	if target == nil || target.Peek() != key {
		s.nodes.Drop("cur")
		return false
	}
	for level := 0; level < s.height; level++ {
		if before[level].Child(links[level]) != target {
			break
		}
		before[level].SetChild(links[level], target.Child(links[level]))
	}
	s.nodes.Free(target)
	for s.height > 1 && s.head.Child(links[s.height-1]) == nil {
		s.height--
	}
	s.nodes.Drop("cur")
	return true
}

// tossHeight is one level, and one more for each head tossed in a row, up to the limit.
func (s *skipList) tossHeight() int {
	tossed := 1
	for tossed < s.maxHeight && s.prng.NextInt(2) == 1 {
		tossed++
	}
	return tossed
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := newSkipList(t, input.Get("max_height").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		key := operation.At(1).Int()
		switch name {
		case "insert":
			items.insert(key)
		case "contains":
			items.contains(key)
		case "remove":
			items.remove(key)
		default:
			panic("unknown operation: " + name)
		}
	}
}
