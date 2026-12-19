// MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
// copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
// copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
// wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
// bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
// any moment a line has either one writer or any number of readers.
package mesicoherence

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	readMsg          = 0 // bus messages, as counted
	readExclusiveMsg = 1
	invalidateMsg    = 2
	writeBackMsg     = 3
)

var messageNames = []string{"read", "read-excl", "invalidate", "write-back"}

func markOf(state byte) string {
	switch state {
	case 'M':
		return "path"
	case 'E':
		return "done"
	case 'S':
		return "tree"
	default:
		return "rejected"
	}
}

func lineName(line int) string {
	return string(rune('A' + line))
}

func wordsOf(data []int) string {
	var text strings.Builder
	for k, word := range data {
		if k > 0 {
			text.WriteByte(',')
		}
		text.WriteString(strconv.Itoa(word))
	}
	return text.String()
}

// line is one line of a core's cache: which memory line it holds, in what state, and the words.
type line struct {
	number int // the memory line held, -1 if none
	state  byte
	data   []int
}

// bus holds the memory, the cores' caches and the bus that joins them.
type bus struct {
	t         *algoviz.Tracer
	slots     int
	memory    [][]int
	caches    [][]*line
	table     *algoviz.Grid
	messages  *algoviz.Grid
	count     [4]int
	explained map[string]bool
}

func newBus(cores, slots, lines, words int, t *algoviz.Tracer) *bus {
	b := &bus{t: t, slots: slots, explained: map[string]bool{}}
	b.memory = make([][]int, lines)
	for l := range b.memory {
		b.memory[l] = make([]int, words)
	}
	b.caches = make([][]*line, cores)
	for c := range b.caches {
		b.caches[c] = make([]*line, slots)
		for s := 0; s < slots; s++ {
			b.caches[c][s] = &line{number: -1, state: 'I', data: make([]int, words)}
		}
	}
	var rows []string
	for c := 0; c < cores; c++ {
		rows = append(rows, "core "+strconv.Itoa(c))
	}
	rows = append(rows, "memory")
	var columns []string
	for l := 0; l < lines; l++ {
		columns = append(columns, lineName(l))
	}
	b.table = t.Table("caches", rows, columns)
	b.messages = t.Table("bus messages", messageNames, []string{"sent"})
	for message := range messageNames {
		b.messages.Set(message, 0, 0)
	}
	for l := 0; l < lines; l++ {
		b.showMemory(l)
	}
	return b
}

func (b *bus) slot(core, l int) *line {
	return b.caches[core][l%b.slots]
}

// explain writes a note the first time each situation arises.
func (b *bus) explain(key, text string) {
	if !b.explained[key] {
		b.explained[key] = true
		b.t.Note(text)
	}
}

func (b *bus) send(message int) {
	b.count[message]++
	b.messages.Set(message, 0, b.count[message])
}

func (b *bus) showMemory(l int) {
	b.table.SetText(len(b.caches), l, wordsOf(b.memory[l]))
}

// show draws a core's copy of a line: its state, and its words if they can be used.
func (b *bus) show(core int, entry *line) {
	text := "I"
	if entry.state != 'I' {
		text = string(entry.state) + " " + wordsOf(entry.data)
	}
	b.table.SetText(core, entry.number, text)
	b.table.Mark(core, entry.number, markOf(entry.state))
}

func (b *bus) setState(core int, entry *line, state byte) {
	entry.state = state
	b.show(core, entry)
}

// writeBack writes a modified copy back to memory, which is up to date again.
func (b *bus) writeBack(entry *line) {
	b.send(writeBackMsg)
	b.memory[entry.number] = slices.Clone(entry.data)
	b.showMemory(entry.number)
}

// makeRoom returns the slot of a core's cache where a line goes, emptied if it holds another line.
func (b *bus) makeRoom(core, l int) *line {
	entry := b.slot(core, l)
	if entry.number != l && entry.number >= 0 {
		name := lineName(entry.number)
		if entry.state == 'M' {
			b.explain("evict", "Core "+strconv.Itoa(core)+" needs the slot that holds line "+name+
				", which it has modified: it writes "+name+" back to memory before dropping it")
			b.writeBack(entry)
		}
		b.table.Clear(core, entry.number)
		b.table.Mark(core, entry.number, "idle")
		entry.number = -1
		entry.state = 'I'
	}
	return entry
}

// snoop lets every other cache see the message about a line: a modified copy is written back; for
// a read the copies become shared, for a read-exclusive or an invalidate they become invalid. It
// returns whether any other cache held a copy.
func (b *bus) snoop(core, l int, exclusive bool) bool {
	name := lineName(l)
	shared := false
	for other := range b.caches {
		entry := b.slot(other, l)
		if other == core || entry.number != l || entry.state == 'I' {
			continue
		}
		shared = true
		if entry.state == 'M' {
			b.explain("flush", "Core "+strconv.Itoa(other)+" holds "+name+
				" modified, so memory is stale: it writes the line back as it answers core "+strconv.Itoa(core))
			b.writeBack(entry)
		}
		if exclusive {
			b.setState(other, entry, 'I')
		} else if entry.state != 'S' {
			b.setState(other, entry, 'S')
		}
	}
	return shared
}

func (b *bus) read(core, address, words int) {
	l := address / words
	name := lineName(l)
	c := strconv.Itoa(core)
	entry := b.slot(core, l)
	if entry.number == l && entry.state != 'I' {
		b.t.Set("bus", "nothing: core "+c+" has "+name+" ("+string(entry.state)+")")
		return
	}
	entry = b.makeRoom(core, l)
	b.t.Set("bus", "core "+c+": read "+name)
	b.send(readMsg)
	shared := b.snoop(core, l, false)
	entry.number = l
	entry.data = slices.Clone(b.memory[l])
	if shared {
		b.setState(core, entry, 'S')
	} else {
		b.setState(core, entry, 'E')
	}
	if !shared {
		b.explain("exclusive", "No other cache has "+name+": core "+c+
			" gets it Exclusive, and may later write it without asking anyone")
	} else {
		b.explain("shared", "Another cache has "+name+
			" too: both copies are Shared, and either core must ask before writing")
	}
}

func (b *bus) write(core, address, words, value int) {
	l := address / words
	word := address % words
	name := lineName(l)
	c := strconv.Itoa(core)
	entry := b.slot(core, l)
	if entry.number == l && (entry.state == 'M' || entry.state == 'E') {
		if entry.state == 'E' {
			b.explain("silent", "Core "+c+" holds "+name+
				" Exclusive: it writes without a bus message, and the line becomes Modified")
		}
		b.t.Set("bus", "nothing: core "+c+" owns "+name)
	} else if entry.number == l && entry.state == 'S' {
		b.t.Set("bus", "core "+c+": invalidate "+name)
		b.send(invalidateMsg)
		b.snoop(core, l, true)
		b.explain("invalidate", "Core "+c+" has "+name+
			" Shared: before writing it tells the other caches to drop their copies")
	} else {
		entry = b.makeRoom(core, l)
		b.t.Set("bus", "core "+c+": read-exclusive "+name)
		b.send(readExclusiveMsg)
		b.snoop(core, l, true)
		entry.number = l
		entry.data = slices.Clone(b.memory[l])
		b.explain("rfo", "Core "+c+" does not have "+name+
			": it reads it for ownership, which invalidates every other copy in the same message")
	}
	entry.data[word] = value
	b.setState(core, entry, 'M')
}

// describe writes an operation as it is shown in the program queue, such as "c1 write A0=5".
func describe(op algoviz.JSON, words int) string {
	address := op.At(2).Int()
	where := lineName(address/words) + strconv.Itoa(address%words)
	if op.At(1).Str() == "read" {
		return "c" + strconv.Itoa(op.At(0).Int()) + " read " + where
	}
	return "c" + strconv.Itoa(op.At(0).Int()) + " write " + where + "=" + strconv.Itoa(op.At(3).Int())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Modified")
	t.Legend("done", "Exclusive")
	t.Legend("tree", "Shared")
	t.Legend("rejected", "Invalid")
	words := input.Get("words").Int()
	b := newBus(input.Get("cores").Int(), input.Get("slots").Int(), input.Get("lines").Int(), words, t)
	program := t.SymbolQueue("program")
	ops := input.Get("ops").Items()
	for _, op := range ops {
		program.Push(describe(op, words))
	}
	for _, op := range ops {
		program.Pop()
		if op.At(1).Str() == "read" {
			b.read(op.At(0).Int(), op.At(2).Int(), words)
		} else {
			b.write(op.At(0).Int(), op.At(2).Int(), words, op.At(3).Int())
		}
	}
	t.Set("bus", nil)
	total := b.count[0] + b.count[1] + b.count[2] + b.count[3]
	t.Note("Bus messages: " + strconv.Itoa(total) + " for " + strconv.Itoa(len(ops)) + " operations, " +
		strconv.Itoa(b.count[writeBackMsg]) + " of them write-backs to memory")
}
