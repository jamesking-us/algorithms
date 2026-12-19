// Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
// that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
// page whose bit is already clear.
package clockpagereplacement

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// lruFaults is the faults LRU takes on the same references, for comparison. Untraced.
func lruFaults(references []int, frameCount int) int {
	var recent []int // least recently used first
	faults := 0
	for _, page := range references {
		if i := slices.Index(recent, page); i >= 0 {
			recent = slices.Delete(recent, i, i+1)
		} else {
			faults++
			if len(recent) == frameCount {
				recent = slices.Delete(recent, 0, 1)
			}
		}
		recent = append(recent, page)
	}
	return faults
}

// clock serves every reference with the clock policy. Pages are numbered 0 to 9, so the
// references can be shown as a string of digits. Return the number of faults.
func clock(references []int, frameCount int, t *algoviz.Tracer) int {
	var digits strings.Builder
	for _, page := range references {
		digits.WriteString(strconv.Itoa(page))
	}
	trace := t.Text("references", digits.String())
	frames := t.Array("frames", make([]int, frameCount))
	bits := t.Array("reference bits", make([]int, frameCount))
	frames.Extent(0, frameCount) // every frame starts empty
	bits.Extent(0, frameCount)
	hand := 0
	loaded := 0
	faults := 0
	frames.Pointer("hand", hand)
	bits.Pointer("hand", hand)
	for now := 0; now < len(references); now++ {
		trace.Pointer("now", now)
		page := int(trace.Get(now) - '0')
		frame := -1
		for f := 0; f < loaded; f++ {
			if frames.Peek(f) == page {
				frame = f
				break
			}
		}
		if frame >= 0 {
			bits.Set(frame, 1) // a hit only sets the bit: no list to reorder, unlike LRU
			trace.Mark(now, "target")
			continue
		}

		faults++
		t.Set("faults", faults)
		trace.Mark(now, "frontier")
		if loaded < frameCount {
			loaded++ // an empty frame is still free: the hand is on it
		} else {
			for bits.Get(hand) == 1 {
				bits.Set(hand, 0) // a second chance: clear the bit and move on
				hand = (hand + 1) % frameCount
				frames.Pointer("hand", hand)
				bits.Pointer("hand", hand)
			}
			t.Note("Evict page " + strconv.Itoa(frames.Peek(hand)) + ": its reference bit is clear")
		}
		frames.Set(hand, page)
		bits.Set(hand, 1)
		hand = (hand + 1) % frameCount
		frames.Pointer("hand", hand)
		bits.Pointer("hand", hand)
	}
	trace.Pointer("now", -1)
	return faults
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	references := input.Get("references").Ints()
	frameCount := input.Get("frames").Int()
	t.Set("LRU faults", lruFaults(references, frameCount))
	clock(references, frameCount, t)
}
