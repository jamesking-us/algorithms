// The same values added up twice: once from an array, once from a linked list. Both walks visit every value
// once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
// a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
// several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
// need a fetch for every node. How many depends on where the nodes are, which the input decides.
package memorylocality

import (
	"fmt"
	"slices"
	"strconv"

	"algoviz"
)

const (
	valueWord = 0 // the first two words of a node; any others are never read here
	nextWord  = 1
	end       = -1 // the next address of the last node
	wordsCol  = 0  // columns of the cache table
	usedCol   = 1
)

// word is one word of memory, and how to show it.
type word struct {
	value int
	text  string
}

// memory is the words the walks can read, and a fully associative cache of a few lines in front.
type memory struct {
	t         *algoviz.Tracer
	contents  map[int]word // address -> the word
	line      int
	numbers   []int // the lines that hold anything
	grid      *algoviz.Grid
	table     *algoviz.Grid
	touched   map[int]bool // addresses that already have a mark
	explained map[string]bool
	held      []int // the line in each slot, -1 while it is empty
	used      []int // the read that last used each slot
	reads     int
	hits      int
	misses    int
}

func newMemory(contents map[int]word, line, capacity int, t *algoviz.Tracer) *memory {
	m := &memory{t: t, contents: contents, line: line, touched: map[int]bool{}, explained: map[string]bool{}}
	var addresses []int
	for address := range contents {
		addresses = append(addresses, address)
	}
	slices.Sort(addresses)
	var spans []string
	for _, address := range addresses {
		if !slices.Contains(m.numbers, address/line) {
			m.numbers = append(m.numbers, address/line)
			spans = append(spans, m.span(address/line))
		}
	}
	m.grid = t.Table("memory", spans, numbered("+", line))
	for _, address := range addresses {
		m.grid.SetText(slices.Index(m.numbers, address/line), address%line, contents[address].text)
	}
	m.table = t.Table("cache", numbered("slot ", capacity), []string{"words", "last use"})
	m.held = slices.Repeat([]int{-1}, capacity)
	m.used = slices.Repeat([]int{-1}, capacity)
	return m
}

func numbered(before string, count int) []string {
	var names []string
	for k := 0; k < count; k++ {
		names = append(names, before+strconv.Itoa(k))
	}
	return names
}

func (m *memory) span(number int) string {
	return fmt.Sprintf("%d-%d", number*m.line, number*m.line+m.line-1)
}

// start begins a walk with an empty cache and the counters at zero.
func (m *memory) start() {
	for slot := range m.held {
		if m.held[slot] != -1 {
			m.held[slot] = -1
			m.used[slot] = -1
			m.table.Clear(slot, wordsCol)
			m.table.Clear(slot, usedCol)
			m.table.Mark(slot, wordsCol, "idle")
		}
	}
	m.reads, m.hits, m.misses = 0, 0, 0
	m.t.Set("reads", 0)
	m.t.Set("hits", 0)
	m.t.Set("misses", 0)
}

// explain says something the first time it happens.
func (m *memory) explain(topic, text string) {
	if !m.explained[topic] {
		m.explained[topic] = true
		m.t.Note(text)
	}
}

// read reads one word, through the cache.
func (m *memory) read(address int) int {
	number := address / m.line
	row := slices.Index(m.numbers, number)
	m.grid.Get(row, address%m.line)
	m.reads++
	m.t.Set("reads", m.reads)
	m.touched[address] = true
	slot := slices.Index(m.held, number)
	var state string
	if slot >= 0 {
		state = "done"
		m.hits++
		m.t.Set("hits", m.hits)
		m.grid.Mark(row, address%m.line, state)
		m.explain("hit", fmt.Sprintf("Word %d is already in the cache: a hit, with no trip to memory", address))
	} else {
		state = "frontier"
		m.misses++
		m.t.Set("misses", m.misses)
		m.grid.Mark(row, address%m.line, state)
		m.explain("miss", fmt.Sprintf("Word %d is not in the cache: a miss. Memory answers with the whole line, words %s",
			address, m.span(number)))
		slot = m.fetch(number, row)
	}
	m.used[slot] = m.reads
	m.table.Set(slot, usedCol, m.reads)
	m.table.Mark(slot, wordsCol, state)
	return m.contents[address].value
}

// fetch brings a line into the slot least recently used and returns the slot.
func (m *memory) fetch(number, row int) int {
	slot := slices.Index(m.used, slices.Min(m.used)) // an empty slot has never been used, so it goes first
	if m.held[slot] != -1 {
		m.explain("full", fmt.Sprintf("The cache is full: words %s, the least recently used, make room for %s",
			m.span(m.held[slot]), m.span(number)))
	}
	m.held[slot] = number
	m.table.SetText(slot, wordsCol, m.span(number))
	for k := 0; k < m.line; k++ {
		neighbour := number*m.line + k
		if !m.touched[neighbour] {
			m.touched[neighbour] = true
			m.grid.Mark(row, k, "visited")
		}
	}
	return slot
}

// sumArray adds up the array. Element i is at start + i, so the address needs no reading.
func sumArray(m *memory, start, size int, chart *algoviz.Plot, t *algoviz.Tracer) int {
	total := 0
	t.Set("sum", total)
	for i := 0; i < size; i++ {
		t.Set("address", start+i)
		total += m.read(start + i)
		t.Set("sum", total)
		chart.Add("array", float64(i+1), float64(m.misses))
	}
	return total
}

// sumList adds up the list. Each node must be read to learn where the next one is.
func sumList(m *memory, head int, chart *algoviz.Plot, t *algoviz.Tracer) int {
	total := 0
	t.Set("sum", total)
	visited := 0
	node := head
	for node != end {
		t.Set("address", node)
		total += m.read(node + valueWord)
		t.Set("sum", total)
		node = m.read(node + nextWord)
		visited++
		chart.Add("linked list", float64(visited), float64(m.misses))
	}
	return total
}

// layOut puts the array at address 0, and node k of the list at address nodes[k].
func layOut(values, nodes []int, nodeWords int) map[int]word {
	contents := map[int]word{}
	for k, value := range values {
		next := word{end, "end"}
		if k+1 < len(nodes) {
			next = word{nodes[k+1], "→" + strconv.Itoa(nodes[k+1])}
		}
		contents[k] = word{value, strconv.Itoa(value)}
		contents[nodes[k]+valueWord] = contents[k]
		contents[nodes[k]+nextWord] = next
		for extra := 2; extra < nodeWords; extra++ {
			contents[nodes[k]+extra] = word{0, "other"}
		}
	}
	return contents
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Hit")
	t.Legend("frontier", "Miss")
	t.Legend("visited", "Came with the line")
	values := input.Get("values").Ints()
	nodes := input.Get("nodes").Ints()
	nodeWords := input.Get("node_words").Int()
	line := input.Get("line").Int()
	size := len(values)
	m := newMemory(layOut(values, nodes, nodeWords), line, input.Get("lines").Int(), t)
	chart := t.Plot("misses so far", []string{"array", "linked list"}, "elements visited", "misses")
	chart.Add("array", 0, 0)
	chart.Add("linked list", 0, 0)
	m.start()
	t.Note(fmt.Sprintf("Each row of memory is one line: %d words that are fetched together, named by their addresses. "+
		"First the array: %d values side by side from address 0", line, size))
	arraySum := sumArray(m, 0, size, chart, t)
	arrayReads, arrayMisses := m.reads, m.misses
	m.start()
	unread := ""
	if nodeWords > 2 {
		unread = ", and the walk does not need the rest"
	}
	t.Note(fmt.Sprintf("Now the linked list, with the cache empty again: the same %d values in nodes of %d words. "+
		"The first word is the value, the second is the address of the next node%s. The first node is at %d",
		size, nodeWords, unread, nodes[0]))
	listSum := sumList(m, nodes[0], chart, t)
	t.Note(fmt.Sprintf("Array: sum %d, reads %d, misses %d. Linked list: sum %d, reads %d, misses %d",
		arraySum, arrayReads, arrayMisses, listSum, m.reads, m.misses))
}
