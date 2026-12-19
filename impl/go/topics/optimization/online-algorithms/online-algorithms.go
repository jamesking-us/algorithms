// Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
// worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
// the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
// and paging (least recently used against Belady's offline optimum).
package onlinealgorithms

import (
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// decimal writes the number to two decimal places without trailing zeros, the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Floor(math.Abs(value)*100.0 + 0.5))
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// -- Ski rental -----------------------------------------------------------------------------------

// breakEvenCost is what renting at 1 a day and buying on the day the rent would reach the price costs
// over a season.
func breakEvenCost(days, price int) int {
	if days < price {
		return days
	}
	return price - 1 + price
}

func skiRental(input algoviz.JSON, t *algoviz.Tracer) {
	price := input.Get("price").Int()
	days := input.Get("days").Int()
	t.Set("price", price)
	chart := t.Plot("cost", []string{"rent, then buy", "best in hindsight"}, "day", "cost so far",
		algoviz.Steps("rent, then buy", "best in hindsight"))
	t.Note("Skis cost " + strconv.Itoa(price) + " to buy or 1 a day to rent, and nobody knows how long the season will last. " +
		"Rent until the rent paid plus one more day would reach the price, then buy")
	paid := 0
	owned := false
	for day := 1; day <= days; day++ {
		t.Set("day", day)
		if !owned {
			if paid+1 < price {
				paid++
				t.Set("decision", "rent")
			} else {
				paid += price
				owned = true
				t.Set("decision", "buy")
				t.Note("Day " + strconv.Itoa(day) + ": " + strconv.Itoa(day-1) +
					" days of rent plus one more would reach the price, so buy")
			}
		}
		chart.Add("rent, then buy", float64(day), float64(paid))
		chart.Add("best in hindsight", float64(day), float64(min(day, price)))
	}
	best := min(days, price)
	t.Note("The season lasted " + strconv.Itoa(days) + " days. Knowing that, the best choice costs " + strconv.Itoa(best) +
		"; the rule paid " + strconv.Itoa(paid) + ", " + decimal(float64(paid)/float64(best)) + " times as much")
	// The same rule against every season the future might bring.
	ratios := t.Plot("ratio", []string{"rent, then buy", "buy on day 1", "always rent"}, "season length (days)",
		"cost / best in hindsight", algoviz.LogY())
	ratios.Reference("twice the best", 2)
	for length := 1; length <= 3*price; length++ {
		hindsight := min(length, price)
		ratios.Add("rent, then buy", float64(length), float64(breakEvenCost(length, price))/float64(hindsight))
		ratios.Add("buy on day 1", float64(length), float64(price)/float64(hindsight))
		ratios.Add("always rent", float64(length), float64(length)/float64(hindsight))
	}
	t.Note("Whatever the season, the rule pays at most " + decimal(float64(2*price-1)/float64(price)) + " times the best: it is " +
		"2-competitive. Buying at once can pay " + strconv.Itoa(price) + " times the best, and renting has no limit at all")
}

// -- The secretary problem ------------------------------------------------------------------------

// hire watches the first skip candidates without hiring, then hires the first who beats them all (or the
// last). Returns the position hired.
func hire(scores []int, skip int) int {
	bestSeen := 0
	for i := 0; i < skip; i++ {
		bestSeen = max(bestSeen, scores[i])
	}
	for i := skip; i < len(scores); i++ {
		if scores[i] > bestSeen {
			return i
		}
	}
	return len(scores) - 1
}

func secretary(input algoviz.JSON, t *algoviz.Tracer) {
	n := input.Get("n").Int()
	trials := input.Get("trials").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	skip := int(float64(n) * fmath.Exp(-1.0)) // n / e, rounded down
	var order []int                           // scores: n is the best candidate
	for score := 1; score <= n; score++ {
		order = append(order, score)
	}
	algoviz.Shuffle(prng, order)
	candidates := t.Array("candidates", slices.Clone(order))
	t.Set("skip", skip)
	t.Note(strconv.Itoa(n) + " candidates arrive one at a time, and each must be hired or turned away on the spot. " +
		"Watch the first " + strconv.Itoa(skip) + " (n / e) without hiring, then hire the first who beats all of them")
	candidates.Range("watched", 0, skip-1)
	bestSeen := 0
	bestAt := -1
	for i := 0; i < skip; i++ {
		candidates.Pointer("now", i)
		score := candidates.Get(i)
		if score > bestSeen {
			bestSeen = score
			bestAt = i
		}
	}
	candidates.Pointer("now", -1)
	if bestAt >= 0 {
		candidates.Mark(bestAt, "pivot")
		t.Set("best watched", bestSeen)
	}
	hired := n - 1
	for i := skip; i < n; i++ {
		candidates.Pointer("now", i)
		score := candidates.Get(i)
		if score > bestSeen {
			hired = i
			break
		}
		candidates.Mark(i, "rejected")
	}
	candidates.Pointer("now", -1)
	candidates.Mark(hired, "target")
	top := slices.Index(order, n)
	if hired == top {
		t.Note("Hired the candidate at position " + strconv.Itoa(hired+1) + ", the best of all " + strconv.Itoa(n))
	} else {
		candidates.Mark(top, "path")
		t.Note("Hired the candidate at position " + strconv.Itoa(hired+1) + ", scoring " + strconv.Itoa(order[hired]) +
			"; the best, " + strconv.Itoa(n) + ", was at position " + strconv.Itoa(top+1))
	}
	// Monte Carlo: how often each rule hires the very best, over many random orders.
	chart := t.Plot("chance of hiring the best", []string{"observed"}, "candidates watched first",
		"fraction of trials", algoviz.YRange(0, 1))
	chart.Reference("1/e", fmath.Exp(-1.0))
	bestWins := 0
	bestSkip := 0
	for watched := 0; watched < n; watched++ {
		wins := 0
		for trial := 0; trial < trials; trial++ {
			algoviz.Shuffle(prng, order)
			if order[hire(order, watched)] == n {
				wins++
			}
		}
		chart.Add("observed", float64(watched), float64(wins)/float64(trials))
		if wins > bestWins {
			bestWins = wins
			bestSkip = watched
		}
	}
	t.Note("Over " + strconv.Itoa(trials) + " random orders for each rule, watching " + strconv.Itoa(bestSkip) +
		" first did best, hiring the very best " + "candidate in " + strconv.Itoa(bestWins) + " of " + strconv.Itoa(trials) +
		". As n grows the best rule watches n / e and wins with " + "probability 1/e, whatever the scores")
}

// -- Paging ---------------------------------------------------------------------------------------

// adversaryRequests gives requests chosen by someone who watches LRU's frames and always asks for a page
// it does not hold.
func adversaryRequests(frames, count int) string {
	var held []int // LRU order: least recently used first
	var requests strings.Builder
	for k := 0; k < count; k++ {
		page := 0
		for slices.Contains(held, page) {
			page++
		}
		requests.WriteByte(byte('A' + page))
		if len(held) == frames {
			held = slices.Delete(held, 0, 1)
		}
		held = append(held, page)
	}
	return requests.String()
}

// nextUse is the next position after now at which the page is requested, or the length of the list if never.
func nextUse(requests string, now int, page string) int {
	for i := now + 1; i < len(requests); i++ {
		if requests[i] == page[0] {
			return i
		}
	}
	return len(requests)
}

// chooseVictim gives an empty frame if there is one; otherwise LRU's or Belady's choice of page to evict.
func chooseVictim(held []string, lastUsed []int, requests string, now, policy int) int {
	for f := range held {
		if held[f] == "" {
			return f
		}
	}
	victim := 0
	for f := 1; f < len(held); f++ {
		if policy == 0 {
			if lastUsed[f] < lastUsed[victim] {
				victim = f
			}
		} else if nextUse(requests, now, held[f]) > nextUse(requests, now, held[victim]) {
			victim = f
		}
	}
	return victim
}

func paging(input algoviz.JSON, t *algoviz.Tracer) {
	frames := input.Get("frames").Int()
	given := input.Has("requests")
	var requests string
	if given {
		requests = input.Get("requests").Str()
	} else {
		requests = adversaryRequests(frames, input.Get("adversary").Int())
	}
	text := t.Text("requests", requests)
	var columns []string
	for f := 1; f <= frames; f++ {
		columns = append(columns, "frame "+strconv.Itoa(f))
	}
	table := t.Table("frames", []string{"LRU", "Belady"}, columns)
	chart := t.Plot("faults", []string{"LRU", "Belady"}, "request", "faults so far", algoviz.Steps("LRU", "Belady"))
	held := [2][]string{make([]string, frames), make([]string, frames)} // per policy
	lastUsed := make([]int, frames)                                     // for LRU
	faults := [2]int{0, 0}
	loaded := [2]int{-1, -1} // the frame each policy loaded last, to unmark it
	if given {
		t.Note("LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, " +
			"which only an offline policy can know")
	} else {
		t.Note("The requests come from an adversary who watches LRU and always asks for the one page of " +
			strconv.Itoa(frames+1) + " it does not hold. Belady sees the whole list in advance")
	}
	for now := 0; now < len(requests); now++ {
		text.Pointer("now", now)
		page := string(text.Get(now))
		for policy := 0; policy < 2; policy++ {
			frame := -1
			for f := 0; f < frames; f++ {
				if held[policy][f] == page {
					frame = f
				}
			}
			if frame == -1 {
				faults[policy]++
				frame = chooseVictim(held[policy], lastUsed, requests, now, policy)
				if loaded[policy] >= 0 {
					table.Mark(policy, loaded[policy], "idle")
				}
				held[policy][frame] = page
				table.SetText(policy, frame, page)
				table.Mark(policy, frame, "target")
				loaded[policy] = frame
			}
			if policy == 0 {
				lastUsed[frame] = now + 1
			}
		}
		chart.Add("LRU", float64(now+1), float64(faults[0]))
		chart.Add("Belady", float64(now+1), float64(faults[1]))
	}
	text.Pointer("now", -1)
	t.Set("LRU faults", faults[0])
	t.Set("Belady faults", faults[1])
	t.Note("LRU faulted " + strconv.Itoa(faults[0]) + " times and Belady " + strconv.Itoa(faults[1]) + ". With " +
		strconv.Itoa(frames) + " frames no online policy " + "can promise better than " + strconv.Itoa(frames) +
		" times Belady's count, and LRU keeps within that")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	switch input.Get("problem").Str() {
	case "ski rental":
		skiRental(input, t)
	case "secretary":
		t.Legend("pivot", "Best watched")
		t.Legend("target", "Hired")
		t.Legend("rejected", "Turned away")
		t.Legend("path", "Best of all")
		secretary(input, t)
	default:
		t.Legend("target", "Just loaded")
		paging(input, t)
	}
}
