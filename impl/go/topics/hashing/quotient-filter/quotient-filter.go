// A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
// with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
// a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs.
package quotientfilter

import (
	"algoviz"
	"slices"
	"strconv"
	"strings"
)

const (
	occupied     = 0 // the rows of the table
	continuation = 1
	shifted      = 2
	remainderRow = 3
)

// quotientFilter is a set of words kept as fingerprints of q + r bits in 2^q slots.
//
// The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only the low
// r bits, its remainder. Remainders with the same quotient sit together in a run, runs sit in
// order of quotient, and a run is pushed right when the slots it wants are taken. In each slot,
// occupied says some fingerprint has this slot as its home, continuation that the remainder here
// is not the first of its run, and shifted that it is not in its home slot.
type quotientFilter struct {
	t      *algoviz.Tracer
	q      int
	r      int
	size   int
	slots  *algoviz.Grid
	count  int
	marked []int // cells the last operation marked, as row * size + slot
	walked bool  // whether the last operation showed where a cluster and a run start
}

func newQuotientFilter(t *algoviz.Tracer, quotientBits, remainderBits int) *quotientFilter {
	f := &quotientFilter{t: t, q: quotientBits, r: remainderBits, size: 1 << quotientBits}
	var columns []string
	for slot := 0; slot < f.size; slot++ {
		columns = append(columns, strconv.Itoa(slot))
	}
	f.slots = t.Table("slots", []string{"occupied", "continuation", "shifted", "remainder"}, columns)
	t.Legend("target", "Home slot")
	t.Legend("path", "Run")
	t.Legend("done", "Match")
	return f
}

// hashOf is a number computed from every letter of the word.
func hashOf(word string) int {
	h := 0
	for k := 0; k < len(word); k++ {
		h = (h*31 + int(word[k])) & 0x7FFFFFFF // keep 31 bits: the same in every language
	}
	return h
}

// fingerprintOf is the top bits bits of the word's hash, multiplied by a constant to mix the
// letters together.
func fingerprintOf(word string, bits int) int {
	mixed := hashOf(word) * 2654435761 % 4294967296
	return mixed >> (32 - bits)
}

// binary is x written in width binary digits.
func binary(x, width int) string {
	var digits strings.Builder
	for k := width - 1; k >= 0; k-- {
		if (x>>k)&1 == 1 {
			digits.WriteByte('1')
		} else {
			digits.WriteByte('0')
		}
	}
	return digits.String()
}

// split returns the word's quotient and remainder, and shows them in binary.
func (f *quotientFilter) split(word string) (quotient, remainder int) {
	fingerprint := fingerprintOf(word, f.q+f.r)
	quotient = fingerprint >> f.r
	remainder = fingerprint & ((1 << f.r) - 1)
	f.t.Set("fingerprint", word+": "+binary(quotient, f.q)+" "+binary(remainder, f.r)+", quotient "+strconv.Itoa(quotient)+
		", remainder "+strconv.Itoa(remainder))
	return quotient, remainder
}

func (f *quotientFilter) bit(row, slot int) bool {
	return f.slots.Get(row, slot) == 1
}

// writeBit sets or clears one bit, writing only if it changes. A clear bit is shown empty.
func (f *quotientFilter) writeBit(row, slot int, on bool) {
	if on && f.slots.Value(row, slot) == 0 {
		f.slots.Set(row, slot, 1)
	} else if !on && f.slots.Value(row, slot) == 1 {
		f.slots.Clear(row, slot)
	}
}

// isEmpty reports whether a slot holds no remainder: exactly when all three of its bits are clear.
func (f *quotientFilter) isEmpty(slot int) bool {
	return !f.bit(occupied, slot) && !f.bit(continuation, slot) && !f.bit(shifted, slot)
}

func (f *quotientFilter) next(slot int) int {
	return (slot + 1) % f.size
}

// runStart returns the slot where the run of quotient starts, or would start. Its occupied bit
// must be set.
//
// Walk back to the start of the cluster, the nearest slot whose remainder is not shifted. From
// there, runs come in order of quotient: skip one run for each occupied slot passed on the way
// forward to the home slot.
func (f *quotientFilter) runStart(quotient int) int {
	b := quotient
	for f.bit(shifted, b) {
		b = (b + f.size - 1) % f.size
	}
	f.t.Set("cluster start", b)
	s := b
	for b != quotient {
		s = f.next(s) // skip the rest of the run that starts at s
		for f.bit(continuation, s) {
			s = f.next(s)
		}
		b = f.next(b) // and go on to the next home slot that has a run
		for !f.bit(occupied, b) {
			b = f.next(b)
		}
	}
	f.t.Set("run start", s)
	f.walked = true
	return s
}

// mightContain returns false if the word was never added, and true if it probably was.
func (f *quotientFilter) mightContain(word string) bool {
	f.clearMarks()
	quotient, remainder := f.split(word)
	f.mark(occupied, quotient, "target")
	if !f.bit(occupied, quotient) {
		f.t.Note(word + ": definitely not added, because no fingerprint has slot " + strconv.Itoa(quotient) + " as its home")
		return false
	}
	s := f.runStart(quotient)
	for {
		f.mark(remainderRow, s, "path")
		if f.slots.Get(remainderRow, s) == remainder {
			f.mark(remainderRow, s, "done")
			f.t.Note(word + ": probably added, because its run holds remainder " + strconv.Itoa(remainder))
			return true
		}
		s = f.next(s)
		if !f.bit(continuation, s) {
			break
		}
	}
	f.t.Note(word + ": definitely not added, because its run has no remainder " + strconv.Itoa(remainder))
	return false
}

// add stores the word's fingerprint. It returns false if it is already there or no slot is free.
func (f *quotientFilter) add(word string) bool {
	f.clearMarks()
	quotient, remainder := f.split(word)
	f.mark(occupied, quotient, "target")
	if f.count == f.size {
		f.t.Note("Every slot is taken: the filter is full")
		return false
	}
	if f.isEmpty(quotient) {
		f.slots.Set(remainderRow, quotient, remainder)
		f.writeBit(occupied, quotient, true)
		f.count++
		f.t.Note("Slot " + strconv.Itoa(quotient) + " is empty: the remainder goes straight into its home")
		return true
	}
	hasRun := f.bit(occupied, quotient)
	f.writeBit(occupied, quotient, true) // set first, so the walk below stops at this slot
	s := f.runStart(quotient)
	if hasRun {
		f.t.Note("Slot " + strconv.Itoa(quotient) + " already has a run, starting at slot " + strconv.Itoa(s) +
			": the remainder joins its end")
		// Look along the run for the remainder, and add it after the run's last remainder.
		for {
			f.mark(remainderRow, s, "path")
			if f.slots.Get(remainderRow, s) == remainder {
				f.t.Note("Remainder " + strconv.Itoa(remainder) + " is already in the run: nothing to add")
				return false
			}
			s = f.next(s)
			if !f.bit(continuation, s) {
				break
			}
		}
	} else {
		f.t.Note("Slot " + strconv.Itoa(quotient) + " gets a new run, at slot " + strconv.Itoa(s) +
			": after the runs of the home slots before it")
	}
	f.insertAt(s, remainder, hasRun, s != quotient)
	f.count++
	return true
}

// insertAt puts a remainder in slot s, first moving everything from s up to the next empty slot
// one to the right.
func (f *quotientFilter) insertAt(s, remainder int, isContinuation, isShifted bool) {
	e := s
	for !f.isEmpty(e) {
		e = f.next(e)
	}
	last := (e + f.size - 1) % f.size
	if last == s {
		f.t.Note("Make room: move the remainder in slot " + strconv.Itoa(s) + " one slot right")
	} else if e != s {
		f.t.Note("Make room: move the remainders in slots " + strconv.Itoa(s) + " to " + strconv.Itoa(last) + " one slot right")
	}
	j := e
	for j != s {
		i := (j + f.size - 1) % f.size
		moved := f.slots.Get(remainderRow, i)
		f.slots.Set(remainderRow, j, moved)
		f.writeBit(continuation, j, f.slots.Value(continuation, i) == 1)
		f.writeBit(shifted, j, true) // one slot further from its home than before
		j = i
	}
	f.slots.Set(remainderRow, s, remainder)
	f.writeBit(continuation, s, isContinuation)
	f.writeBit(shifted, s, isShifted)
}

func (f *quotientFilter) mark(row, slot int, state string) {
	f.slots.Mark(row, slot, state)
	cell := row*f.size + slot
	if !slices.Contains(f.marked, cell) {
		f.marked = append(f.marked, cell)
	}
}

// clearMarks clears what the last operation marked and showed.
func (f *quotientFilter) clearMarks() {
	for _, cell := range f.marked {
		f.slots.Mark(cell/f.size, cell%f.size, "idle")
	}
	f.marked = f.marked[:0]
	if f.walked {
		f.t.Set("cluster start", nil)
		f.t.Set("run start", nil)
		f.walked = false
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	quotientBits := input.Get("quotient_bits").Int()
	remainderBits := input.Get("remainder_bits").Int()
	words := newQuotientFilter(t, quotientBits, remainderBits)
	var added []string
	width := quotientBits + remainderBits
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		word := operation.At(1).Str()
		if name == "add" {
			words.add(word)
			added = append(added, word)
		} else if name == "query" && words.mightContain(word) && !slices.Contains(added, word) {
			for _, other := range added {
				if fingerprintOf(other, width) == fingerprintOf(word, width) {
					t.Note("A false positive: " + word + " was never added, but " + other + " has the same fingerprint")
					break
				}
			}
		}
	}
}
