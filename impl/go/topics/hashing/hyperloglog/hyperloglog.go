// HyperLogLog: estimate how many different items a stream holds from a few small registers,
// each remembering the longest run of leading zeros seen among the hashes sent to it.
package hyperloglog

import (
	"algoviz"
	"algoviz/fmath"
	"strconv"
	"strings"
)

// hashBits is the number of bits every item is hashed to.
const hashBits = 16

// hyperloglog is a counter of distinct items with 2^indexBits registers, for indexBits from 4 to 8.
type hyperloglog struct {
	t         *algoviz.Tracer
	indexBits int
	restBits  int
	registers *algoviz.Array
}

func newHyperloglog(t *algoviz.Tracer, indexBits int) *hyperloglog {
	return &hyperloglog{t: t, indexBits: indexBits, restBits: hashBits - indexBits,
		registers: t.Array("registers", make([]int, 1<<indexBits))}
}

// hashOf is a 16-bit hash of a non-negative integer, scrambled so that every bit looks like a
// coin toss.
func hashOf(item int) int {
	h := uint32(item) + 0x9E3779B9 // uint32 arithmetic wraps round, keeping 32 bits
	h ^= h >> 16
	h *= 0x85EBCA6B
	h ^= h >> 13
	h *= 0xC2B2AE35
	h ^= h >> 16
	return int(h >> 16) // the top 16 of the 32 bits
}

// bits is a number written in binary with exactly width digits.
func bits(value, width int) string {
	var text strings.Builder
	for k := width - 1; k >= 0; k-- {
		if (value>>k)&1 == 1 {
			text.WriteString("1")
		} else {
			text.WriteString("0")
		}
	}
	return text.String()
}

// alpha is the constant that corrects the bias of the harmonic mean for m registers.
func alpha(m int) float64 {
	if m == 16 {
		return 0.673
	}
	if m == 32 {
		return 0.697
	}
	if m == 64 {
		return 0.709
	}
	return 0.7213 / (1.0 + 1.079/float64(m))
}

// registerOf is which register an item is sent to: the first indexBits bits of its hash.
func (h *hyperloglog) registerOf(item int) int {
	return hashOf(item) >> h.restBits
}

// rankOf is where the first 1 is among the remaining bits of the hash, counting from 1.
//
// A hash whose remaining bits are all 0 gets one more than their number.
func (h *hyperloglog) rankOf(item int) int {
	rest := hashOf(item) & ((1 << h.restBits) - 1)
	rank := 1
	probe := 1 << (h.restBits - 1)
	for probe > 0 && rest&probe == 0 {
		rank++
		probe >>= 1
	}
	return rank
}

// raises reports whether adding the item would change a register. Untraced.
func (h *hyperloglog) raises(item int) bool {
	return h.rankOf(item) > h.registers.Peek(h.registerOf(item))
}

// add takes one item of the stream into account.
func (h *hyperloglog) add(item int) {
	hash := hashOf(item)
	register := h.registerOf(item)
	rank := h.rankOf(item)
	rest := hash & ((1 << h.restBits) - 1)
	h.t.Set("hash", strconv.Itoa(item)+": "+bits(register, h.indexBits)+" | "+bits(rest, h.restBits))
	h.registers.Pointer("register", register)
	h.t.Set("rank", rank)
	if rank > h.registers.Get(register) {
		h.registers.Set(register, rank) // a register keeps the largest rank it has seen
	}
}

// estimate is about how many different items have been added.
func (h *hyperloglog) estimate() int {
	m := h.registers.Len()
	total := 0.0 // the sum of 2^-register over all registers
	zeros := 0
	for j := 0; j < m; j++ {
		value := h.registers.Peek(j)
		total += 1.0 / float64(int(1)<<value)
		if value == 0 {
			zeros++
		}
	}
	raw := int(alpha(m) * float64(m) * float64(m) / total)
	h.t.Set("zero registers", zeros)
	h.t.Set("raw estimate", raw)
	estimate := raw
	if raw <= 5*m/2 && zeros > 0 {
		// Few items and registers still untouched: counting the untouched ones is more accurate.
		estimate = int(float64(m) * fmath.Log(float64(m)/float64(zeros)))
		h.t.Note("The raw estimate " + strconv.Itoa(raw) + " is small and " + strconv.Itoa(zeros) + " of the " +
			strconv.Itoa(m) + " registers are still zero: use " + strconv.Itoa(m) + " × ln(" + strconv.Itoa(m) + "/" +
			strconv.Itoa(zeros) + ") instead")
	}
	h.t.Set("estimate", estimate)
	return estimate
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	counter := newHyperloglog(t, input.Get("index_bits").Int())
	shown := input.Get("shown").Int() // this many items are shown in full; after that, only those that raise a register
	seen := map[int]bool{}            // the exact answer, which costs the memory the registers save
	added := 0
	for _, stream := range input.Get("streams").Items() {
		for _, entry := range stream.Items() {
			item := entry.Int()
			if added == shown {
				t.Note("From here on, only the items that raise a register are shown")
			}
			quiet := added >= shown && !counter.raises(item)
			if quiet {
				t.Pause()
			}
			counter.add(item)
			if quiet {
				t.Resume()
			}
			seen[item] = true
			added++
		}
		estimate := counter.estimate()
		t.Note("After " + strconv.Itoa(added) + " items the estimate is " + strconv.Itoa(estimate) +
			" distinct items. The true count is " + strconv.Itoa(len(seen)))
	}
}
