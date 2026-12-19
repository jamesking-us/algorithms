// An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?".
package orderedset

import (
	"algoviz"
	"strconv"
)

// orderedSet is a set of integers kept in a binary search tree.
//
// A hash set can only say whether a key is present. This one can also find the smallest and
// largest keys, the nearest key on either side of a value, and every key in a range.
type orderedSet struct {
	t         *algoviz.Tracer
	nodes     *algoviz.Nodes
	root      *algoviz.Node
	count     int
	shown     []*algoviz.Node // nodes marked by the last range query
	bestShown bool
}

func newOrderedSet(t *algoviz.Tracer) *orderedSet {
	return &orderedSet{t: t, nodes: t.Nodes("tree", "tree")}
}

// tidy takes down what the previous query left on screen.
func (s *orderedSet) tidy() {
	if s.bestShown {
		s.nodes.Drop("best")
		s.bestShown = false
	}
	for _, node := range s.shown {
		node.Mark("idle")
	}
	s.shown = s.shown[:0]
}

// add adds a key. It returns false if it was already there.
func (s *orderedSet) add(key int) bool {
	s.tidy()
	if s.root == nil {
		s.root = s.nodes.Create(key)
		s.nodes.Pointer("root", s.root)
		s.count++
		return true
	}
	cur := s.root
	for {
		s.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			s.nodes.Drop("cur")
			return false
		}
		if key < here {
			if cur.Left() == nil {
				cur.SetLeft(s.nodes.Create(key))
				break
			}
			cur = cur.Left()
		} else {
			if cur.Right() == nil {
				cur.SetRight(s.nodes.Create(key))
				break
			}
			cur = cur.Right()
		}
	}
	s.nodes.Drop("cur")
	s.count++
	return true
}

func (s *orderedSet) contains(key int) bool {
	s.tidy()
	cur := s.root
	found := false
	for cur != nil && !found {
		s.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			found = true
		} else if key < here {
			cur = cur.Left()
		} else {
			cur = cur.Right()
		}
	}
	if s.root != nil {
		s.nodes.Drop("cur")
	}
	return found
}

// first returns the smallest key: keep going left. False if the set is empty.
func (s *orderedSet) first() (int, bool) {
	s.tidy()
	if s.root == nil {
		return 0, false
	}
	cur := s.root
	s.nodes.Pointer("cur", cur)
	for cur.Left() != nil {
		cur = cur.Left()
		s.nodes.Pointer("cur", cur)
	}
	key := cur.Value()
	s.nodes.Drop("cur")
	return key, true
}

// last returns the largest key: keep going right. False if the set is empty.
func (s *orderedSet) last() (int, bool) {
	s.tidy()
	if s.root == nil {
		return 0, false
	}
	cur := s.root
	s.nodes.Pointer("cur", cur)
	for cur.Right() != nil {
		cur = cur.Right()
		s.nodes.Pointer("cur", cur)
	}
	key := cur.Value()
	s.nodes.Drop("cur")
	return key, true
}

// floor returns the largest key that is x or smaller, and false if every key is larger.
func (s *orderedSet) floor(x int) (int, bool) {
	s.tidy()
	var best *algoviz.Node
	cur := s.root
	for cur != nil {
		s.nodes.Pointer("cur", cur)
		here := cur.Value()
		if here > x {
			cur = cur.Left() // too large, and so is everything to its right
		} else {
			// Small enough. Anything better is larger than this key, so it is to the right.
			best = cur
			s.nodes.Pointer("best", best)
			s.bestShown = true
			if here == x {
				break
			}
			cur = cur.Right()
		}
	}
	if s.root != nil {
		s.nodes.Drop("cur")
	}
	if best == nil {
		return 0, false
	}
	return best.Peek(), true
}

// ceiling returns the smallest key that is x or larger, and false if every key is smaller.
func (s *orderedSet) ceiling(x int) (int, bool) {
	s.tidy()
	var best *algoviz.Node
	cur := s.root
	for cur != nil {
		s.nodes.Pointer("cur", cur)
		here := cur.Value()
		if here < x {
			cur = cur.Right() // too small, and so is everything to its left
		} else {
			// Large enough. Anything better is smaller than this key, so it is to the left.
			best = cur
			s.nodes.Pointer("best", best)
			s.bestShown = true
			if here == x {
				break
			}
			cur = cur.Left()
		}
	}
	if s.root != nil {
		s.nodes.Drop("cur")
	}
	if best == nil {
		return 0, false
	}
	return best.Peek(), true
}

// keyRange appends every key from low to high, in increasing order, to the output.
func (s *orderedSet) keyRange(low, high int, out *algoviz.List[int]) {
	s.tidy()
	s.collect(s.root, low, high, out)
}

func (s *orderedSet) collect(node *algoviz.Node, low, high int, out *algoviz.List[int]) {
	if node == nil {
		return
	}
	s.t.Enter("collect", "node", node.Peek())
	here := node.Value()
	if low < here {
		s.collect(node.Left(), low, high, out) // the left subtree may hold keys in the range
	}
	if low <= here && here <= high {
		out.Append(here)
		node.Mark("path")
		s.shown = append(s.shown, node)
	}
	if here < high {
		s.collect(node.Right(), low, high, out) // and so may the right
	}
	s.t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	keys := newOrderedSet(t)
	var result *algoviz.List[int]
	for _, operation := range input.Get("operations").Items() {
		switch name := operation.At(0).Str(); name {
		case "add":
			keys.add(operation.At(1).Int())
		case "contains":
			keys.contains(operation.At(1).Int())
		case "first":
			if key, ok := keys.first(); ok {
				t.Note("The smallest key is " + strconv.Itoa(key))
			} else {
				t.Note("The set is empty")
			}
		case "last":
			if key, ok := keys.last(); ok {
				t.Note("The largest key is " + strconv.Itoa(key))
			} else {
				t.Note("The set is empty")
			}
		case "floor":
			x := operation.At(1).Int()
			if key, ok := keys.floor(x); ok {
				t.Note("The largest key that is " + strconv.Itoa(x) + " or smaller is " + strconv.Itoa(key))
			} else {
				t.Note("No key is " + strconv.Itoa(x) + " or smaller")
			}
		case "ceiling":
			x := operation.At(1).Int()
			if key, ok := keys.ceiling(x); ok {
				t.Note("The smallest key that is " + strconv.Itoa(x) + " or larger is " + strconv.Itoa(key))
			} else {
				t.Note("No key is " + strconv.Itoa(x) + " or larger")
			}
		case "range":
			if result == nil {
				result = t.List("result")
			}
			keys.keyRange(operation.At(1).Int(), operation.At(2).Int(), result)
		default:
			panic("unknown operation: " + name)
		}
	}
}
