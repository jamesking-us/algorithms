package algoviz

import "slices"

// Array is a fixed-length array of integers.
type Array struct {
	t  *Tracer
	id string
	a  []int
}

// Array makes an array drawn as a row of bars. The layout "heap" also draws it as the binary
// tree a heap stores in it: t.Array("a", values, "heap").
func (t *Tracer) Array(id string, values []int, layout ...string) *Array {
	t.claim(id, "array")
	a := &Array{t: t, id: id, a: slices.Clone(values)}
	if l := optional("Array", layout, "bars"); l != "bars" {
		t.emit("array.new", "id", id, "values", a.a, "layout", l)
	} else {
		t.emit("array.new", "id", id, "values", a.a)
	}
	return a
}

// LabelledArray makes an array whose elements carry short names, drawn under the bars in place
// of the index: a histogram's bins, the letters a counting sort counts.
func (t *Tracer) LabelledArray(id string, values []int, labels []string) *Array {
	if len(labels) != len(values) {
		panic("an array needs exactly one label per element")
	}
	t.claim(id, "array")
	a := &Array{t: t, id: id, a: slices.Clone(values)}
	t.emit("array.new", "id", id, "values", a.a, "labels", labels)
	return a
}

// Len returns the number of elements.
func (a *Array) Len() int { return len(a.a) }

// Get returns element i, recorded as a read.
func (a *Array) Get(i int) int {
	a.t.emit("array.get", "id", a.id, "i", i)
	return a.a[i]
}

// Set overwrites element i.
func (a *Array) Set(i, value int) {
	a.a[i] = value
	a.t.emit("array.set", "id", a.id, "i", i, "value", value)
}

// Less reports whether a[i] < a[j], recorded as a comparison.
func (a *Array) Less(i, j int) bool {
	a.t.emit("array.compare", "id", a.id, "i", i, "j", j)
	return a.a[i] < a.a[j]
}

// Swap exchanges elements i and j.
func (a *Array) Swap(i, j int) {
	a.a[i], a.a[j] = a.a[j], a.a[i]
	a.t.emit("array.swap", "id", a.id, "i", i, "j", j)
}

// Mark gives element i a state until it is marked again.
func (a *Array) Mark(i int, state string) {
	a.t.emit("array.mark", "id", a.id, "i", i, "state", state)
}

// Range highlights the named inclusive range lo..hi. lo > hi removes it.
func (a *Array) Range(name string, lo, hi int) {
	a.t.emit("array.range", "id", a.id, "name", name, "lo", lo, "hi", hi)
}

// Pointer shows a named index pointer at i. -1 removes it.
func (a *Array) Pointer(name string, i int) {
	a.t.emit("array.pointer", "id", a.id, "name", name, "i", i)
}

// Extent says how much of the array is in use: slots from size on are drawn empty, and slots
// from capacity on not at all.
func (a *Array) Extent(size, capacity int) {
	a.t.emit("array.extent", "id", a.id, "size", size, "capacity", capacity)
}

// Peek returns element i, untraced.
func (a *Array) Peek(i int) int { return a.a[i] }

// Values returns a copy of the contents, untraced.
func (a *Array) Values() []int { return slices.Clone(a.a) }
