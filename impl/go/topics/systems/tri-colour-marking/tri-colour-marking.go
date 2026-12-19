// Tri-colour incremental marking: the collector marks a few objects at a time while the program
// (the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
// fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
// a white object behind a black one, where the collector would never look.
package tricolourmarking

import (
	"slices"

	"algoviz"
)

type colour int

const (
	white colour = iota
	grey
	black
)

// collector holds an object graph, its roots and the collector's colours, with the grey objects
// in a worklist.
type collector struct {
	t       *algoviz.Tracer
	barrier string // "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
	objects *algoviz.Nodes
	grey    *algoviz.Text
	all     []*algoviz.Node // every object, in order of allocation
	named   map[string]*algoviz.Node
	name    []string
	fields  [][]string // each object's fields, in order of first use
	colour  []colour
	roots   []*algoviz.Node
	pending []*algoviz.Node // the grey worklist, first in first out
}

func newCollector(t *algoviz.Tracer, barrier string) *collector {
	return &collector{t: t, barrier: barrier, objects: t.Nodes("heap", "tree"), grey: t.Text("grey worklist", ""),
		named: map[string]*algoviz.Node{}}
}

func (c *collector) allocate(objectName string) *algoviz.Node {
	obj := c.objects.Create(0, objectName)
	c.all = append(c.all, obj)
	c.named[objectName] = obj
	c.name = append(c.name, objectName)
	c.fields = append(c.fields, nil)
	c.colour = append(c.colour, white)
	return obj
}

func (c *collector) link(holder *algoviz.Node, field string, target *algoviz.Node) {
	if !slices.Contains(c.fields[holder.ID()], field) {
		c.fields[holder.ID()] = append(c.fields[holder.ID()], field)
	}
	holder.SetChild(field, target)
}

// shade turns a white object grey: it is reachable, and its fields still need scanning.
func (c *collector) shade(obj *algoviz.Node) {
	if obj == nil || c.colour[obj.ID()] != white {
		return
	}
	c.colour[obj.ID()] = grey
	obj.Mark("frontier")
	c.pending = append(c.pending, obj)
	c.grey.Append(c.name[obj.ID()])
}

// start begins marking: every object a root refers to is grey, everything else white.
func (c *collector) start() {
	for _, root := range c.roots {
		c.shade(root)
	}
}

// step runs one increment of marking: it scans up to budget grey objects and returns how many were
// scanned.
func (c *collector) step(budget int) int {
	c.t.Enter("collector", "budget", budget)
	scanned := 0
	for scanned < budget && len(c.pending) > 0 {
		obj := c.pending[0]
		c.pending = c.pending[1:]
		c.grey.Remove(0, 1)
		for _, field := range c.fields[obj.ID()] {
			c.shade(obj.Child(field))
		}
		c.colour[obj.ID()] = black
		obj.Mark("visited")
		scanned++
	}
	c.t.Exit()
	return scanned
}

// write lets the mutator run holder.field = target while marking is under way, through the write
// barrier.
func (c *collector) write(holder *algoviz.Node, field string, target *algoviz.Node) {
	targetName := "null"
	if target != nil {
		targetName = c.name[target.ID()]
	}
	c.t.Enter("mutator", "write", c.name[holder.ID()]+"."+field+" = "+targetName)
	switch c.barrier {
	case "insertion":
		c.shade(target) // Dijkstra: never let a black object point to a white one
	case "deletion":
		c.shade(holder.Child(field)) // Yuasa: whatever was reachable when marking began stays so
	}
	c.link(holder, field, target)
	if target != nil && c.colour[holder.ID()] == black && c.colour[target.ID()] == white {
		c.t.Note("Black " + c.name[holder.ID()] + " now points to white " + c.name[target.ID()] +
			", and the collector never scans a black object again")
	}
	c.t.Exit()
}

// finish scans the remaining grey objects, then sweeps: it frees every white object and turns
// black ones white for the next collection. It returns the names of the objects freed.
func (c *collector) finish() []string {
	for len(c.pending) > 0 {
		c.step(len(c.pending))
	}
	c.t.Note("No grey objects are left, so marking is over. Sweep: free every object that is still white")
	reachable := c.reachable()
	var freed []string
	for _, obj := range c.all {
		if c.colour[obj.ID()] == white {
			if reachable[obj.ID()] {
				holder := c.holderOf(obj, reachable)
				c.t.Note(c.name[obj.ID()] + " is still white, so it is freed, but " + c.name[holder.ID()] +
					" points to it: the program is left holding a dangling pointer")
			}
			obj.Mark("rejected")
			c.objects.Free(obj)
			freed = append(freed, c.name[obj.ID()])
		} else {
			c.colour[obj.ID()] = white
			obj.Mark("idle")
		}
	}
	return freed
}

// reachable tells which objects the program can still reach from its roots, untraced.
func (c *collector) reachable() []bool {
	seen := make([]bool, len(c.all))
	stack := slices.Clone(c.roots)
	for len(stack) > 0 {
		obj := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		if seen[obj.ID()] {
			continue
		}
		seen[obj.ID()] = true
		for _, field := range c.fields[obj.ID()] {
			if target := obj.Child(field); target != nil {
				stack = append(stack, target)
			}
		}
	}
	return seen
}

// holderOf returns the first reachable object, in allocation order, with a field that points to obj.
func (c *collector) holderOf(obj *algoviz.Node, reachable []bool) *algoviz.Node {
	for _, holder := range c.all {
		if reachable[holder.ID()] {
			for _, field := range c.fields[holder.ID()] {
				if holder.Child(field) == obj {
					return holder
				}
			}
		}
	}
	return obj
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Grey")
	t.Legend("visited", "Black")
	t.Legend("rejected", "White: garbage")
	barrier := input.Get("barrier").Str()
	gc := newCollector(t, barrier)
	for _, name := range input.Get("objects").Items() {
		gc.allocate(name.Str())
	}
	for _, field := range input.Get("fields").Items() {
		gc.link(gc.named[field.At(0).Str()], field.At(1).Str(), gc.named[field.At(2).Str()])
	}
	for _, root := range input.Get("roots").Items() {
		obj := gc.named[root.At(1).Str()]
		gc.roots = append(gc.roots, obj)
		gc.objects.Pointer(root.At(0).Str(), obj)
	}
	t.Set("write barrier", barrier)
	gc.start()
	for _, step := range input.Get("steps").Items() {
		switch step.At(0).Str() {
		case "mark":
			gc.step(step.At(1).Int())
		case "write":
			var target *algoviz.Node
			if !step.At(3).IsNull() {
				target = gc.named[step.At(3).Str()]
			}
			gc.write(gc.named[step.At(1).Str()], step.At(2).Str(), target)
		}
	}
	freed := gc.finish()
	t.Set("freed", len(freed))
}
