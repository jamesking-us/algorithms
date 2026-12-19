// Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
// order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
// elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep.
package elevatordiskscheduling

import (
	"strconv"

	"algoviz"
)

var policies = []string{"FCFS", "SSTF", "SCAN", "C-SCAN"}

const (
	up     = 1
	down   = -1
	either = 0
)

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// nearest returns the waiting request closest to the head, looking only up, only down or either
// way. Ties go to the request that came first. -1 if there is none.
func nearest(queue *algoviz.Array, served []bool, head, direction int) int {
	best := -1
	bestDistance := 0
	for i := 0; i < queue.Len(); i++ {
		if served[i] {
			continue
		}
		cylinder := queue.Get(i)
		if (direction == up && cylinder < head) || (direction == down && cylinder > head) {
			continue
		}
		distance := abs(cylinder - head)
		if best < 0 || distance < bestDistance {
			best = i
			bestDistance = distance
		}
	}
	return best
}

// serve serves every request under one policy, plotting the head's cylinder against the distance
// it has travelled. It returns the total seek distance.
func serve(policy string, queue *algoviz.Array, cylinders, start, direction int, chart *algoviz.Plot,
	t *algoviz.Tracer) int {
	n := queue.Len()
	served := make([]bool, n)
	head := start
	moved := 0
	chart.Add(policy, float64(moved), float64(head))
	left := n
	fcfsNext := 0
	for left > 0 {
		var k int
		switch policy {
		case "FCFS":
			k = fcfsNext
			queue.Get(k)
			fcfsNext++
		case "SSTF":
			k = nearest(queue, served, head, either)
		default:
			k = nearest(queue, served, head, direction)
		}
		if k < 0 {
			// Nothing is left ahead: run on to the edge of the disk.
			edge := 0
			if direction == up {
				edge = cylinders - 1
			}
			moved += abs(edge - head)
			head = edge
			chart.Add(policy, float64(moved), float64(head))
			if policy == "SCAN" {
				t.Note("SCAN: no request left ahead, so the head runs on to cylinder " + strconv.Itoa(edge) + " and turns round")
				direction = -direction
			} else {
				other := cylinders - 1
				if direction == up {
					other = 0
				}
				t.Note("C-SCAN: the head runs on to cylinder " + strconv.Itoa(edge) + " and returns to cylinder " +
					strconv.Itoa(other) + " without serving")
				moved += abs(other - head)
				head = other
				chart.Add(policy, float64(moved), float64(head))
			}
			continue
		}
		cylinder := queue.Peek(k)
		moved += abs(cylinder - head)
		head = cylinder
		served[k] = true
		left--
		queue.Mark(k, "done")
		chart.Add(policy, float64(moved), float64(head))
	}
	t.Set(policy+" seek", moved)
	return moved
}

// compare runs the four policies on the same queue. It returns each one's total seek distance.
func compare(requests []int, cylinders, start, direction int, t *algoviz.Tracer) []int {
	queue := t.Array("requests", requests)
	chart := t.Plot("head", policies, "distance travelled", "cylinder")
	explanations := []string{
		"First come, first served: the requests in the order they came",
		"Shortest seek time first: always the nearest request, in either direction",
		"SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn",
		"C-SCAN: serve in one direction only; from the end, return to the other end without serving",
	}
	var seeks []int
	for p := range policies {
		if p > 0 {
			for i := 0; i < queue.Len(); i++ {
				queue.Mark(i, "idle") // every request waits again
			}
		}
		t.Note(explanations[p])
		seeks = append(seeks, serve(policies[p], queue, cylinders, start, direction, chart, t))
	}
	return seeks
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Served")
	direction := down
	if input.Get("direction").Str() == "up" {
		direction = up
	}
	compare(input.Get("requests").Ints(), input.Get("cylinders").Int(), input.Get("head").Int(), direction, t)
}
