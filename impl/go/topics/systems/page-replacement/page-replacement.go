// Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
// longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
// longest time to come.
package pagereplacement

import (
	"slices"
	"strconv"

	"algoviz"
)

var policies = []string{"FIFO", "LRU", "optimal"}

// nextUse is the next position after now at which page is referenced, or the number of references if never.
func nextUse(references []int, now, page int) int {
	for i := now + 1; i < len(references); i++ {
		if references[i] == page {
			return i
		}
	}
	return len(references)
}

// simulate serves every reference under one policy. Column i of the table shows the frames after
// reference i, with a fault or a hit marked. Return the number of faults.
func simulate(policy string, references []int, frameCount int, t *algoviz.Tracer) int {
	var rows []string
	for f := 0; f < frameCount; f++ {
		rows = append(rows, "frame "+strconv.Itoa(f))
	}
	columns := []string{}
	for _, page := range references {
		columns = append(columns, strconv.Itoa(page))
	}
	table := t.Table(policy, rows, columns)
	var order *algoviz.Queue[int] // pages in the order they were loaded
	if policy == "FIFO" {
		order = t.Queue("FIFO queue")
	}
	pages := make([]int, frameCount) // the page in each frame, or -1 for an empty frame
	for f := range pages {
		pages[f] = -1
	}
	lastUsed := make([]int, frameCount) // for LRU: when each frame's page was last referenced
	faults := 0
	for now := 0; now < len(references); now++ {
		page := references[now]
		frame := slices.Index(pages, page)
		hit := frame >= 0
		if !hit {
			faults++
			t.Set(policy+" faults", faults)
			frame = slices.Index(pages, -1) // an empty frame needs no eviction
			if frame < 0 {
				frame = victim(policy, references, now, pages, lastUsed, order, t)
			}
			pages[frame] = page
			if order != nil {
				order.Push(page)
			}
		}
		lastUsed[frame] = now

		for f := 0; f < frameCount; f++ { // draw this step's column
			if pages[f] >= 0 {
				table.Set(f, now, pages[f])
			}
		}
		if hit { // a hit finds its page; a fault brings one in
			table.Mark(frame, now, "target")
		} else {
			table.Mark(frame, now, "frontier")
		}
	}
	return faults
}

// victim is the frame whose page is evicted. Every frame is full.
func victim(policy string, references []int, now int, pages, lastUsed []int, order *algoviz.Queue[int],
	t *algoviz.Tracer) int {
	if policy == "FIFO" {
		oldest := order.Pop()
		return slices.Index(pages, oldest)
	}
	frame := 0
	if policy == "LRU" {
		for f := 1; f < len(pages); f++ {
			if lastUsed[f] < lastUsed[frame] {
				frame = f
			}
		}
		t.Note("Evict page " + strconv.Itoa(pages[frame]) + ": its last use, at reference " +
			strconv.Itoa(lastUsed[frame]) + ", is the oldest")
		return frame
	}
	farthest := nextUse(references, now, pages[0])
	for f := 1; f < len(pages); f++ {
		upcoming := nextUse(references, now, pages[f])
		if upcoming > farthest {
			frame = f
			farthest = upcoming
		}
	}
	if farthest == len(references) {
		t.Note("Evict page " + strconv.Itoa(pages[frame]) + ": it is never needed again")
	} else {
		t.Note("Evict page " + strconv.Itoa(pages[frame]) + ": it is next needed at reference " +
			strconv.Itoa(farthest) + ", the furthest ahead")
	}
	return frame
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Fault")
	t.Legend("target", "Hit")
	references := input.Get("references").Ints()
	frames := input.Get("frames").Int()
	for _, policy := range policies {
		simulate(policy, references, frames, t)
	}
}
