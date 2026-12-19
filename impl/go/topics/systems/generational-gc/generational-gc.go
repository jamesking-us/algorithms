// Generational garbage collection: most objects die young, so new objects go into a small nursery
// that is collected often and cheaply. A minor collection traces only the young objects, starting
// from the roots and from the remembered set, copies the survivors into the survivor space, and
// promotes an object that survives a second time into the old generation, which a minor collection
// never examines. The remembered set lists the old objects that point to young ones: the write
// barrier adds an old object to it whenever the program stores a pointer to a young object into it.
// Without the barrier, a young object reachable only from an old one is freed while still in use.
package generationalgc

import (
	"fmt"
	"slices"
	"strconv"

	"algoviz"
)

const (
	nurseryRow  = 0 // rows of the young generation table
	survivorRow = 1
	roots       = 0 // the graph node that stands for the roots
)

func slotNames(size int) []string {
	var names []string
	for k := 0; k < size; k++ {
		names = append(names, strconv.Itoa(k))
	}
	return names
}

type heap struct {
	t           *algoviz.Tracer
	size        int
	barrier     bool
	graph       *algoviz.Graph
	young       *algoviz.Grid
	old         *algoviz.List[string]
	remembered  *algoviz.Queue[string]
	names       []string       // by graph node
	number      map[string]int // by name
	where       []string       // "nursery", "survivor", "old" or "freed", by node
	refs        [][]int        // the objects each one points to, in the order stored
	recorded    []int          // the old objects in the remembered set
	nursery     []int
	survivors   []int
	collections int
	explained   map[string]bool
}

func newHeap(size int, barrier bool, t *algoviz.Tracer) *heap {
	h := &heap{
		t: t, size: size, barrier: barrier, graph: t.EmptyGraph("heap", true),
		names: []string{"roots"}, number: map[string]int{}, where: []string{"roots"}, refs: [][]int{nil},
		explained: map[string]bool{},
	}
	h.graph.AddNode("roots")
	h.young = t.Table("young generation", []string{"nursery", "survivor"}, slotNames(size))
	h.old = t.SymbolList("old generation")
	h.remembered = t.SymbolQueue("remembered set")
	return h
}

func (h *heap) oldObjects() int {
	count := 0
	for _, w := range h.where {
		if w == "old" {
			count++
		}
	}
	return count
}

func (h *heap) allocate(name string) {
	if len(h.nursery) == h.size {
		h.explain("full", "The nursery is full: a minor collection runs before "+name+" can be allocated")
		h.minor()
	}
	node := h.graph.AddNode(name)
	h.names = append(h.names, name)
	h.number[name] = node
	h.where = append(h.where, "nursery")
	h.refs = append(h.refs, nil)
	h.young.SetText(nurseryRow, len(h.nursery), name)
	h.nursery = append(h.nursery, node)
	h.graph.MarkNode(node, "frontier")
}

// link stores a pointer to target in source. The write barrier runs on every such store.
func (h *heap) link(source, target int) {
	if slices.Contains(h.refs[source], target) {
		return
	}
	h.refs[source] = append(h.refs[source], target)
	h.graph.AddEdge(source, target)
	if source != roots && h.where[source] == "old" && h.youngObject(target) {
		from, to := h.names[source], h.names[target]
		if !h.barrier {
			h.explain("no barrier", from+" is old and "+to+" young, but there is no write barrier: nothing records this pointer")
		} else if !slices.Contains(h.recorded, source) {
			h.recorded = append(h.recorded, source)
			h.remembered.Push(from)
			h.explain("barrier", from+" is old and now points to the young "+to+": the write barrier puts "+from+
				" in the remembered set")
		}
	}
}

func (h *heap) unlink(source, target int) {
	if i := slices.Index(h.refs[source], target); i >= 0 {
		h.refs[source] = slices.Delete(h.refs[source], i, i+1)
		h.graph.RemoveEdge(source, target)
	}
}

// minor traces the young objects from the roots and the remembered set, keeps the survivors and
// frees the rest.
func (h *heap) minor() {
	h.collections++
	h.t.Set("minor collections", h.collections)
	var reached []int
	reach := func(node int) {
		if h.youngObject(node) && !slices.Contains(reached, node) {
			reached = append(reached, node)
			h.graph.MarkNode(node, "visited")
		}
	}
	for target := range h.graph.Neighbors(roots) {
		reach(target)
	}
	var kept []int // remembered objects, scanned as if they were roots
	for !h.remembered.Empty() {
		node := h.number[h.remembered.Pop()]
		kept = append(kept, node)
		h.explain("scan", h.names[node]+" is in the remembered set: the collector follows its pointers as if it were a root, "+
			"without tracing the rest of the old generation")
		for target := range h.graph.Neighbors(node) {
			reach(target)
		}
	}
	for scanned := 0; scanned < len(reached); scanned++ { // the reached objects are the work list
		for target := range h.graph.Neighbors(reached[scanned]) {
			reach(target)
		}
	}
	var promoted, survivors []int
	for _, node := range reached {
		if h.where[node] == "survivor" {
			h.where[node] = "old"
			h.old.Append(h.names[node])
			h.graph.MarkNode(node, "done")
			promoted = append(promoted, node)
			h.explain("promote", h.names[node]+" has survived a second collection: it is promoted to the old generation and "+
				"no minor collection will look at it again")
		} else {
			survivors = append(survivors, node)
		}
	}
	var dead []int
	for _, space := range [][]int{h.nursery, h.survivors} {
		for _, node := range space {
			if !slices.Contains(reached, node) {
				dead = append(dead, node)
			}
		}
	}
	for _, node := range dead {
		h.where[node] = "freed"
		h.graph.MarkNode(node, "rejected")
		for _, target := range slices.Clone(h.refs[node]) {
			h.unlink(node, target)
		}
	}
	for k := range h.nursery {
		h.young.Clear(nurseryRow, k)
	}
	for k := range h.survivors {
		h.young.Clear(survivorRow, k)
	}
	for k, node := range survivors {
		h.where[node] = "survivor"
		h.young.SetText(survivorRow, k, h.names[node])
		h.graph.MarkNode(node, "frontier")
	}
	h.nursery = nil
	h.survivors = survivors
	h.recorded = nil
	for _, node := range append(kept, promoted...) { // old objects that still point into the young generation stay remembered
		pointsYoung := slices.ContainsFunc(h.refs[node], h.youngObject)
		if !slices.Contains(h.recorded, node) && pointsYoung {
			h.recorded = append(h.recorded, node)
			h.remembered.Push(h.names[node])
		}
	}
	for node := 1; node < len(h.names); node++ {
		for _, target := range h.refs[node] {
			if h.where[node] == "old" && slices.Contains(dead, target) {
				h.graph.MarkEdge(node, target, "rejected")
				h.t.Note(h.names[node] + " still points to " + h.names[target] +
					", which has just been freed: no root or remembered object led the collector to it")
			}
		}
	}
	h.t.Set("last collection", fmt.Sprintf("traced %d, freed %d, promoted %d", len(reached), len(dead), len(promoted)))
}

func (h *heap) youngObject(node int) bool {
	return h.where[node] == "nursery" || h.where[node] == "survivor"
}

func (h *heap) explain(key, text string) {
	if !h.explained[key] {
		h.explained[key] = true
		h.t.Note(text)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Young")
	t.Legend("visited", "Reached")
	t.Legend("done", "Old")
	t.Legend("rejected", "Freed")
	h := newHeap(input.Get("nursery").Int(), input.Get("barrier").Bool(), t)
	for _, op := range input.Get("ops").Items() {
		kind := op.At(0).Str()
		switch kind {
		case "new":
			t.Set("program", "new "+op.At(1).Str())
			h.allocate(op.At(1).Str())
		case "minor":
			t.Set("program", "collect")
			h.minor()
		default:
			fromRoots := kind == "root" || kind == "drop"
			source := roots
			if !fromRoots {
				source = h.number[op.At(1).Str()]
			}
			target := h.number[op.At(op.Len()-1).Str()]
			if h.where[source] == "freed" || h.where[target] == "freed" {
				continue // a real program cannot name an object it cannot reach; a script can, so skip it
			}
			if source == roots {
				t.Set("program", kind+" "+op.At(1).Str())
			} else {
				t.Set("program", kind+" "+op.At(1).Str()+" -> "+op.At(2).Str())
			}
			if kind == "root" || kind == "link" {
				h.link(source, target)
			} else {
				h.unlink(source, target)
			}
		}
	}
	t.Set("program", nil)
	old := h.oldObjects()
	objects := " objects"
	if old == 1 {
		objects = " object"
	}
	t.Note(fmt.Sprintf("After %d minor collections the old generation holds %d%s", h.collections, old, objects))
}
