// Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
// every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
// Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through.
package tokenbucket

import (
	"strconv"

	"algoviz"
)

// limit serves requests[k] requests at tick k, starting with a full bucket. It returns how many
// were accepted at each tick.
func limit(capacity, rate int, requests []int, t *algoviz.Tracer) []int {
	slots := make([]int, capacity)
	for k := range slots {
		slots[k] = 1
	}
	bucket := t.Array("bucket", slots) // one slot per token the bucket can hold
	var columns []string
	for k := range requests {
		columns = append(columns, strconv.Itoa(k))
	}
	ticks := t.Table("ticks", []string{"requests", "accepted", "dropped", "tokens"}, columns)
	chart := t.Plot("over time", []string{"tokens", "requests", "accepted"}, "tick", "count")
	tokens := capacity
	var acceptedAt []int
	warned := false // the first drop gets a note
	for now := range requests {
		// Refill: `rate` tokens a tick, but never more than the bucket holds.
		added := 0
		for added < rate && tokens < capacity {
			bucket.Set(tokens, 1)
			tokens++
			added++
		}

		arriving := requests[now]
		ticks.Set(0, now, arriving)
		accepted := 0
		for k := 0; k < arriving; k++ {
			if tokens > 0 {
				tokens-- // the request spends a token and goes through
				bucket.Extent(tokens, capacity)
				accepted++
			}
		}
		dropped := arriving - accepted
		if dropped > 0 && !warned {
			t.Note("The bucket ran dry at tick " + strconv.Itoa(now) + ": " + strconv.Itoa(dropped) + " of " +
				strconv.Itoa(arriving) + " requests are dropped")
			warned = true
		}
		ticks.Set(1, now, accepted)
		ticks.Set(2, now, dropped)
		ticks.Set(3, now, tokens)
		if accepted > 0 {
			ticks.Mark(1, now, "target")
		}
		if dropped > 0 {
			ticks.Mark(2, now, "rejected")
		}
		chart.Add("tokens", float64(now), float64(tokens))
		chart.Add("requests", float64(now), float64(arriving))
		chart.Add("accepted", float64(now), float64(accepted))
		acceptedAt = append(acceptedAt, accepted)
	}
	total := 0
	for _, accepted := range acceptedAt {
		total += accepted
	}
	t.Set("accepted", total)
	sum := 0
	for _, r := range requests {
		sum += r
	}
	t.Set("dropped", sum-total)
	return acceptedAt
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Accepted")
	t.Legend("rejected", "Dropped")
	limit(input.Get("capacity").Int(), input.Get("rate").Int(), input.Get("requests").Ints(), t)
}
