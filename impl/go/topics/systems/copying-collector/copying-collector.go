// Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
// to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
// to. Each copy leaves a forwarding address behind, so an object is copied once however many
// pointers lead to it. What is left in from-space is garbage, and the whole space is free at once.
package copyingcollector

import (
	"strconv"

	"algoviz"
)

const null = -1 // a pointer to nothing

// cheney holds two semispaces of words. An object is a header word holding its number of pointer
// fields, followed by the fields, each the address of another object in the same space or null.
type cheney struct {
	fromSpace *algoviz.Array
	toSpace   *algoviz.Array
	roots     *algoviz.Array
	nameAt    map[int]string
	forwarded []bool // the tag that tells a forwarding address from a header
	free      int    // the next free word in to-space
}

func newCheney(t *algoviz.Tracer, objects, rootNames algoviz.JSON) *cheney {
	h := &cheney{nameAt: map[int]string{}}
	address := map[string]int{}
	at := 0
	for _, object := range objects.Items() {
		address[object.At(0).Str()] = at
		at += 1 + object.At(1).Len()
	}
	var layout []int
	for _, object := range objects.Items() {
		layout = append(layout, object.At(1).Len())
		for _, target := range object.At(1).Items() {
			if target.IsNull() {
				layout = append(layout, null)
			} else {
				layout = append(layout, address[target.Str()])
			}
		}
	}
	h.fromSpace = t.Array("from-space", layout)
	h.toSpace = t.Array("to-space", make([]int, len(layout)))
	rootAddresses := make([]int, rootNames.Len())
	for i := range rootAddresses {
		name := rootNames.At(i)
		if name.IsNull() {
			rootAddresses[i] = null
		} else {
			rootAddresses[i] = address[name.Str()]
		}
	}
	h.roots = t.Array("roots", rootAddresses)
	for _, object := range objects.Items() {
		name := object.At(0).Str()
		start := address[name]
		h.nameAt[start] = name
		h.fromSpace.Range(name, start, start+object.At(1).Len())
	}
	h.toSpace.Extent(0, len(layout))
	h.forwarded = make([]bool, len(layout))
	return h
}

// collect evacuates everything reachable into to-space. It returns the number of words copied.
func (h *cheney) collect() int {
	for i := 0; i < h.roots.Len(); i++ {
		root := h.roots.Get(i)
		if root != null {
			moved := h.forward(root)
			h.roots.Set(i, moved)
		}
	}
	scan := 0
	h.toSpace.Pointer("scan", scan)
	for scan < h.free {
		// Between scan and free lie copied objects whose fields still point into from-space.
		fields := h.toSpace.Get(scan)
		for k := 1; k <= fields; k++ {
			target := h.toSpace.Get(scan + k)
			if target != null {
				moved := h.forward(target)
				h.toSpace.Set(scan+k, moved)
			}
		}
		for k := 0; k <= fields; k++ {
			h.toSpace.Mark(scan+k, "visited")
		}
		scan += fields + 1
		h.toSpace.Pointer("scan", scan)
	}
	return h.free
}

// forward returns the to-space address of the object at from-space address p, copying it if this
// is the first visit.
func (h *cheney) forward(p int) int {
	if h.forwarded[p] {
		return h.fromSpace.Get(p) // copied already: its header now holds the new address
	}
	next := h.free
	fields := h.fromSpace.Get(p)
	h.toSpace.Set(next, fields)
	for k := 1; k <= fields; k++ {
		word := h.fromSpace.Get(p + k)
		h.toSpace.Set(next+k, word)
	}
	h.free = next + fields + 1
	h.toSpace.Pointer("free", h.free)
	h.toSpace.Range(h.nameAt[p], next, next+fields)
	for k := 0; k <= fields; k++ {
		h.toSpace.Mark(next+k, "frontier")
	}
	h.fromSpace.Set(p, next) // leave the forwarding address in the old header
	h.forwarded[p] = true
	h.fromSpace.Mark(p, "done")
	return next
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Copied, fields not yet scanned")
	t.Legend("visited", "Copied and scanned")
	t.Legend("done", "Forwarding address")
	heap := newCheney(t, input.Get("objects"), input.Get("roots"))
	size := heap.fromSpace.Len()
	copied := heap.collect()
	t.Set("copied", strconv.Itoa(copied)+" of "+strconv.Itoa(size)+" words")
	t.Note("Every reachable object is in to-space; the other " + strconv.Itoa(size-copied) +
		" words of from-space were garbage. The spaces now swap roles")
	heap.fromSpace.Extent(0, size)
}
