// A sparse set: a set of small integers kept in two arrays that need no initialising, with
// constant-time insert, remove, membership test and clear.
package sparseset

import (
	"algoviz"
	"strconv"
	"strings"
)

// sparseSet is a set of integers from 0 to universe - 1.
//
// dense[0..n-1] lists the members in no particular order, and sparse[x] says where x is in
// dense. Neither array is ever cleared: x is a member exactly when the two agree,
// sparse[x] < n and dense[sparse[x]] == x, whatever else the arrays hold.
type sparseSet struct {
	t      *algoviz.Tracer
	dense  *algoviz.Array
	sparse *algoviz.Array
	n      int
}

func newSparseSet(t *algoviz.Tracer, universe int, prng *algoviz.Prng) *sparseSet {
	// Fresh memory holds whatever was there before: stand-in garbage from the generator.
	denseGarbage := garbage(prng, universe)
	sparseGarbage := garbage(prng, universe)
	s := &sparseSet{t: t, dense: t.Array("dense", denseGarbage), sparse: t.Array("sparse", sparseGarbage)}
	s.dense.Extent(s.n, universe)
	t.Set("n", s.n)
	return s
}

func garbage(prng *algoviz.Prng, universe int) []int {
	values := make([]int, universe)
	for k := range values {
		values[k] = prng.NextInt(universe)
	}
	return values
}

// find returns where x is in dense, or -1. The cross-check that makes garbage harmless.
func (s *sparseSet) find(x int) int {
	s.sparse.Pointer("x", x)
	i := s.sparse.Get(x)
	n := strconv.Itoa(s.n)
	if i >= s.n {
		s.t.Set("check", "sparse["+strconv.Itoa(x)+"] = "+strconv.Itoa(i)+", not below n = "+n+": not a member")
		return -1
	}
	s.dense.Pointer("i", i)
	member := s.dense.Get(i)
	if member != x {
		s.t.Set("check", "sparse["+strconv.Itoa(x)+"] = "+strconv.Itoa(i)+" < "+n+", but dense["+strconv.Itoa(i)+"] = "+
			strconv.Itoa(member)+", not "+strconv.Itoa(x)+": not a member")
		return -1
	}
	s.t.Set("check", "sparse["+strconv.Itoa(x)+"] = "+strconv.Itoa(i)+" < "+n+" and dense["+strconv.Itoa(i)+"] = "+
		strconv.Itoa(x)+": a member")
	return i
}

func (s *sparseSet) done() {
	s.sparse.Pointer("x", -1)
	s.dense.Pointer("i", -1)
}

func (s *sparseSet) contains(x int) bool {
	found := s.find(x)
	s.done()
	return found != -1
}

// insert adds x at the end of dense. It returns false if it was already a member.
func (s *sparseSet) insert(x int) bool {
	if s.find(x) != -1 {
		s.done()
		return false
	}
	s.dense.Set(s.n, x)
	s.sparse.Set(x, s.n)
	s.n++
	s.dense.Extent(s.n, s.dense.Len())
	s.t.Set("n", s.n)
	s.done()
	return true
}

// remove moves the last member into x's place in dense. It returns false if x was not a member.
func (s *sparseSet) remove(x int) bool {
	i := s.find(x)
	if i == -1 {
		s.done()
		return false
	}
	last := s.dense.Get(s.n - 1)
	s.dense.Set(i, last)
	s.sparse.Set(last, i)
	s.n--
	s.dense.Extent(s.n, s.dense.Len())
	s.t.Set("n", s.n)
	s.done()
	return true
}

// clear empties the set in one step: nothing is erased, n just goes back to 0.
func (s *sparseSet) clear() {
	s.n = 0
	s.dense.Extent(s.n, s.dense.Len())
	s.t.Set("n", s.n)
	s.t.Set("check", nil)
}

// members returns the members in the order dense holds them: a walk over n entries, not the universe.
func (s *sparseSet) members() []int {
	var found []int
	var shown strings.Builder
	for i := 0; i < s.n; i++ {
		found = append(found, s.dense.Get(i))
		if i > 0 {
			shown.WriteString(" ")
		}
		shown.WriteString(strconv.Itoa(found[i]))
		s.t.Set("members", shown.String())
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := newSparseSet(t, input.Get("universe").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
	for _, operation := range input.Get("operations").Items() {
		switch name := operation.At(0).Str(); name {
		case "insert":
			items.insert(operation.At(1).Int())
		case "remove":
			items.remove(operation.At(1).Int())
		case "contains":
			items.contains(operation.At(1).Int())
		case "clear":
			items.clear()
		case "members":
			items.members()
		default:
			panic("unknown operation: " + name)
		}
	}
}
