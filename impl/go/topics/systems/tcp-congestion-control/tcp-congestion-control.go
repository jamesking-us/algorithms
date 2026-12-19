// TCP congestion control: the sender keeps a congestion window, cwnd, of segments it may have in
// flight in one round trip. Slow start doubles it every round trip until it reaches ssthresh;
// congestion avoidance then adds one segment a round trip. Three duplicate acknowledgements mean one
// segment was lost but later ones got through: Reno halves the window (fast recovery), Tahoe starts
// again from one. A timeout means nothing got through: back to one segment and slow start.
package tcpcongestioncontrol

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	cwndRow     = 0 // the rows of the window table
	ssthreshRow = 1
)

// congestionControl runs for rtts round trips and returns the window used in each. The path drops
// segments when more than capacity are in flight; a timeout happens in the round trips listed in
// timeouts. variant is "reno" or "tahoe".
func congestionControl(rtts, ssthresh, capacity int, timeouts []int, variant string, t *algoviz.Tracer) []int {
	var columns []string
	for r := 1; r <= rtts; r++ {
		columns = append(columns, strconv.Itoa(r))
	}
	window := t.Table("window", []string{"cwnd", "ssthresh"}, columns)
	chart := t.Plot("congestion window", []string{"cwnd", "ssthresh"}, "round trip", "segments")
	cwnd := 1
	var used []int
	sent := 0
	avoiding := false // in congestion avoidance rather than slow start
	for r := 1; r <= rtts; r++ {
		column := r - 1
		window.Set(cwndRow, column, cwnd)
		window.Set(ssthreshRow, column, ssthresh)
		chart.Add("cwnd", float64(r), float64(cwnd))
		chart.Add("ssthresh", float64(r), float64(ssthresh))
		used = append(used, cwnd)
		sent += cwnd
		t.Set("segments sent", sent)
		if slices.Contains(timeouts, r) {
			window.Mark(cwndRow, column, "pivot")
			ssthresh = max(cwnd/2, 2)
			t.Note("Timeout in round trip " + strconv.Itoa(r) + ": no acknowledgements came back. ssthresh = " +
				strconv.Itoa(ssthresh) + ", and cwnd starts again from 1")
			cwnd = 1
			avoiding = false
		} else if cwnd > capacity {
			window.Mark(cwndRow, column, "rejected")
			ssthresh = max(cwnd/2, 2)
			if variant == "reno" {
				t.Note(strconv.Itoa(cwnd) + " segments overflow the path: three duplicate acknowledgements. " +
					"Fast recovery halves cwnd to ssthresh = " + strconv.Itoa(ssthresh))
				cwnd = ssthresh
				avoiding = true
			} else {
				t.Note(strconv.Itoa(cwnd) + " segments overflow the path: three duplicate acknowledgements. " +
					"ssthresh = " + strconv.Itoa(ssthresh) + ", and Tahoe starts again from 1")
				cwnd = 1
				avoiding = false
			}
		} else if cwnd < ssthresh {
			window.Mark(cwndRow, column, "frontier")
			cwnd = min(2*cwnd, ssthresh) // every acknowledgement adds a segment: doubling
		} else {
			window.Mark(cwndRow, column, "visited")
			if !avoiding {
				t.Note("cwnd has reached ssthresh = " + strconv.Itoa(ssthresh) +
					": congestion avoidance adds one segment a round trip")
				avoiding = true
			}
			cwnd++
		}
	}
	return used
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Slow start")
	t.Legend("visited", "Congestion avoidance")
	t.Legend("rejected", "Three duplicate acks")
	t.Legend("pivot", "Timeout")
	congestionControl(input.Get("rtts").Int(), input.Get("ssthresh").Int(), input.Get("capacity").Int(),
		input.Get("timeouts").Ints(), input.Get("variant").Str(), t)
}
