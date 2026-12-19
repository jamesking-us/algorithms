// Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
// (the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
// gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
// horizon.
package timehorizon

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	ln2    = 0.6931471805599453
	epochs = 300
	rate   = 0.5
)

var states = []string{"target", "frontier"} // the first and the second system's curves

// doublings is the length on a log scale: log2 of the minutes, so one unit is a doubling.
func doublings(minutes float64) float64 {
	return fmath.Log(minutes) / ln2
}

// logLoss is the average of -log(probability the curve gave to what happened).
func logLoss(xs []float64, passed []int, centre, bias, slope float64) float64 {
	total := 0.0
	for i := 0; i < len(xs); i++ {
		z := bias + slope*(xs[i]-centre)
		margin := -z
		if passed[i] == 1 {
			margin = z
		}
		total += fmath.Log(1.0 + fmath.Exp(-margin))
	}
	return total / float64(len(xs))
}

// curve is the fitted probability of success, sampled across the plane.
func curve(plane *algoviz.Plane, centre, bias, slope float64) [][2]float64 {
	var points [][2]float64
	for k := 0; k < 33; k++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(k)/32
		points = append(points, [2]float64{x, fmath.Sigmoid(bias + slope*(x-centre))})
	}
	return points
}

// fit is gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x is the
// log length and centre is the mean of the xs. Return centre, bias and slope.
func fit(name, state string, xs []float64, passed []int, plane *algoviz.Plane, chart *algoviz.Plot) (float64, float64, float64) {
	n := len(xs)
	centre := 0.0
	for _, x := range xs {
		centre += x
	}
	centre /= float64(n)
	bias := 0.0
	slope := 0.0
	chart.Add(name, 0, logLoss(xs, passed, centre, bias, slope))
	for epoch := 1; epoch <= epochs; epoch++ {
		gradBias := 0.0
		gradSlope := 0.0
		for i := 0; i < n; i++ {
			errorTerm := fmath.Sigmoid(bias+slope*(xs[i]-centre)) - float64(passed[i])
			gradBias += errorTerm
			gradSlope += errorTerm * (xs[i] - centre)
		}
		bias -= rate * gradBias / float64(n)
		slope -= rate * gradSlope / float64(n)
		if epoch <= 10 || epoch%10 == 0 { // every early step, then every tenth
			plane.Path(name, curve(plane, centre, bias, slope), false, state)
			chart.Add(name, float64(epoch), logLoss(xs, passed, centre, bias, slope))
		}
	}
	return centre, bias, slope
}

// horizon is the log length at which the fitted curve crosses one half, or false if success does not fall
// with length.
func horizon(centre, bias, slope float64) (float64, bool) {
	if slope >= 0.0 {
		return 0, false
	}
	return centre - bias/slope, true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("tasks", input.Get("plane"))
	plane.Path("50%", [][2]float64{{plane.XMin(), 0.5}, {plane.XMax(), 0.5}}, false, nil)
	systems := input.Get("systems").Items()
	var names []string
	for _, system := range systems {
		names = append(names, system.Get("name").Str())
	}
	chart := t.Plot("log loss", names, "epoch", "log loss")
	for s := 0; s < len(systems); s++ {
		name := names[s]
		t.Legend(states[s], name)
		tasks := systems[s].Get("tasks").Items()
		xs := make([]float64, len(tasks))
		passed := make([]int, len(tasks))
		for i := 0; i < len(tasks); i++ {
			x := doublings(float64(tasks[i].At(0).Int()))
			outcome := tasks[i].At(1).Int()
			// Passes sit along the top and fails along the bottom; the second system a little inside.
			y := 0.06 * float64(s)
			if outcome == 1 {
				y = 1.0 - 0.06*float64(s)
			}
			point := plane.Add(x, y)
			plane.Mark(point, states[s])
			xs[i] = x
			passed[i] = outcome
		}
		centre, bias, slope := fit(name, states[s], xs, passed, plane, chart)
		crossing, found := horizon(centre, bias, slope)
		shortest := xs[0]
		longest := xs[0]
		for _, x := range xs {
			if x < shortest {
				shortest = x
			}
			if x > longest {
				longest = x
			}
		}
		if !found || crossing > longest+6.0 || crossing < shortest-6.0 {
			t.Note(name + ": the fitted curve does not cross 50% anywhere near these task lengths, " +
				"so they give no horizon")
			continue
		}
		minutes := int(fmath.Exp(crossing*ln2) + 0.5)
		if plane.XMin() <= crossing && crossing <= plane.XMax() {
			marker := plane.AddPoint(crossing, 0.5, name+": "+strconv.Itoa(minutes)+" min", "diamond")
			plane.Mark(marker, states[s])
		}
		t.Set("horizon of "+name+" (minutes)", minutes)
		if crossing > longest {
			t.Note(name + ": the curve crosses 50% at about " + strconv.Itoa(minutes) + " minutes, beyond the longest task " +
				"tried. That is an extrapolation: the suite needs longer tasks to pin it down")
		} else if crossing < shortest {
			t.Note(name + ": the curve crosses 50% at about " + strconv.Itoa(minutes) + " minutes, below the shortest task " +
				"tried. That is an extrapolation: the suite needs shorter tasks to pin it down")
		} else {
			t.Note(name + ": the curve crosses 50% at about " + strconv.Itoa(minutes) + " minutes, its 50% time horizon")
		}
	}
}
