// Dynamic array: an array that grows by moving into a larger block when its block is full.
package dynamicarray

import (
	"algoviz"
	"strconv"
)

// dynamicArray holds values in one contiguous block of memory, with spare slots at the end for
// values still to come.
type dynamicArray struct {
	t *algoviz.Tracer
	// Two regions of memory. The values live in one of them; a move copies them to the other.
	blocks   [2]*algoviz.Array
	current  int
	size     int
	capacity int
	factor   int // multiply the capacity by this when full; 0 to add a fixed number of slots instead
	add      int
	shrinkAt int // halve the block when only one slot in this many is used; 0 for never
	copies   int
}

func newDynamicArray(t *algoviz.Tracer, capacity, factor, add, shrinkAt, largest int) *dynamicArray {
	d := &dynamicArray{
		t:        t,
		blocks:   [2]*algoviz.Array{t.Array("block A", make([]int, largest)), t.Array("block B", make([]int, largest))},
		capacity: capacity,
		factor:   factor,
		add:      add,
		shrinkAt: shrinkAt,
	}
	d.blocks[0].Extent(0, capacity)
	d.blocks[1].Extent(0, 0)
	return d
}

// append adds a value at the end. Usually one write; now and then a move first.
func (d *dynamicArray) append(value int) {
	if d.size == d.capacity {
		d.t.Note("The block is full: " + strconv.Itoa(d.size) + " of " + strconv.Itoa(d.capacity) + " slots")
		if d.factor > 0 {
			d.move(d.capacity * d.factor)
		} else {
			d.move(d.capacity + d.add)
		}
	}
	d.blocks[d.current].Set(d.size, value)
	d.size++
	d.t.Set("size", d.size)
}

// pop removes and returns the last value.
func (d *dynamicArray) pop() int {
	block := d.blocks[d.current]
	d.size--
	value := block.Get(d.size)
	block.Extent(d.size, d.capacity)
	d.t.Set("size", d.size)
	if d.shrinkAt > 0 && d.capacity > 1 && d.size*d.shrinkAt <= d.capacity {
		d.t.Note("Only " + strconv.Itoa(d.size) + " of " + strconv.Itoa(d.capacity) + " slots are used: move to a smaller block")
		d.move(d.capacity / 2)
	}
	return value
}

// get returns the value at position i: one read, wherever i is.
func (d *dynamicArray) get(i int) int {
	return d.blocks[d.current].Get(i)
}

// move allocates a block with the new capacity, copies every value across, and frees the old block.
func (d *dynamicArray) move(capacity int) {
	oldBlock := d.blocks[d.current]
	newBlock := d.blocks[1-d.current]
	newBlock.Extent(0, capacity)
	for i := 0; i < d.size; i++ {
		newBlock.Set(i, oldBlock.Get(i))
	}
	d.copies += d.size
	oldBlock.Extent(0, 0)
	d.current = 1 - d.current
	d.capacity = capacity
	d.t.Set("capacity", capacity)
	d.t.Set("copies", d.copies)
}

// largestCapacity is the largest block the operations will need, found by counting without
// storing anything.
func largestCapacity(operations algoviz.JSON, capacity, factor, add, shrinkAt int) int {
	size := 0
	largest := capacity
	for _, operation := range operations.Items() {
		name := operation.At(0).Str()
		if name == "append" {
			if size == capacity {
				if factor > 0 {
					capacity *= factor
				} else {
					capacity += add
				}
				largest = max(largest, capacity)
			}
			size++
		} else if name == "pop" && size > 0 {
			size--
			if shrinkAt > 0 && capacity > 1 && size*shrinkAt <= capacity {
				capacity /= 2
			}
		}
	}
	return largest
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	capacity := input.Get("capacity").Int()
	factor := input.Get("factor").Int()
	add := input.Get("add").Int()
	shrinkAt := input.Get("shrink_at").Int()
	operations := input.Get("operations")
	largest := largestCapacity(operations, capacity, factor, add, shrinkAt)
	items := newDynamicArray(t, capacity, factor, add, shrinkAt, largest)
	t.Set("size", 0)
	t.Set("capacity", capacity)
	t.Set("copies", 0)
	for _, operation := range operations.Items() {
		name := operation.At(0).Str()
		if name == "append" {
			items.append(operation.At(1).Int())
		} else if name == "pop" {
			if items.size > 0 {
				items.pop()
			}
		} else if operation.At(1).Int() < items.size {
			items.get(operation.At(1).Int())
		}
	}
}
