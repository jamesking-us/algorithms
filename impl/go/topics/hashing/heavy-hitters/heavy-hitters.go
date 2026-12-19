// Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
// the number of different items. Misra-Gries decrements every counter when a new item finds none
// free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
// more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
// of the same size is computed for comparison.
package heavyhitters

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	item0 = 0 // the columns of the counter tables: item, count, over
	count = 1
	over  = 2
)

const prime = 2147483647 // 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch

var hashA = [2]int{742938285, 950706376}
var hashB = [2]int{11, 23}

func slotNames(k int) []string {
	var names []string
	for slot := 0; slot < k; slot++ {
		names = append(names, strconv.Itoa(slot+1))
	}
	return names
}

// misraGries holds k counters, each holding an item and a count that is never more than the
// item's true count.
type misraGries struct {
	t      *algoviz.Tracer
	table  *algoviz.Grid
	items  []string // "" is a free counter
	counts []int
	rounds int // how often every counter was decremented: the most any count is too low
}

func newMisraGries(k int, t *algoviz.Tracer) *misraGries {
	return &misraGries{t: t, table: t.Table("Misra-Gries", slotNames(k), []string{"item", "count"}),
		items: make([]string, k), counts: make([]int, k)}
}

func (m *misraGries) add(item string) {
	for slot := range m.items {
		if m.items[slot] == item {
			m.counts[slot]++
			m.table.Set(slot, count, m.counts[slot])
			return
		}
	}
	for slot := range m.items {
		if m.items[slot] == "" {
			m.items[slot] = item
			m.counts[slot] = 1
			m.table.SetText(slot, item0, item)
			m.table.Set(slot, count, 1)
			return
		}
	}
	// No counter for it and none free: the item and one occurrence of every counted item cancel out.
	m.rounds++
	m.t.Set("decrement rounds", m.rounds)
	for slot := range m.items {
		m.counts[slot]--
		if m.counts[slot] == 0 {
			m.items[slot] = ""
			m.table.Clear(slot, item0)
			m.table.Clear(slot, count)
		} else {
			m.table.Set(slot, count, m.counts[slot])
		}
	}
}

func (m *misraGries) estimate(item string) int {
	for slot := range m.items {
		if m.items[slot] == item {
			return m.counts[slot]
		}
	}
	return 0
}

// spaceSaving holds k counters that are never too low: a newcomer takes over the smallest
// counter and its count.
type spaceSaving struct {
	table  *algoviz.Grid
	items  []string
	counts []int
	over   []int // how much of the count may belong to the items that held the counter before
}

func newSpaceSaving(k int, t *algoviz.Tracer) *spaceSaving {
	return &spaceSaving{table: t.Table("Space-Saving", slotNames(k), []string{"item", "count", "over"}),
		items: make([]string, k), counts: make([]int, k), over: make([]int, k)}
}

func (s *spaceSaving) add(item string) {
	for slot := range s.items {
		if s.items[slot] == item {
			s.counts[slot]++
			s.table.Set(slot, count, s.counts[slot])
			return
		}
	}
	for slot := range s.items {
		if s.items[slot] == "" {
			s.items[slot] = item
			s.counts[slot] = 1
			s.table.SetText(slot, item0, item)
			s.table.Set(slot, count, 1)
			s.table.Set(slot, over, 0)
			return
		}
	}
	smallest := 0
	for slot := 1; slot < len(s.items); slot++ {
		if s.counts[slot] < s.counts[smallest] {
			smallest = slot
		}
	}
	// The newcomer may have been seen before, up to that many times, while it held no counter.
	s.items[smallest] = item
	s.over[smallest] = s.counts[smallest]
	s.counts[smallest]++
	s.table.SetText(smallest, item0, item)
	s.table.Set(smallest, count, s.counts[smallest])
	s.table.Set(smallest, over, s.over[smallest])
}

// estimate returns the item's count, or -1 if it holds no counter (it was seen at most the
// smallest count times).
func (s *spaceSaving) estimate(item string) int {
	for slot := range s.items {
		if s.items[slot] == item {
			return s.counts[slot]
		}
	}
	return -1
}

func codeOf(word string) int {
	h := 0
	for i := 0; i < len(word); i++ {
		h = (h*31 + int(word[i])) & 0x7FFFFFFF
	}
	return h
}

// countMin is a Count-Min sketch of two rows of `width` counters, as much memory as the k items
// and counts.
func countMin(stream []string, width int, item string) int {
	best := len(stream)
	for row := 0; row < 2; row++ {
		column := ((hashA[row]*codeOf(item) + hashB[row]) % prime) % width
		counter := 0
		for _, seen := range stream {
			if ((hashA[row]*codeOf(seen)+hashB[row])%prime)%width == column {
				counter++
			}
		}
		best = min(best, counter)
	}
	return best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	k := input.Get("counters").Int()
	items := input.Get("stream").Strs()
	t.Legend("target", "Heavy")
	stream := t.SymbolQueue("stream")
	for _, item := range items {
		stream.Push(item)
	}
	mg := newMisraGries(k, t)
	ss := newSpaceSaving(k, t)
	n := len(items)
	t.Set("threshold", "more than "+strconv.Itoa(n)+"/"+strconv.Itoa(k+1))
	for !stream.Empty() {
		item := stream.Pop()
		mg.add(item)
		ss.add(item)
	}

	// Compare with the exact counts, which take a counter for every different item.
	var distinct []string
	for _, item := range items {
		if !slices.Contains(distinct, item) {
			distinct = append(distinct, item)
		}
	}
	compare := t.Table("counts", distinct, []string{"exact", "Misra-Gries", "Space-Saving", "Count-Min"})
	var heavy []string
	for row, item := range distinct {
		exact := 0
		for _, other := range items {
			if other == item {
				exact++
			}
		}
		compare.Set(row, 0, exact)
		compare.Set(row, 1, mg.estimate(item))
		saved := ss.estimate(item)
		if saved >= 0 {
			compare.Set(row, 2, saved)
		} else {
			compare.SetText(row, 2, "-")
		}
		compare.Set(row, 3, countMin(items, k, item))
		if exact*(k+1) > n {
			compare.Mark(row, 0, "target")
			heavy = append(heavy, item+" ("+strconv.Itoa(exact)+")")
		}
	}
	ratio := strconv.Itoa(n) + "/" + strconv.Itoa(k+1)
	if len(heavy) > 0 {
		t.Note("Seen more than " + ratio + " times, so certain to hold a Misra-Gries counter: " + strings.Join(heavy, ", "))
	} else {
		t.Note("No item is seen more than " + ratio + " times: the counters promise nothing")
	}
	t.Note("Misra-Gries counts are at most " + strconv.Itoa(mg.rounds) +
		" too low; Space-Saving counts at most 'over' too high")
}
