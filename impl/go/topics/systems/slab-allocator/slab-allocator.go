// Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
// cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
// slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
// empty one, and only then takes a new page; a free can move a slab from full to partial or from
// partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
// pages back.
package slaballocator

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	full    = 0 // the lists of each cache
	partial = 1
	empty   = 2
	sizeCol = 0 // column 0 of the pages table shows which cache owns the page
)

type slab struct {
	page    int
	objects []string // the object in each slot, "" if it is free
}

func (s *slab) inUse() int {
	count := 0
	for _, name := range s.objects {
		if name != "" {
			count++
		}
	}
	return count
}

func (s *slab) isFull() bool {
	return s.inUse() == len(s.objects)
}

func (s *slab) firstFree() int {
	for slot, name := range s.objects {
		if name == "" {
			return slot
		}
	}
	return -1
}

type place struct {
	slab  *slab
	slot  int
	cache int
}

type slabAllocator struct {
	sizes    []int
	pageSize int
	t        *algoviz.Tracer
	views    [3]*algoviz.Buckets // full, partial and empty slabs
	pages    *algoviz.Grid
	lists    [][3][]*slab     // cache -> list -> slabs, as on screen
	owner    []int            // the cache that owns each page, -1 if it is free
	where    map[string]place // object -> its slab, slot and cache
}

func newSlabAllocator(sizes []int, pageSize, pageCount int, t *algoviz.Tracer) *slabAllocator {
	a := &slabAllocator{sizes: sizes, pageSize: pageSize, t: t, where: map[string]place{}}
	// One row of buckets per kind of list, with a bucket for each cache.
	var sizesShown []string
	for _, size := range sizes {
		sizesShown = append(sizesShown, strconv.Itoa(size))
	}
	kinds := []string{"full", "partial", "empty"}
	for kind := 0; kind < 3; kind++ {
		a.views[kind] = t.Buckets(kinds[kind]+" slabs", len(sizes), sizesShown...)
	}
	most := pageSize / sizes[0]
	var rows []string
	for p := 0; p < pageCount; p++ {
		rows = append(rows, "page "+strconv.Itoa(p))
	}
	cols := []string{"size"}
	for s := 0; s < most; s++ {
		cols = append(cols, strconv.Itoa(s))
	}
	a.pages = t.Table("pages", rows, cols)
	a.lists = make([][3][]*slab, len(sizes))
	a.owner = make([]int, pageCount)
	for p := range a.owner {
		a.owner[p] = -1
	}
	return a
}

// move moves a slab from one of its cache's lists to the end of another.
func (a *slabAllocator) move(s *slab, cache, source, target int) {
	index := slices.Index(a.lists[cache][source], s)
	a.lists[cache][source] = slices.Delete(a.lists[cache][source], index, index+1)
	a.views[source].Remove(cache, index)
	a.lists[cache][target] = append(a.lists[cache][target], s)
	a.views[target].PutValueLabelled(cache, s.page, s.inUse(), "p"+strconv.Itoa(s.page))
}

// showCount updates the count of objects in use shown beside a slab on its list.
func (a *slabAllocator) showCount(s *slab, cache, kind int) {
	a.views[kind].SetValue(cache, slices.Index(a.lists[cache][kind], s), s.inUse())
}

// newSlab takes the lowest free page and cuts it into slots for the cache's objects.
func (a *slabAllocator) newSlab(cache int) *slab {
	page := -1
	for p := range a.owner {
		if a.owner[p] < 0 {
			page = p
			break
		}
	}
	if page < 0 {
		return nil
	}
	a.owner[page] = cache
	s := &slab{page: page, objects: make([]string, a.pageSize/a.sizes[cache])}
	a.pages.Set(page, sizeCol, a.sizes[cache])
	for slot := range s.objects {
		a.pages.Mark(page, slot+1, "frontier") // a free slot
	}
	a.lists[cache][empty] = append(a.lists[cache][empty], s)
	a.views[empty].PutValueLabelled(cache, page, 0, "p"+strconv.Itoa(page))
	return s
}

// alloc places an object of size bytes in the smallest cache that fits it.
func (a *slabAllocator) alloc(name string, size int) bool {
	cache := 0
	for cache < len(a.sizes) && a.sizes[cache] < size {
		cache++
	}
	if cache == len(a.sizes) {
		a.t.Note("No cache holds objects of " + strconv.Itoa(size) + " bytes: " + name + " fails")
		return false
	}
	a.t.Set("cache", a.sizes[cache])
	a.views[partial].Probe(cache)
	var s *slab
	if len(a.lists[cache][partial]) > 0 {
		s = a.lists[cache][partial][0]
	} else {
		a.views[empty].Probe(cache)
		if len(a.lists[cache][empty]) == 0 && a.newSlab(cache) == nil {
			a.t.Note("Every page belongs to a slab and the " + strconv.Itoa(a.sizes[cache]) +
				"-byte cache has no free slot: " + name + " fails")
			return false
		}
		s = a.lists[cache][empty][0]
		a.move(s, cache, empty, partial)
	}
	slot := s.firstFree()
	s.objects[slot] = name
	a.pages.SetText(s.page, slot+1, name)
	a.pages.Mark(s.page, slot+1, "done")
	a.where[name] = place{s, slot, cache}
	if s.isFull() {
		a.move(s, cache, partial, full)
	} else {
		a.showCount(s, cache, partial)
	}
	return true
}

// free gives an object's slot back to its slab. A name that holds no object is ignored.
func (a *slabAllocator) free(name string) {
	p, ok := a.where[name]
	if !ok {
		return
	}
	delete(a.where, name)
	s := p.slab
	slot := p.slot
	cache := p.cache
	wasFull := s.isFull()
	s.objects[slot] = ""
	a.pages.Clear(s.page, slot+1)
	a.pages.Mark(s.page, slot+1, "frontier")
	if wasFull {
		a.move(s, cache, full, partial)
	}
	if s.inUse() == 0 {
		a.move(s, cache, partial, empty)
	} else if !wasFull {
		a.showCount(s, cache, partial)
	}
}

// reclaim gives the pages of every empty slab back. It returns how many were freed.
func (a *slabAllocator) reclaim() int {
	freed := 0
	for cache := range a.sizes {
		a.views[empty].Probe(cache)
		for len(a.lists[cache][empty]) > 0 {
			s := a.lists[cache][empty][0]
			a.lists[cache][empty] = slices.Delete(a.lists[cache][empty], 0, 1)
			a.views[empty].Remove(cache, 0)
			a.pages.Clear(s.page, sizeCol)
			for slot := range s.objects {
				a.pages.Mark(s.page, slot+1, "idle")
			}
			a.owner[s.page] = -1
			freed++
		}
	}
	a.t.Note("Reclaim: " + strconv.Itoa(freed) + " empty slabs give their pages back")
	return freed
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Free slot")
	t.Legend("done", "In use")
	allocator := newSlabAllocator(input.Get("sizes").Ints(), input.Get("page_size").Int(), input.Get("pages").Int(), t)
	for _, op := range input.Get("ops").Items() {
		switch op.At(0).Str() {
		case "alloc":
			allocator.alloc(op.At(1).Str(), op.At(2).Int())
		case "free":
			allocator.free(op.At(1).Str())
		default:
			allocator.reclaim()
		}
	}
}
