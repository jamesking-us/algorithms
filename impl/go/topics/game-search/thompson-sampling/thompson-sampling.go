// Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
// rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
// updating that variant's distribution with what the visitor did.
package thompsonsampling

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

var states = []string{"target", "frontier", "path", "visited"} // variants A, B, C, D

const samples = 40 // each curve is drawn through samples + 1 points

// betaDraw is a sample from Beta(wins + 1, losses + 1), the belief about a rate after that many
// wins and losses.
//
// A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b)
// is a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
// parameters, which is all a count of wins and losses can give.
func betaDraw(wins, losses int, prng *algoviz.Prng) float64 {
	x := 0.0
	for k := 0; k < wins+1; k++ {
		x -= fmath.Log(1.0 - prng.NextDouble())
	}
	y := 0.0
	for k := 0; k < losses+1; k++ {
		y -= fmath.Log(1.0 - prng.NextDouble())
	}
	return x / (x + y)
}

// betaDensity is the density of Beta(wins + 1, losses + 1) at a rate: proportional to
// rate^wins * (1 - rate)^losses, scaled by (wins + losses + 1)! / (wins! losses!). Computed through
// logarithms so nothing overflows.
func betaDensity(wins, losses int, rate float64) float64 {
	if rate <= 0.0 {
		if wins == 0 {
			return float64(losses + 1)
		}
		return 0.0
	}
	if rate >= 1.0 {
		if losses == 0 {
			return float64(wins + 1)
		}
		return 0.0
	}
	logDensity := fmath.Log(float64(wins + losses + 1))
	for k := 1; k <= wins; k++ { // the binomial coefficient, one factor at a time
		logDensity += fmath.Log(float64(losses+k)) - fmath.Log(float64(k))
	}
	logDensity += float64(wins)*fmath.Log(rate) + float64(losses)*fmath.Log(1.0-rate)
	return fmath.Exp(logDensity)
}

// curve is the belief about one variant as a line across the plane, scaled so that its peak is at
// height 1.
func curve(wins, losses int) [][2]float64 {
	var heights [samples + 1]float64
	peak := 0.0
	for k := 0; k <= samples; k++ {
		heights[k] = betaDensity(wins, losses, float64(k)/samples)
		if heights[k] > peak {
			peak = heights[k]
		}
	}
	var points [][2]float64
	for k := 0; k <= samples; k++ {
		points = append(points, [2]float64{float64(k) / samples, heights[k] / peak})
	}
	return points
}

// percent writes a rate as a whole number of percent, rounded to the nearest.
func percent(rate float64) int {
	return int(rate*100.0 + 0.5)
}

// onePlace writes a non-negative number to one decimal place.
func onePlace(value float64) string {
	tenths := int(value*10.0 + 0.5)
	return strconv.Itoa(tenths/10) + "." + strconv.Itoa(tenths%10)
}

func letter(variant int) string {
	return string(rune('A' + variant))
}

// experiment holds variants of a page with unknown success rates, and what has been seen of each
// so far.
type experiment struct {
	rates    []float64
	strategy string
	prng     *algoviz.Prng
	plane    *algoviz.Plane
	wins     []int
	losses   []int
	shown    int // visitors so far
	traffic  *algoviz.Array
	markers  []int     // one point per variant, moved to each draw
	draws    []float64 // the latest draw for each variant
	winner   int       // the variant whose latest draw was highest
}

func newExperiment(rates []float64, strategy string, prng *algoviz.Prng, plane *algoviz.Plane, t *algoviz.Tracer) *experiment {
	e := &experiment{rates: rates, strategy: strategy, prng: prng, plane: plane}
	e.wins = make([]int, len(rates))
	e.losses = make([]int, len(rates))
	e.traffic = t.Array("traffic", make([]int, len(rates)))
	e.draws = make([]float64, len(rates))
	for i := range e.draws {
		e.draws[i] = 0.5
	}
	for variant := range rates {
		name := letter(variant)
		t.Legend(states[variant], "Variant "+name)
		e.traffic.Pointer(name, variant)
		// The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
		truth := plane.AddPoint(rates[variant], 1.1+0.1*float64(variant),
			name+" is really "+strconv.Itoa(percent(rates[variant]))+"%", "dot")
		plane.Mark(truth, states[variant])
		plane.Path(name, curve(0, 0), false, states[variant])
		if strategy == "thompson" {
			marker := plane.AddPoint(0.5, 0.0, name, "diamond")
			plane.Mark(marker, states[variant])
			e.markers = append(e.markers, marker)
		}
	}
	return e
}

func (e *experiment) visitorsOf(variant int) int {
	return e.wins[variant] + e.losses[variant]
}

// choose: Thompson sampling draws a rate for every variant from its belief and takes the highest
// draw. The even split takes the variants in turn.
func (e *experiment) choose() int {
	if e.strategy == "split" {
		return e.shown % len(e.rates)
	}
	e.winner = 0
	for variant := range e.rates {
		e.draws[variant] = betaDraw(e.wins[variant], e.losses[variant], e.prng)
		e.plane.Move(e.markers[variant], e.draws[variant], 0.0)
		if e.draws[variant] > e.draws[e.winner] {
			e.winner = variant
		}
	}
	e.plane.Probe(e.markers[e.winner])
	return e.winner
}

// showVisitor chooses a variant, shows it to one visitor and updates the belief about it. Returns
// the variant.
func (e *experiment) showVisitor() int {
	variant := e.choose()
	converted := e.prng.NextDouble() < e.rates[variant]
	e.shown++
	if converted {
		e.wins[variant]++
	} else {
		e.losses[variant]++
	}
	e.traffic.Set(variant, e.wins[variant]+e.losses[variant])
	e.plane.Path(letter(variant), curve(e.wins[variant], e.losses[variant]), false, states[variant])
	return variant
}

// redraw brings the latest draws, the bars and the curves up to date, given the traffic the bars
// showed last.
func (e *experiment) redraw(drawn []int) {
	if e.strategy == "thompson" {
		for variant := range e.rates {
			e.plane.Move(e.markers[variant], e.draws[variant], 0.0)
		}
		e.plane.Probe(e.markers[e.winner])
	}
	for variant := range e.rates {
		visitors := e.wins[variant] + e.losses[variant]
		if visitors != drawn[variant] {
			drawn[variant] = visitors
			e.traffic.Set(variant, visitors)
			e.plane.Path(letter(variant), curve(e.wins[variant], e.losses[variant]), false, states[variant])
		}
	}
}

// runTest shows the page to `visitors` people. The first few are traced one by one; after that the
// picture is brought up to date every reportEvery visitors. Regret is the conversions lost, in
// expectation, against showing everyone the best variant. Returns how many visitors each variant got.
func runTest(rates []float64, strategy string, visitors, shownOneByOne, reportEvery int, seed uint64,
	plane *algoviz.Plane, t *algoviz.Tracer) []int {
	e := newExperiment(rates, strategy, algoviz.NewPrng(seed), plane, t)
	split := strategy == "split"
	name := "Thompson sampling"
	series := []string{name, "even split"}
	if split {
		name = "even split"
		series = []string{"even split"}
	}
	chart := t.Plot("regret", series, "visitors", "conversions lost")
	best := 0
	for variant := 1; variant < len(rates); variant++ {
		if rates[variant] > rates[best] {
			best = variant
		}
	}
	regret := 0.0
	splitRegret := 0.0 // what taking the variants in turn would have lost by now
	drawn := make([]int, len(rates))
	if shownOneByOne == 0 {
		t.Pause()
	}
	for visitor := 1; visitor <= visitors; visitor++ {
		if visitor <= shownOneByOne {
			t.Set("visitor", visitor)
		}
		variant := e.showVisitor()
		regret += rates[best] - rates[variant]
		splitRegret += rates[best] - rates[(visitor-1)%len(rates)]
		t.Resume() // if it was paused: what follows is recorded
		if visitor == shownOneByOne && visitor < visitors {
			t.Note("Later visitors are handled the same way. From here on the picture is brought up to date " +
				"every " + strconv.Itoa(reportEvery) + " visitors")
			for other := range rates {
				drawn[other] = e.visitorsOf(other)
			}
		}
		if visitor%reportEvery == 0 || visitor == visitors {
			if visitor > shownOneByOne {
				t.Set("visitor", visitor)
				e.redraw(drawn)
			}
			chart.Add(name, float64(visitor), regret)
			if !split {
				chart.Add("even split", float64(visitor), splitRegret)
			}
		}
		if visitor >= shownOneByOne && visitor < visitors {
			t.Pause() // the next visitor is handled, but not recorded step by step
		}
	}
	share := percent(float64(e.visitorsOf(best)) / float64(visitors))
	t.Note(name + ": the best variant, " + letter(best) + ", was shown to " + strconv.Itoa(share) + "% of the " +
		strconv.Itoa(visitors) + " visitors. Conversions lost to the other variants, in expectation: " + onePlace(regret))
	traffic := make([]int, len(rates))
	for variant := range rates {
		traffic[variant] = e.visitorsOf(variant)
	}
	return traffic
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("beliefs", input.Get("plane"))
	rates := input.Get("rates").Floats()
	runTest(rates, input.Get("strategy").Str(), input.Get("visitors").Int(), input.Get("shown").Int(),
		input.Get("report_every").Int(), uint64(input.Get("seed").Int()), plane, t)
}
