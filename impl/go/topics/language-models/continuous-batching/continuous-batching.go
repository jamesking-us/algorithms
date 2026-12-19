// Continuous batching: an inference server runs a fixed number of requests side by side, one token
// for each of them per step. Static batching fills the slots once and admits nobody until the whole
// batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
// to the next waiting request in the step it becomes free.
//
// Nothing is generated here: a request is an arrival time and a number of output tokens, both made up.
package continuousbatching

import (
	"strconv"

	"algoviz"
)

const (
	arrivesRow    = 0 // the rows of the requests table
	tokensRow     = 1
	staticRow     = 2
	continuousRow = 3
)

var rows = []string{"arrives", "tokens", "static latency", "continuous latency"}

const free = -1

// tenths writes total / count to one decimal place, the same way in every language.
func tenths(total, count int) string {
	scaled := (total*10 + count/2) / count
	return strconv.Itoa(scaled/10) + "." + strconv.Itoa(scaled%10)
}

// serve runs every request to its end. requests[i] is {arrival step, output tokens}. Returns each one's
// finishing step.
func serve(requests [][2]int, slots int, continuous bool, timeline *algoviz.Grid, waiting *algoviz.Queue[int],
	summary *algoviz.Grid, t *algoviz.Tracer) []int {
	n := len(requests)
	running := make([]int, slots) // the request in each slot
	for s := range running {
		running[s] = free
	}
	left := make([]int, n) // tokens each request still has to write
	for i := 0; i < n; i++ {
		left[i] = requests[i][1]
	}
	finished := make([]int, n)
	arrived := 0
	done := 0
	step := 0
	for done < n {
		t.Set("step", step)
		for arrived < n && requests[arrived][0] <= step {
			waiting.Push(arrived + 1)
			arrived++
		}

		// Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
		batchOver := true
		for _, request := range running {
			batchOver = batchOver && request == free
		}
		for s := 0; s < slots; s++ {
			if running[s] == free && (continuous || batchOver) && !waiting.Empty() {
				running[s] = waiting.Pop() - 1
			}
		}

		// One step of the model: every running request writes one token.
		for s := 0; s < slots; s++ {
			request := running[s]
			if request != free {
				timeline.Set(s, step, request+1)
				left[request]--
				if left[request] == 0 {
					timeline.Mark(s, step, "done")
					finished[request] = step + 1
					done++
					row := staticRow
					if continuous {
						row = continuousRow
					}
					summary.Set(row, request, finished[request]-requests[request][0])
				}
			} else if !waiting.Empty() {
				timeline.Mark(s, step, "rejected") // a free slot while somebody waits
			}
		}
		for s := 0; s < slots; s++ {
			if running[s] != free && left[running[s]] == 0 {
				running[s] = free
			}
		}
		step++
	}
	return finished
}

func totalLatency(requests [][2]int, finished []int) int {
	total := 0
	for i := range requests {
		total += finished[i] - requests[i][0]
	}
	return total
}

func latest(finished []int) int {
	last := 0
	for _, step := range finished {
		last = max(last, step)
	}
	return last
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Last token of a request")
	t.Legend("rejected", "Idle slot while a request waits")
	items := input.Get("requests").Items()
	n := len(items)
	requests := make([][2]int, n)
	allTokens := 0
	for i := 0; i < n; i++ {
		requests[i] = [2]int{items[i].At(0).Int(), items[i].At(1).Int()}
		allTokens += requests[i][1]
	}
	slots := input.Get("slots").Int()
	var numbers []string
	for i := 1; i <= n; i++ {
		numbers = append(numbers, strconv.Itoa(i))
	}
	summary := t.Table("requests", rows, numbers)
	for i := 0; i < n; i++ {
		summary.Set(arrivesRow, i, requests[i][0])
		summary.Set(tokensRow, i, requests[i][1])
	}

	// A first run of each policy without drawing tells how many steps the timelines need.
	quiet := algoviz.Silent()
	var slotNames []string
	for s := 1; s <= slots; s++ {
		slotNames = append(slotNames, "slot "+strconv.Itoa(s))
	}
	longest := make([]string, requests[n-1][0]+allTokens)
	horizon := 0
	for _, continuous := range []bool{false, true} {
		finished := serve(requests, slots, continuous, quiet.Table("timeline", slotNames, longest),
			quiet.Queue("waiting"), quiet.Table("requests", rows, numbers), quiet)
		horizon = max(horizon, latest(finished))
	}
	var steps []string
	for c := 0; c < horizon; c++ {
		steps = append(steps, strconv.Itoa(c))
	}
	waiting := t.Queue("waiting")

	t.Note("Static batching: nobody is admitted until every request of the batch has finished")
	staticTimeline := t.Table("static", slotNames, steps)
	fixedBatches := serve(requests, slots, false, staticTimeline, waiting, summary, t)
	t.Set("static: all finished at", latest(fixedBatches))
	t.Set("static: mean latency", tenths(totalLatency(requests, fixedBatches), n))

	t.Note("Continuous batching: a free slot is filled in the same step")
	continuousTimeline := t.Table("continuous", slotNames, steps)
	rolling := serve(requests, slots, true, continuousTimeline, waiting, summary, t)
	t.Set("continuous: all finished at", latest(rolling))
	t.Set("continuous: mean latency", tenths(totalLatency(requests, rolling), n))
}
