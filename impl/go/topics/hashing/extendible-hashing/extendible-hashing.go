// Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
// only when the page was the sole target of its pointers does the directory double.
package extendiblehashing

import (
	"algoviz"
	"strconv"
)

const (
	maxDepth  = 4 // the directory never grows past 2^4 = 16 slots
	pageNames = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
)

// extendible is a set of non-negative integers kept in pages of capacity keys each.
//
// The directory has 2^depth slots. Slot s points to the page holding every key whose last depth
// bits are s. A page with local depth d is shared by the 2^(depth - d) slots that agree with it
// in their last d bits. The hash of a key is the key itself, so the bits that choose a slot are
// plain to see.
type extendible struct {
	t         *algoviz.Tracer
	capacity  int
	depth     int   // the global depth: the directory has 2^depth slots
	local     []int // the local depth of every page
	used      int   // pages A and B to start with; the rest are free
	directory *algoviz.Buckets
	pages     *algoviz.Buckets
}

func newExtendible(t *algoviz.Tracer, capacity, pages int) *extendible {
	e := &extendible{t: t, capacity: capacity, depth: 1, local: make([]int, pages), used: 2}
	e.local[0] = 1
	e.local[1] = 1
	e.directory = t.Buckets("directory", 2)
	var names []string
	for page := 0; page < pages; page++ {
		names = append(names, name(page))
	}
	e.pages = t.Buckets("pages", pages, names...)
	for slot := 0; slot < 2; slot++ {
		e.directory.PutValueLabelled(slot, slot, 1, name(slot))
	}
	t.Set("global depth", e.depth)
	return e
}

func name(page int) string {
	return pageNames[page : page+1]
}

// binary is the value in base 2, padded with zeros to at least width digits.
func binary(value, width int) string {
	digits := ""
	for value > 0 || len(digits) < width {
		digits = strconv.Itoa(value%2) + digits
		value /= 2
	}
	if digits == "" {
		return "0"
	}
	return digits
}

// slotOf is the directory slot of a key: its last depth bits.
func (e *extendible) slotOf(key int) int {
	return key % (1 << e.depth)
}

// locate follows the key's directory slot to its page.
func (e *extendible) locate(key int) int {
	slot := e.slotOf(key)
	bits := "bits"
	if e.depth == 1 {
		bits = "bit"
	}
	e.t.Set("hash", strconv.Itoa(key)+" = "+binary(key, e.depth)+", last "+strconv.Itoa(e.depth)+" "+bits+" "+
		binary(slot, e.depth)+" -> slot "+strconv.Itoa(slot))
	e.directory.Probe(slot)
	page := e.directory.PeekKey(slot, 0)
	e.pages.Probe(page)
	return page
}

// findIn compares the key with every key in the page.
func (e *extendible) findIn(page, key int) bool {
	for i := 0; i < e.pages.Size(page); i++ {
		if e.pages.Key(page, i) == key {
			return true
		}
	}
	return false
}

func (e *extendible) contains(key int) bool {
	return e.findIn(e.locate(key), key)
}

// add adds a key. It returns false if it was already there or there was no room to split.
func (e *extendible) add(key int) bool {
	for {
		page := e.locate(key)
		if e.findIn(page, key) {
			return false
		}
		if e.pages.Size(page) < e.capacity {
			e.pages.Put(page, key)
			return true
		}
		if !e.split(page) {
			return false
		}
	}
}

// doubleDirectory makes twice as many slots: slot s + 2^depth points where slot s does.
func (e *extendible) doubleDirectory() {
	old := 1 << e.depth
	targets := make([]int, old)
	for slot := 0; slot < old; slot++ {
		targets[slot] = e.directory.PeekKey(slot, 0)
	}
	e.depth++
	e.t.Note("The page's local depth equals the global depth: double the directory to " + strconv.Itoa(2*old) + " slots")
	e.directory.Resize(2 * old)
	for slot := 0; slot < 2*old; slot++ {
		page := targets[slot%old]
		e.directory.PutValueLabelled(slot, page, e.local[page], name(page))
	}
	e.t.Set("global depth", e.depth)
}

// split splits a full page in two by one more bit of its keys. It returns false if there is no room.
func (e *extendible) split(page int) bool {
	if e.local[page] == e.depth {
		if e.depth == maxDepth {
			e.t.Note("Page " + name(page) + " is full and the directory may not grow past " + strconv.Itoa(1<<maxDepth) + " slots")
			return false
		}
		e.doubleDirectory()
	} else {
		e.t.Note("Page " + name(page) + " has local depth " + strconv.Itoa(e.local[page]) + ", less than the global depth " +
			strconv.Itoa(e.depth) + ": it splits without the directory growing")
	}
	if e.used == e.pages.Count() {
		e.t.Note("Page " + name(page) + " is full and there is no free page to split it into")
		return false
	}
	fresh := e.used
	e.used++
	bit := e.local[page] // the bit that now tells the two pages apart
	e.local[page] = bit + 1
	e.local[fresh] = bit + 1
	e.t.Note("Split page " + name(page) + ": keys with bit " + strconv.Itoa(bit) + " set move to page " + name(fresh) +
		", and both have local depth " + strconv.Itoa(bit+1))
	i := 0
	for i < e.pages.Size(page) {
		moving := e.pages.Key(page, i)
		if (moving>>bit)%2 == 1 {
			e.pages.Remove(page, i)
			e.pages.Put(fresh, moving)
		} else {
			i++
		}
	}
	// Of the slots that pointed to the old page, those with the new bit set now point to the new one.
	for slot := 0; slot < 1<<e.depth; slot++ {
		if e.directory.PeekKey(slot, 0) == page {
			if (slot>>bit)%2 == 1 {
				e.directory.Remove(slot, 0)
				e.directory.PutValueLabelled(slot, fresh, bit+1, name(fresh))
			} else {
				e.directory.SetValue(slot, 0, bit+1)
			}
		}
	}
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	table := newExtendible(t, input.Get("capacity").Int(), input.Get("pages").Int())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		key := operation.At(1).Int()
		switch name {
		case "add":
			table.add(key)
		case "contains":
			table.contains(key)
		default:
			panic("unknown operation: " + name)
		}
	}
}
