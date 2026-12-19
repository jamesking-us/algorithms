// Address translation with a two-level page table and a TLB. A virtual address splits into a
// directory index, a table index and an offset. The TLB, a small cache of recent translations, is
// checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
// holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
// page fault: the operating system takes a free frame, fills the entry and the access is retried.
package pagetabletranslation

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	pageCol    = 0 // columns of the TLB
	frameCol   = 1
	lastUseCol = 2
)

type mmu struct {
	tableBits       int
	offsetBits      int
	t               *algoviz.Tracer
	virtualAddress  *algoviz.Text
	tlb             *algoviz.Grid
	directory       *algoviz.Grid
	tables          *algoviz.Grid
	memory          *algoviz.Grid
	physicalAddress *algoviz.Text
	// What the tables hold, -1 for an empty entry or slot.
	tlbPage    []int
	tlbLast    []int
	dirEntry   []int
	tableEntry [][]int
	used       []bool
	hits       int
	misses     int
	faults     int
}

// bits writes value in binary with exactly width digits.
func bits(value, width int) string {
	var text strings.Builder
	for k := 0; k < width; k++ {
		if (value>>(width-1-k))&1 == 1 {
			text.WriteByte('1')
		} else {
			text.WriteByte('0')
		}
	}
	return text.String()
}

// widthOf returns the number of bits needed to number count things.
func widthOf(count int) int {
	width := 0
	for (1 << width) < count {
		width++
	}
	return width
}

func numbered(count int, prefix string) []string {
	labels := []string{}
	for k := 0; k < count; k++ {
		labels = append(labels, prefix+strconv.Itoa(k))
	}
	return labels
}

func newMmu(dirBits, tableBits, offsetBits, frames, tlbSize int, t *algoviz.Tracer) *mmu {
	m := &mmu{tableBits: tableBits, offsetBits: offsetBits, t: t}
	frameBits := widthOf(frames)
	vaWidth := dirBits + tableBits + offsetBits
	m.virtualAddress = t.Text("virtual address", strings.Repeat("0", vaWidth))
	m.virtualAddress.Range("directory", 0, dirBits-1)
	m.virtualAddress.Range("table", dirBits, dirBits+tableBits-1)
	m.virtualAddress.Range("offset", dirBits+tableBits, vaWidth-1)
	m.tlb = t.Table("TLB", numbered(tlbSize, ""), []string{"page", "frame", "last use"})
	m.directory = t.Table("directory", numbered(1<<dirBits, ""), []string{"table in frame"})
	m.tables = t.Table("page tables", numbered(1<<dirBits, "dir "), numbered(1<<tableBits, ""))
	m.memory = t.Table("frames", []string{"holds"}, numbered(frames, ""))
	m.physicalAddress = t.Text("physical address", strings.Repeat("0", frameBits+offsetBits))
	m.physicalAddress.Range("frame", 0, frameBits-1)
	m.physicalAddress.Range("offset", frameBits, frameBits+offsetBits-1)
	m.tlbPage = make([]int, tlbSize)
	for r := range m.tlbPage {
		m.tlbPage[r] = -1
	}
	m.tlbLast = make([]int, tlbSize)
	m.dirEntry = make([]int, 1<<dirBits)
	m.tableEntry = make([][]int, 1<<dirBits)
	for d := range m.dirEntry {
		m.dirEntry[d] = -1
		m.tableEntry[d] = make([]int, 1<<tableBits)
		for e := range m.tableEntry[d] {
			m.tableEntry[d][e] = -1
		}
	}
	m.used = make([]bool, frames)
	m.used[0] = true // frame 0 holds the directory
	m.memory.SetText(0, 0, "dir")
	return m
}

// freeFrame returns the lowest free frame, now holding holds, or -1 if memory is full.
func (m *mmu) freeFrame(holds string) int {
	for f := range m.used {
		if !m.used[f] {
			m.used[f] = true
			m.memory.SetText(0, f, holds)
			return f
		}
	}
	return -1
}

func (m *mmu) fault(what string) {
	m.faults++
	m.t.Set("page faults", m.faults)
	m.t.Note(what)
}

// translate returns the physical address of a virtual address, or -1 if memory has run out.
func (m *mmu) translate(address, now int) int {
	offsetMask := (1 << m.offsetBits) - 1
	page := address >> m.offsetBits
	d := page >> m.tableBits
	e := page & ((1 << m.tableBits) - 1)
	m.t.Set("virtual page", page)
	m.virtualAddress.Splice(0, m.virtualAddress.Len(), bits(address, m.virtualAddress.Len()))

	frame := -1
	for r := range m.tlbPage { // the TLB compares every entry at once; here, one by one
		if m.tlbPage[r] >= 0 && m.tlb.Get(r, pageCol) == page {
			frame = m.tlb.Get(r, frameCol)
			m.tlbLast[r] = now
			m.tlb.Set(r, lastUseCol, now)
			m.hits++
			m.t.Set("TLB hits", m.hits)
			break
		}
	}
	if frame < 0 {
		m.misses++
		m.t.Set("TLB misses", m.misses)
		frame = m.walk(page, d, e)
		if frame < 0 {
			m.t.Note("No frame is free: the access fails")
			return -1
		}
		m.remember(page, frame, now)
	}

	physical := (frame << m.offsetBits) | (address & offsetMask)
	m.physicalAddress.Splice(0, m.physicalAddress.Len(), bits(physical, m.physicalAddress.Len()))
	return physical
}

// walk walks the two levels for a page, filling empty entries. It returns its frame, or -1.
func (m *mmu) walk(page, d, e int) int {
	if m.dirEntry[d] < 0 {
		m.directory.Get(d, 0)
		m.fault("Page fault: directory entry " + strconv.Itoa(d) + " is empty, so a frame is found for its page table")
		tableFrame := m.freeFrame("T" + strconv.Itoa(d))
		if tableFrame < 0 {
			return -1
		}
		m.dirEntry[d] = tableFrame
		m.directory.Set(d, 0, tableFrame)
	} else {
		m.directory.Get(d, 0)
	}
	if m.tableEntry[d][e] < 0 {
		m.tables.Get(d, e)
		m.fault("Page fault: page " + strconv.Itoa(page) + " is not in memory, so a frame is found for it")
		frame := m.freeFrame("p" + strconv.Itoa(page))
		if frame < 0 {
			return -1
		}
		m.tableEntry[d][e] = frame
		m.tables.Set(d, e, frame)
		return frame
	}
	return m.tables.Get(d, e)
}

// remember puts a translation in the TLB: in an empty entry, or over the least recently used one.
func (m *mmu) remember(page, frame, now int) {
	slot := 0
	for r := range m.tlbPage {
		if m.tlbPage[r] < 0 {
			slot = r
			break
		}
		if m.tlbLast[r] < m.tlbLast[slot] {
			slot = r
		}
	}
	m.tlbPage[slot] = page
	m.tlbLast[slot] = now
	m.tlb.Set(slot, pageCol, page)
	m.tlb.Set(slot, frameCol, frame)
	m.tlb.Set(slot, lastUseCol, now)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	m := newMmu(input.Get("dir_bits").Int(), input.Get("table_bits").Int(), input.Get("offset_bits").Int(),
		input.Get("frames").Int(), input.Get("tlb").Int(), t)
	now := 0
	for _, address := range input.Get("accesses").Items() {
		now++
		t.Set("access", now)
		if m.translate(address.Int(), now) < 0 {
			break
		}
	}
}
