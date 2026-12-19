// Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
// if no answer has come after a short delay send a second copy and take whichever answers first. The
// slow tail of the latency distribution all but disappears, for a few percent more requests when the
// delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
// the shared Prng, and a slow period makes every copy slow.
package hedgedrequests

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
)

const detailed = 10 // requests drawn on the timeline

// The percentiles on the chart.
var charted = []int{50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100}

const (
	p50    = 0
	p95    = 1
	p99    = 2
	copies = 3 // the columns of the summary table
)

const noHedge = -1

// serviceLatency is a stand-in for one call to the service: how long it takes to answer, in
// milliseconds. Most calls are fast; `slow_percent` of them, and all of them during a slow period, are
// slow.
func serviceLatency(spec algoviz.JSON, slowPeriod bool, prng *algoviz.Prng) int {
	slow := prng.NextInt(100) < spec.Get("slow_percent").Int()
	if slow || slowPeriod {
		slowFrom := spec.Get("slow_from").Int()
		return slowFrom + prng.NextInt(spec.Get("slow_to").Int()-slowFrom+1)
	}
	fastFrom := spec.Get("fast_from").Int()
	return fastFrom + prng.NextInt(spec.Get("fast_to").Int()-fastFrom+1)
}

// percentile is the p-th percentile by nearest rank: the smallest value with at least p percent of the
// values at or below it.
func percentile(values []int, p int) int {
	ordered := slices.Clone(values)
	slices.Sort(ordered)
	rank := (p*len(ordered) + 99) / 100
	return ordered[max(rank, 1)-1]
}

// hedged is when the answer arrives if a second copy goes out `delay` after the first, unless the
// first has answered by then.
func hedged(first, second, delay int) int {
	if delay == noHedge || first <= delay {
		return first
	}
	return min(first, delay+second)
}

// drawTimeline draws up to detailed requests from `start` on, one to a row: each copy as a line from
// when it is sent to when it would answer, and a diamond where the answer that is used arrives.
func drawTimeline(plane *algoviz.Plane, first, second []int, delay, start int, t *algoviz.Tracer) {
	right := plane.XMax()
	count := min(detailed, len(first)-start)
	if delay > 0 {
		plane.Path("hedge delay", [][2]float64{{float64(delay), 0.4}, {float64(delay), detailed + 0.6}}, false,
			"pivot")
	}
	explained := false
	for k := 0; k < count; k++ {
		i := start + k
		y := float64(detailed - k)
		plane.Path("request "+strconv.Itoa(i+1), [][2]float64{{0.0, y}, {math.Min(float64(first[i]), right), y}},
			false, "active")
		answer := hedged(first[i], second[i], delay)
		if delay != noHedge && first[i] > delay {
			plane.Path("second copy of request "+strconv.Itoa(i+1), [][2]float64{{float64(delay), y - 0.35},
				{math.Min(float64(delay+second[i]), right), y - 0.35}}, false, "frontier")
		}
		wonBySecond := answer < first[i]
		pointY := y
		if wonBySecond {
			pointY = y - 0.35
		}
		point := plane.AddPoint(math.Min(float64(answer), right), pointY, strconv.Itoa(answer)+" ms", "diamond")
		plane.Mark(point, "done")
		if wonBySecond && !explained && delay > 0 {
			explained = true
			t.Note("Request " + strconv.Itoa(i+1) + ": no answer after " + strconv.Itoa(delay) +
				" ms, so a second copy goes out. It answers at " + strconv.Itoa(answer) +
				" ms; the first copy would have taken " + strconv.Itoa(first[i]) + " ms")
		}
	}
}

// drawPercentiles draws the latency at each charted percentile, without hedging and with it.
func drawPercentiles(chart *algoviz.Plot, plain, raced []int, hedging bool) {
	for _, p := range charted {
		chart.Add("without hedging", float64(p), float64(percentile(plain, p)))
		if hedging {
			chart.Add("with hedging", float64(p), float64(percentile(raced, p)))
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "First copy")
	t.Legend("frontier", "Second copy")
	t.Legend("done", "The answer that is used")
	t.Legend("pivot", "Hedge delay")
	n := input.Get("requests").Int()
	slowFrom := input.Get("slow_period_from").Int()
	slowTo := input.Get("slow_period_to").Int()
	service := input.Get("service")
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	first := make([]int, n)
	second := make([]int, n)
	for i := 0; i < n; i++ {
		slowPeriod := slowFrom <= i && i < slowTo
		first[i] = serviceLatency(service, slowPeriod, prng)
		second[i] = serviceLatency(service, slowPeriod, prng)
	}

	// When to send the second copy: a fixed delay, or a percentile of what one copy takes.
	delay := input.Get("hedge_delay").Int()
	hedgePercentile := input.Get("hedge_percentile").Int()
	if hedgePercentile > 0 {
		delay = percentile(first, hedgePercentile)
		t.Set("hedge delay (ms)", delay)
		t.Note(strconv.Itoa(hedgePercentile) + "% of single requests answer within " + strconv.Itoa(delay) +
			" ms: wait that long before sending a second copy")
	} else if delay != noHedge {
		t.Set("hedge delay (ms)", delay)
	}
	raced := make([]int, n)
	for i := 0; i < n; i++ {
		raced[i] = hedged(first[i], second[i], delay)
	}

	plane := t.Plane("timeline", input.Get("plane"))
	drawTimeline(plane, first, second, delay, input.Get("detail_from").Int(), t)

	t.Set("requests", n)
	hedging := delay != noHedge
	rows := []string{"without hedging"}
	if hedging {
		rows = []string{"without hedging", "with hedging"}
	}
	chart := t.Plot("latency by percentile", rows, "percentile", "milliseconds")
	t.Note("The chart reads percentiles off all " + strconv.Itoa(n) + " requests: the point above 95 is the time " +
		"within which 95% of them were answered. The slow tail is the climb at the right-hand end")
	drawPercentiles(chart, first, raced, hedging)

	summary := t.Table("summary", rows, []string{"p50", "p95", "p99", "copies sent"})
	summary.Set(0, p50, percentile(first, 50))
	summary.Set(0, p95, percentile(first, 95))
	summary.Set(0, p99, percentile(first, 99))
	summary.Set(0, copies, n)
	if delay == noHedge {
		t.Note("Half the requests answer within " + strconv.Itoa(percentile(first, 50)) +
			" ms, but one in a hundred takes " + strconv.Itoa(percentile(first, 99)) +
			" ms or more: the tail, not the median, is what a user of many calls feels")
		return
	}
	extra := 0
	wasted := 0 // second copies sent during the slow period
	for i := 0; i < n; i++ {
		if first[i] > delay {
			extra++
			if slowFrom <= i && i < slowTo {
				wasted++
			}
		}
	}
	summary.Set(1, p50, percentile(raced, 50))
	summary.Set(1, p95, percentile(raced, 95))
	summary.Set(1, p99, percentile(raced, 99))
	summary.Set(1, copies, n+extra)
	t.Set("extra load", strconv.Itoa((200*extra+n)/(2*n))+"%")
	before := percentile(first, 50)
	after := percentile(raced, 50)
	var median string
	if after == before {
		median = "stays at " + strconv.Itoa(after) + " ms"
	} else {
		median = "goes from " + strconv.Itoa(before) + " ms to " + strconv.Itoa(after) + " ms"
	}
	t.Note(strconv.Itoa(extra) + " second copies for " + strconv.Itoa(n) + " requests. The 99th percentile goes from " +
		strconv.Itoa(percentile(first, 99)) + " ms to " + strconv.Itoa(percentile(raced, 99)) + " ms and the median " +
		median)
	if wasted > 0 {
		t.Note(strconv.Itoa(wasted) + " of the second copies went out during the slow period, when a second copy is " +
			"as slow as the first: they bought almost nothing and added load to a service already in trouble")
	}
}
