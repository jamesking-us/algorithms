// Reference counting: every object counts the references to it. Storing a reference adds one,
// overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
// once, which releases everything it refers to in turn. A cycle keeps its own counts above 0.
package referencecounting

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// heap holds objects with named fields, and the program's variables that refer to them.
type heap struct {
	t         *algoviz.Tracer
	objects   *algoviz.Nodes
	live      []*algoviz.Node          // allocated objects, in order of creation
	named     map[string]*algoviz.Node // the same, by name
	name      []string                 // node id -> name
	count     []int                    // node id -> reference count
	fields    [][]string               // node id -> its fields, in order of first use
	weak      []map[string]bool        // node id -> the fields that hold a weak reference
	variables map[string]*algoviz.Node
	order     []string // variable names in order of first use
}

func newHeap(t *algoviz.Tracer) *heap {
	return &heap{t: t, objects: t.Nodes("heap", "tree"), named: map[string]*algoviz.Node{},
		variables: map[string]*algoviz.Node{}}
}

// allocate makes a new object. Its count is 0 until something refers to it.
func (h *heap) allocate(objectName string) *algoviz.Node {
	obj := h.objects.Create(0, objectName)
	h.live = append(h.live, obj)
	h.named[objectName] = obj
	h.name = append(h.name, objectName)
	h.count = append(h.count, 0)
	h.fields = append(h.fields, nil)
	h.weak = append(h.weak, map[string]bool{})
	return obj
}

func (h *heap) retain(obj *algoviz.Node) {
	if obj == nil {
		return
	}
	h.count[obj.ID()]++
	obj.Note("rc=" + strconv.Itoa(h.count[obj.ID()]))
}

// release takes one reference away. At 0 the object is garbage: free it now.
func (h *heap) release(obj *algoviz.Node) {
	if obj == nil {
		return
	}
	h.count[obj.ID()]--
	obj.Note("rc=" + strconv.Itoa(h.count[obj.ID()]))
	if h.count[obj.ID()] == 0 {
		h.free(obj)
	}
}

// free releases every strong reference the object holds, which may free more objects, then the
// object.
func (h *heap) free(obj *algoviz.Node) {
	h.t.Enter("free", "object", h.name[obj.ID()])
	for _, field := range h.fields[obj.ID()] {
		target := obj.Child(field)
		if target != nil && !h.weak[obj.ID()][field] {
			obj.SetChild(field, nil)
			h.release(target)
		}
	}
	h.clearWeakReferencesTo(obj)
	h.objects.Free(obj)
	if i := slices.Index(h.live, obj); i >= 0 {
		h.live = slices.Delete(h.live, i, i+1)
	}
	delete(h.named, h.name[obj.ID()])
	h.t.Exit()
}

// clearWeakReferencesTo nulls the weak references to obj: a weak reference does not keep its
// target alive; when the target goes, it becomes null.
func (h *heap) clearWeakReferencesTo(obj *algoviz.Node) {
	for _, holder := range h.live {
		for _, field := range h.fields[holder.ID()] {
			if h.weak[holder.ID()][field] && holder.Child(field) == obj {
				holder.SetChild(field, nil)
			}
		}
	}
}

// assign runs variable = obj. It counts the new reference before dropping the old one, so that
// x = x is safe.
func (h *heap) assign(variable string, obj *algoviz.Node) {
	if _, ok := h.variables[variable]; !ok {
		h.order = append(h.order, variable)
		h.variables[variable] = nil
	}
	old := h.variables[variable]
	h.retain(obj)
	h.variables[variable] = obj
	h.objects.Pointer(variable, obj)
	h.release(old)
}

// store runs holder.field = obj. A weak reference is stored without counting it.
func (h *heap) store(holder *algoviz.Node, field string, obj *algoviz.Node, isWeak bool) {
	if !slices.Contains(h.fields[holder.ID()], field) {
		h.fields[holder.ID()] = append(h.fields[holder.ID()], field)
	}
	old := holder.Child(field)
	wasWeak := h.weak[holder.ID()][field]
	if isWeak {
		h.weak[holder.ID()][field] = true
	} else {
		delete(h.weak[holder.ID()], field)
		h.retain(obj)
	}
	holder.SetChild(field, obj)
	if !wasWeak {
		h.release(old)
	}
}

// leaked returns the objects still allocated that no variable can reach: a cycle keeps their
// counts up.
func (h *heap) leaked() []*algoviz.Node {
	reached := make([]bool, len(h.count))
	var pending []*algoviz.Node // a stack
	for _, variable := range h.order {
		if obj := h.variables[variable]; obj != nil {
			pending = append(pending, obj)
		}
	}
	for len(pending) > 0 {
		obj := pending[len(pending)-1]
		pending = pending[:len(pending)-1]
		if reached[obj.ID()] {
			continue
		}
		reached[obj.ID()] = true
		for _, field := range h.fields[obj.ID()] {
			if target := obj.Child(field); target != nil {
				pending = append(pending, target)
			}
		}
	}
	var lost []*algoviz.Node
	for _, obj := range h.live {
		if !reached[obj.ID()] {
			lost = append(lost, obj)
		}
	}
	return lost
}

// execute carries out one step of the program.
func execute(h *heap, step algoviz.JSON) {
	op := step.At(0).Str()
	switch op {
	case "new": // variable = new Name
		h.assign(step.At(1).Str(), h.allocate(step.At(2).Str()))
	case "new_field": // Holder.field = new Name
		h.store(h.named[step.At(1).Str()], step.At(2).Str(), h.allocate(step.At(3).Str()), false)
	case "copy": // variable = other variable
		h.assign(step.At(1).Str(), h.variables[step.At(2).Str()])
	case "drop": // variable = null
		h.assign(step.At(1).Str(), nil)
	case "store", "weak": // Holder.field = Target or null
		var target *algoviz.Node
		if !step.At(3).IsNull() {
			target = h.named[step.At(3).Str()]
		}
		h.store(h.named[step.At(1).Str()], step.At(2).Str(), target, op == "weak")
	default:
		panic("unknown step: " + op)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Leaked")
	h := newHeap(t)
	for _, step := range input.Get("program").Items() {
		execute(h, step)
	}
	lost := h.leaked()
	for _, obj := range lost {
		obj.Mark("rejected")
	}
	if len(lost) > 0 {
		var names []string
		for _, obj := range lost {
			names = append(names, h.name[obj.ID()])
		}
		t.Note("No variable reaches " + strings.Join(names, ", ") +
			", yet their counts are not 0: a cycle among them holds them up, so they are never freed")
	}
	t.Set("leaked", len(lost))
}
