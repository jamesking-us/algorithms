// Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
// takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
// and splits off what it needs; a freed block is merged with free neighbours.
package freelistallocation

import (
	"strconv"

	"algoviz"
)

type freeListAllocation struct {
	t         *algoviz.Tracer
	fit       string
	memory    *algoviz.Array
	blocks    *algoviz.Nodes
	start     map[int]int       // node id -> address of the free block it stands for
	allocated map[string][2]int // name -> {address, size}
	head      *algoviz.Node
}

func newFreeListAllocation(t *algoviz.Tracer, size int, fit string) *freeListAllocation {
	a := &freeListAllocation{t: t, fit: fit, start: map[int]int{}, allocated: map[string][2]int{}}
	// The first unit of every block is its header and holds the block's size.
	units := make([]int, size)
	units[0] = size
	a.memory = t.Array("memory", units)
	a.blocks = t.Nodes("free list", "list")
	a.head = a.newFreeBlock(0, size)
	a.blocks.Pointer("head", a.head)
	a.showFreeSpace()
	return a
}

func (a *freeListAllocation) newFreeBlock(address, size int) *algoviz.Node {
	node := a.blocks.Create(size)
	node.Note("@" + strconv.Itoa(address))
	a.start[node.ID()] = address
	return node
}

// malloc reserves size units for name. It returns the address, or -1 if no free block is big enough.
func (a *freeListAllocation) malloc(name string, size int) int {
	var prev, chosen, chosenPrev *algoviz.Node
	node := a.head
	for node != nil {
		a.blocks.Pointer("cur", node)
		block := node.Value()
		if block >= size {
			if a.fit == "first" {
				chosen = node
				chosenPrev = prev
				break
			}
			if chosen == nil || (a.fit == "best" && block < chosen.Peek()) ||
				(a.fit == "worst" && block > chosen.Peek()) {
				chosen = node
				chosenPrev = prev
				a.blocks.Pointer("choice", chosen)
			}
		}
		prev = node
		node = node.Next()
	}
	if a.head != nil {
		a.blocks.Drop("cur")
	}
	if chosen != nil && a.fit != "first" {
		a.blocks.Drop("choice")
	}
	if chosen == nil {
		a.t.Note("No free block holds " + strconv.Itoa(size) + " units, although " + strconv.Itoa(a.totalFree()) +
			" units are free: " + name + " fails")
		return -1
	}

	address := a.start[chosen.ID()]
	left := chosen.Peek() - size
	if left == 0 {
		// An exact fit: the whole block leaves the free list.
		if chosenPrev == nil {
			a.head = chosen.Next()
			a.blocks.Pointer("head", a.head)
		} else {
			chosenPrev.SetNext(chosen.Next())
		}
		a.blocks.Free(chosen)
	} else {
		// Split: the front is handed out and the rest stays free.
		chosen.SetValue(left)
		a.start[chosen.ID()] = address + size
		chosen.Note("@" + strconv.Itoa(address+size))
		a.memory.Set(address+size, left)
	}
	a.memory.Set(address, size)
	a.memory.Range(name, address, address+size-1)
	a.allocated[name] = [2]int{address, size}
	a.showFreeSpace()
	return address
}

// free returns name's block to the free list, merging it with a free block on either side. A name
// that holds no block (its malloc failed) is ignored.
func (a *freeListAllocation) free(name string) {
	taken, ok := a.allocated[name]
	if !ok {
		return
	}
	delete(a.allocated, name)
	address := taken[0]
	size := taken[1]
	a.memory.Range(name, 1, 0)
	// Find its place in address order: after prev, before node.
	var prev *algoviz.Node
	node := a.head
	for node != nil && a.start[node.ID()] < address {
		a.blocks.Pointer("cur", node)
		prev = node
		node = node.Next()
	}
	if prev != nil {
		a.blocks.Drop("cur")
	}
	block := a.newFreeBlock(address, size)
	block.SetNext(node)
	if prev == nil {
		a.head = block
		a.blocks.Pointer("head", a.head)
	} else {
		prev.SetNext(block)
	}

	if node != nil && address+size == a.start[node.ID()] {
		// The block after is free too: absorb it.
		following := node.Value()
		block.SetValue(size + following)
		a.memory.Set(address, size+following)
		a.memory.Set(address+size, 0) // its header is now ordinary space
		block.SetNext(node.Next())
		a.blocks.Free(node)
	}
	if prev != nil && a.start[prev.ID()]+prev.Peek() == address {
		// The block before is free too: it absorbs this one.
		preceding := prev.Value()
		merged := preceding + block.Peek()
		prev.SetValue(merged)
		a.memory.Set(a.start[prev.ID()], merged)
		a.memory.Set(address, 0)
		prev.SetNext(block.Next())
		a.blocks.Free(block)
	}
	a.showFreeSpace()
}

func (a *freeListAllocation) totalFree() int {
	total := 0
	for node := a.head; node != nil; node = node.Next() {
		total += node.Peek()
	}
	return total
}

func (a *freeListAllocation) largestFree() int {
	largest := 0
	for node := a.head; node != nil; node = node.Next() {
		largest = max(largest, node.Peek())
	}
	return largest
}

// showFreeSpace shows fragmentation at a glance: all the free space, and the most of it one
// request can get.
func (a *freeListAllocation) showFreeSpace() {
	a.t.Set("total free", a.totalFree())
	a.t.Set("largest free block", a.largestFree())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	allocator := newFreeListAllocation(t, input.Get("size").Int(), input.Get("fit").Str())
	for _, request := range input.Get("requests").Items() {
		kind := request.At(0).Str()
		switch kind {
		case "malloc":
			allocator.malloc(request.At(1).Str(), request.At(2).Int())
		case "free":
			allocator.free(request.At(1).Str())
		default:
			panic("unknown request: " + kind)
		}
	}
}
