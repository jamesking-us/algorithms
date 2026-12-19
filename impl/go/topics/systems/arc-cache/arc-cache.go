// Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
// and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
// from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
// moves the target size p of T1 towards that side.
package arccache

import (
	"slices"
	"strconv"

	"algoviz"
)

type outcome int

const (
	hit outcome = iota
	ghost
	miss
)

// pageList is one of ARC's four lists, least recently used first, drawn as a linked list.
type pageList struct {
	nodes *algoviz.Nodes
	label *algoviz.Node
	items []*algoviz.Node
}

func newPageList(t *algoviz.Tracer, name string) *pageList {
	l := &pageList{}
	l.nodes = t.Nodes(name, "list")
	// The first node only carries the list's name; the pages hang off it.
	l.label = l.nodes.Create(0, name)
	l.nodes.Pointer("head", l.label)
	return l
}

func (l *pageList) size() int {
	return len(l.items)
}

// find returns where the page is in the list, or -1. A cache finds it with a hash table, so this is not traced.
func (l *pageList) find(page int) int {
	for i := 0; i < len(l.items); i++ {
		if l.items[i].Peek() == page {
			return i
		}
	}
	return -1
}

// push adds a page at the most recently used end.
func (l *pageList) push(page int) {
	node := l.nodes.Create(page)
	last := l.label
	if len(l.items) > 0 {
		last = l.items[len(l.items)-1]
	}
	last.SetNext(node)
	l.items = append(l.items, node)
}

// remove takes out the page at position i (0 is the least recently used) and returns it.
func (l *pageList) remove(i int) int {
	node := l.items[i]
	l.items = slices.Delete(l.items, i, i+1)
	page := node.Peek()
	before := l.label
	if i > 0 {
		before = l.items[i-1]
	}
	before.SetNext(node.Next())
	l.nodes.Free(node)
	return page
}

type arc struct {
	t  *algoviz.Tracer
	c  int
	p  int // the target size of T1
	t1 *pageList
	t2 *pageList
	b1 *pageList
	b2 *pageList
}

func newArc(t *algoviz.Tracer, capacity int) *arc {
	a := &arc{t: t, c: capacity, p: 0}
	a.t1 = newPageList(t, "T1")
	a.t2 = newPageList(t, "T2")
	a.b1 = newPageList(t, "B1")
	a.b2 = newPageList(t, "B2")
	t.Set("p", a.p)
	return a
}

// request serves one reference. Return hit, ghost (a miss remembered by a ghost list) or miss.
func (a *arc) request(page int) outcome {
	i := a.t1.find(page)
	if i >= 0 {
		a.t1.remove(i) // seen twice now: it moves to T2
		a.t2.push(page)
		return hit
	}
	i = a.t2.find(page)
	if i >= 0 {
		a.t2.remove(i)
		a.t2.push(page)
		return hit
	}

	i = a.b1.find(page)
	if i >= 0 {
		// Evicted from T1 too soon: T1 should be bigger.
		delta := 1
		if a.b1.size() < a.b2.size() {
			delta = a.b2.size() / a.b1.size()
		}
		a.p = min(a.c, a.p+delta)
		a.t.Set("p", a.p)
		a.replace(false)
		a.b1.remove(i)
		a.t2.push(page)
		return ghost
	}
	i = a.b2.find(page)
	if i >= 0 {
		// Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
		delta := 1
		if a.b2.size() < a.b1.size() {
			delta = a.b1.size() / a.b2.size()
		}
		a.p = max(0, a.p-delta)
		a.t.Set("p", a.p)
		a.replace(true)
		a.b2.remove(i)
		a.t2.push(page)
		return ghost
	}

	// A page not seen lately. Make room, and keep the ghost lists within their bounds.
	if a.t1.size()+a.b1.size() == a.c {
		if a.t1.size() < a.c {
			a.b1.remove(0)
			a.replace(false)
		} else {
			a.t1.remove(0) // B1 is empty and T1 fills the cache: its oldest page is forgotten
		}
	} else {
		total := a.t1.size() + a.t2.size() + a.b1.size() + a.b2.size()
		if total >= a.c {
			if total == 2*a.c {
				a.b2.remove(0)
			}
			a.replace(false)
		}
	}
	a.t1.push(page)
	return miss
}

// replace evicts from the cache: from T1 if it is over its target p, otherwise from T2. The page
// is remembered at the recent end of the matching ghost list.
func (a *arc) replace(inB2 bool) {
	size := a.t1.size()
	if size > 0 && (size > a.p || (inB2 && size == a.p)) {
		a.b1.push(a.t1.remove(0))
	} else {
		a.b2.push(a.t2.remove(0))
	}
}

// lruStep makes one reference to a plain LRU cache, least recently used first. Untraced. Return whether it hit.
func lruStep(recent *[]int, page, capacity int) bool {
	i := slices.Index(*recent, page)
	found := i >= 0
	if found {
		*recent = slices.Delete(*recent, i, i+1)
	}
	if !found && len(*recent) == capacity {
		*recent = slices.Delete(*recent, 0, 1)
	}
	*recent = append(*recent, page)
	return found
}

// compare serves the references with ARC and with LRU, side by side. Return the hits of each.
func compare(references []int, capacity int, t *algoviz.Tracer) []int {
	columns := []string{}
	for _, page := range references {
		columns = append(columns, strconv.Itoa(page))
	}
	table := t.Table("hits", []string{"ARC", "LRU"}, columns)
	chart := t.Plot("target", []string{"p", "T1 size"}, "reference", "pages")
	cache := newArc(t, capacity)
	var recent []int
	hits := []int{0, 0}
	for now := 0; now < len(references); now++ {
		page := references[now]
		result := cache.request(page)
		table.Set(0, now, page)
		switch result {
		case hit:
			hits[0]++
			t.Set("ARC hits", hits[0])
			table.Mark(0, now, "target")
		case ghost:
			table.Mark(0, now, "pivot")
		default:
			table.Mark(0, now, "frontier")
		}
		table.Set(1, now, page)
		if lruStep(&recent, page, capacity) {
			hits[1]++
			t.Set("LRU hits", hits[1])
			table.Mark(1, now, "target")
		} else {
			table.Mark(1, now, "frontier")
		}
		chart.Add("p", float64(now), float64(cache.p))
		chart.Add("T1 size", float64(now), float64(cache.t1.size()))
	}
	return hits
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Hit")
	t.Legend("frontier", "Miss")
	t.Legend("pivot", "Ghost hit")
	compare(input.Get("references").Ints(), input.Get("capacity").Int(), t)
}
