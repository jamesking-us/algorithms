// Contrastive learning: pull the two views of each item together and push every other item away.
//
// Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
// product of their embeddings. For each view the loss is a softmax over all the other views, at a
// temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
// circle. Here each embedding is its own free parameter; a real system trains a network that produces them.
package contrastivelearning

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// squareRoot is Newton's method for the square root, written out so every language rounds the same way.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	guess := 1.0
	if x > 1.0 {
		guess = x
	}
	for k := 0; k < 60; k++ {
		guess = 0.5 * (guess + x/guess)
	}
	return guess
}

// ontoCircle is the unit vector in the direction of (x, y).
func ontoCircle(x, y float64) []float64 {
	length := squareRoot(x*x + y*y)
	return []float64{x / length, y / length}
}

// similarity is the dot product of two unit vectors: the cosine of the angle between them.
func similarity(a, b []float64) float64 {
	return a[0]*b[0] + a[1]*b[1]
}

// partner: views 2k and 2k+1 are the two views of item k.
func partner(view int) int {
	if view%2 == 0 {
		return view + 1
	}
	return view - 1
}

// attention is the softmax over every view but i itself of similarity / temperature: how hard i looks at each.
func attention(u [][]float64, i int, temperature float64) []float64 {
	n := len(u)
	scores := make([]float64, n)
	for k := 0; k < n; k++ {
		scores[k] = similarity(u[i], u[k]) / temperature
	}
	top := scores[partner(i)]
	for k := 0; k < n; k++ {
		if k != i && scores[k] > top {
			top = scores[k]
		}
	}
	weights := make([]float64, n)
	for k := 0; k < n; k++ {
		if k != i {
			weights[k] = fmath.Exp(scores[k] - top)
		}
	}
	total := 0.0
	for _, w := range weights {
		total += w
	}
	for k := 0; k < n; k++ {
		weights[k] = weights[k] / total
	}
	return weights
}

// loss is the mean over views of -log(share of the softmax the partner gets); without the push, just -similarity / T.
func loss(u [][]float64, temperature float64, push bool) float64 {
	total := 0.0
	for i := range u {
		if push {
			total -= fmath.Log(attention(u, i, temperature)[partner(i)])
		} else {
			total -= similarity(u[i], u[partner(i)]) / temperature
		}
	}
	return total / float64(len(u))
}

// slopes is the slope of the loss with respect to each embedding. The loss of view i changes with
// the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T: negative for the partner
// (raise that similarity), positive for everyone else (lower it).
func slopes(u [][]float64, temperature float64, push bool) [][2]float64 {
	n := len(u)
	result := make([][2]float64, n)
	for i := 0; i < n; i++ {
		p := make([]float64, n)
		if push {
			p = attention(u, i, temperature)
		}
		for k := 0; k < n; k++ {
			if k == i {
				continue
			}
			own := 0.0
			if k == partner(i) {
				own = 1.0
			}
			rate := (p[k] - own) / (temperature * float64(n))
			// s(i, k) = u[i] . u[k] depends on both ends.
			result[i][0] += rate * u[k][0]
			result[i][1] += rate * u[k][1]
			result[k][0] += rate * u[i][0]
			result[k][1] += rate * u[i][1]
		}
	}
	return result
}

// step takes one step of gradient descent, then every embedding is put back on the circle.
func step(u [][]float64, temperature float64, push bool, rate float64) {
	g := slopes(u, temperature, push)
	for i := range u {
		u[i] = ontoCircle(u[i][0]-rate*g[i][0], u[i][1]-rate*g[i][1])
	}
}

// ownPair is the mean similarity of a view and its partner: 1 when every pair has met.
func ownPair(u [][]float64) float64 {
	total := 0.0
	for i := range u {
		total += similarity(u[i], u[partner(i)])
	}
	return total / float64(len(u))
}

// nearestOther is the mean, over views, of the similarity to the closest view of a different item.
func nearestOther(u [][]float64) float64 {
	total := 0.0
	for i := range u {
		best := -1.0
		for k := range u {
			if k != i && k != partner(i) {
				best = max(best, similarity(u[i], u[k]))
			}
		}
		total += best
	}
	return total / float64(len(u))
}

// circle gives points around the unit circle, for the picture only.
func circle(segments int) [][2]float64 {
	var points [][2]float64
	for k := 0; k < segments; k++ {
		angle := 2.0 * fmath.Pi * float64(k) / float64(segments)
		x := fmath.Cos(angle)
		y := fmath.Sin(angle)
		points = append(points, [2]float64{x, y})
	}
	return points
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("items").Strs()
	temperature := input.Get("temperature").Float()
	push := input.Get("push").Bool()
	startSpread := input.Get("start_spread").Float()
	rate := input.Get("rate").Float()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	// An untrained start: every embedding is the same direction plus a little noise.
	u := make([][]float64, 2*len(names))
	for i := range u {
		dx := prng.NextGaussian() * startSpread
		dy := prng.NextGaussian() * startSpread
		u[i] = ontoCircle(1.0+dx, dy)
	}

	plane := t.Plane("embeddings", input.Get("plane"))
	plane.Path("unit circle", circle(48), true, nil)
	var points []int
	for i := range u {
		point := plane.AddPoint(u[i][0], u[i][1], names[i/2]+strconv.Itoa(i%2+1), "dot")
		plane.Group(point, i/2)
		points = append(points, point)
	}
	chart := t.Plot("similarity", []string{"own pair", "nearest other item"}, "epoch", "similarity")
	lossChart := t.Plot("loss", []string{"loss"}, "epoch", "loss")
	t.Set("temperature", temperature)
	t.Set("epoch", 0)
	chart.Add("own pair", 0, ownPair(u))
	chart.Add("nearest other item", 0, nearestOther(u))
	lossChart.Add("loss", 0, loss(u, temperature, push))
	if !push {
		t.Note("The push-apart term is switched off: only the pull between the two views of an item is left")
	}

	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	for epoch := 1; epoch <= epochs; epoch++ {
		step(u, temperature, push, rate)
		if epoch%every == 0 || epoch == epochs {
			t.Set("epoch", epoch)
			for i := range u {
				plane.Move(points[i], u[i][0], u[i][1])
			}
			chart.Add("own pair", float64(epoch), ownPair(u))
			chart.Add("nearest other item", float64(epoch), nearestOther(u))
			lossChart.Add("loss", float64(epoch), loss(u, temperature, push))
		}
	}

	pair := ownPair(u)
	other := nearestOther(u)
	t.Set("own pair", pair)
	t.Set("nearest other item", other)
	// With the items spread evenly round the circle, neighbours would be this similar and no more.
	even := fmath.Cos(2.0 * fmath.Pi / float64(len(names)))
	switch {
	case other > 0.9:
		t.Note("Other items are as close as the partner: the embedding cannot tell items apart")
	case pair > 0.9 && other > even+0.15:
		t.Note("Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak")
	case pair > 0.9:
		t.Note("Each pair has met and the items stand apart: similarity now means same item")
	default:
		t.Note("The pairs have not met yet")
	}
}
