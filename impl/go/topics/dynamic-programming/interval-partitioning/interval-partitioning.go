// Interval partitioning: put every lecture in a room using as few rooms as possible.
package intervalpartitioning

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

const fromCol, toCol, roomCol = 0, 1, 2 // the columns of the table

// name names lectures A, B, C, ... in input order.
func name(k int) string {
	return string(rune('A' + k))
}

// partition gives each lecture a room, numbered from 1, so that no two lectures in a room overlap.
// It returns the room of each lecture in input order.
//
// There is at least one lecture, and every lecture finishes after it starts. A room is free
// again at the moment its lecture finishes.
func partition(starts, finishes []int, t *algoviz.Tracer) []int {
	n := len(starts)
	var order []int
	for k := 0; k < n; k++ {
		order = append(order, k)
	}
	// Earliest start first; ties stay in input order, because SortStableFunc is a stable sort.
	slices.SortStableFunc(order, func(x, y int) int { return cmp.Compare(starts[x], starts[y]) })
	var names []string
	for _, k := range order {
		names = append(names, name(k))
	}
	lectures := t.Table("lectures", names, []string{"from", "to", "room"})
	// The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
	// one to a line, in table order; a lecture moves up to the line of its room when it gets one.
	// Room r is line r from the top, and no more rooms are open than lectures have been placed,
	// so the rooms never reach a lecture that is still waiting.
	last := 0
	for _, finish := range finishes {
		last = max(last, finish)
	}
	timetable := t.Plane("timetable", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(last)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(n+1)+", \"x_label\": \"time\"}"))
	for row := 0; row < n; row++ {
		k := order[row]
		lectures.Set(row, fromCol, starts[k])
		lectures.Set(row, toCol, finishes[k])
		line := float64(n - row)
		timetable.AddPoint(float64(starts[k]), line, name(k), "dot") // point number `row`
		timetable.Path(name(k), [][2]float64{{float64(starts[k]), line}, {float64(finishes[k]), line}}, false, nil)
	}
	rooms := t.PriorityQueue("rooms") // each room in use, by the time it becomes free

	roomOf := make([]int, n)
	opened := 0
	for row := 0; row < n; row++ {
		start := lectures.Get(row, fromCol)
		finish := lectures.Get(row, toCol)
		var room int
		if !rooms.Empty() && rooms.MinPriority() <= float64(start) {
			room = rooms.Pop() // the room that is free soonest is free already
		} else {
			opened++ // every room is busy at this start time: open another
			room = opened
			t.Set("rooms", opened)
		}
		rooms.Push(room, float64(finish))
		lectures.Set(row, roomCol, room)
		roomOf[order[row]] = room
		line := float64(n + 1 - room)
		timetable.Move(row, float64(start), line)
		timetable.Group(row, room-1)
		timetable.Path(name(order[row]), [][2]float64{{float64(start), line}, {float64(finish), line}}, false,
			"path")
	}
	return roomOf
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	partition(input.Get("starts").Ints(), input.Get("finishes").Ints(), t)
}
