// Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
// request is rounded up to a power of two, and a larger free block is split in halves, called
// buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
// the two merge back into the block they were split from.
package buddyallocator

import (
	"strconv"

	"algoviz"
)

type buddyAllocator struct {
	t         *algoviz.Tracer
	top       int // the heap is one block of 2^top units
	memory    *algoviz.Array
	tree      *algoviz.Nodes
	freeLists *algoviz.Buckets
	blocks    map[[2]int]*algoviz.Node // [address, order] -> the block's node
	allocated map[string][3]int        // name -> address, order, units asked for
	wasted    int
}

func newBuddyAllocator(t *algoviz.Tracer, size int) *buddyAllocator {
	a := &buddyAllocator{t: t, top: orderFor(size), blocks: map[[2]int]*algoviz.Node{}, allocated: map[string][3]int{}}
	// The first unit of every block, free or allocated, holds the block's size.
	units := make([]int, size)
	units[0] = size
	a.memory = t.Array("memory", units)
	a.tree = t.Nodes("blocks", "tree")
	a.freeLists = t.Buckets("free lists", a.top+1) // list k holds the free blocks of 2^k units
	root := a.newBlock(0, a.top)
	a.tree.Pointer("root", root)
	a.freeLists.PutLabelled(a.top, 0, "@0")
	return a
}

// orderFor returns the smallest k with 2^k >= units.
func orderFor(units int) int {
	order := 0
	for (1 << order) < units {
		order++
	}
	return order
}

func (a *buddyAllocator) newBlock(address, order int) *algoviz.Node {
	node := a.tree.Create(1 << order)
	node.Note("@" + strconv.Itoa(address))
	a.blocks[[2]int{address, order}] = node
	return node
}

// malloc gives name a block of at least units units. It returns its address, or -1.
func (a *buddyAllocator) malloc(name string, units int) int {
	order := orderFor(units)
	k := order
	for k <= a.top {
		a.freeLists.Probe(k)
		if a.freeLists.Size(k) > 0 {
			break
		}
		k++ // nothing free of this size: look at the next size up
	}
	if k > a.top {
		a.t.Note("No free block has " + strconv.Itoa(1<<order) + " or more units: " + name + " fails")
		return -1
	}

	address := a.freeLists.Key(k, 0)
	a.freeLists.Remove(k, 0)
	for k > order {
		// Split: keep the lower half and put its buddy, the upper half, on the free list.
		k--
		buddy := address + (1 << k)
		parent := a.blocks[[2]int{address, k + 1}]
		parent.Mark("visited")
		parent.SetLeft(a.newBlock(address, k))
		parent.SetRight(a.newBlock(buddy, k))
		a.memory.Set(address, 1<<k)
		a.memory.Set(buddy, 1<<k)
		a.freeLists.PutLabelled(k, buddy, "@"+strconv.Itoa(buddy))
	}
	a.blocks[[2]int{address, order}].Mark("done")
	a.memory.Range(name, address, address+(1<<order)-1)
	a.allocated[name] = [3]int{address, order, units}
	a.wasted += (1 << order) - units
	a.t.Set("wasted inside blocks", a.wasted)
	return address
}

// free returns name's block, merging it with its buddy for as long as the buddy is free. A name
// that holds no block is ignored.
func (a *buddyAllocator) free(name string) {
	block, ok := a.allocated[name]
	if !ok {
		return
	}
	delete(a.allocated, name)
	address := block[0]
	order := block[1]
	a.wasted -= (1 << order) - block[2]
	a.t.Set("wasted inside blocks", a.wasted)
	a.memory.Range(name, 1, 0)
	a.blocks[[2]int{address, order}].Mark("idle")
	for order < a.top {
		buddy := address ^ (1 << order) // the other half of the block this one was split from
		a.freeLists.Probe(order)
		found := -1
		for i := 0; i < a.freeLists.Size(order); i++ {
			if a.freeLists.Key(order, i) == buddy {
				found = i
				break
			}
		}
		if found < 0 {
			break // the buddy is in use, or split: no merge
		}
		a.freeLists.Remove(order, found)
		low := min(address, buddy)
		a.memory.Set(max(address, buddy), 0) // the upper half's header becomes ordinary space
		a.memory.Set(low, 1<<(order+1))
		a.tree.Free(a.take(low, order))
		a.tree.Free(a.take(low+(1<<order), order))
		a.blocks[[2]int{low, order + 1}].Mark("idle")
		address = low
		order++
	}
	a.freeLists.PutLabelled(order, address, "@"+strconv.Itoa(address))
}

// take removes the block at address of the given order from the map and returns its node.
func (a *buddyAllocator) take(address, order int) *algoviz.Node {
	node := a.blocks[[2]int{address, order}]
	delete(a.blocks, [2]int{address, order})
	return node
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Allocated")
	t.Legend("visited", "Split")
	allocator := newBuddyAllocator(t, input.Get("size").Int())
	for _, request := range input.Get("requests").Items() {
		switch request.At(0).Str() {
		case "malloc":
			allocator.malloc(request.At(1).Str(), request.At(2).Int())
		case "free":
			allocator.free(request.At(1).Str())
		}
	}
}
