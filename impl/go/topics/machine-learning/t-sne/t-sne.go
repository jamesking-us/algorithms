// t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.
//
// First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
// space: a bell curve around each point, its width chosen so that every point has about `perplexity`
// effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
// with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
// pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.
package tsne

import (
	"algoviz"
	"algoviz/fmath"
)

func squaredDistances(data [][]float64) [][]float64 {
	n := len(data)
	result := make([][]float64, n)
	for i := 0; i < n; i++ {
		result[i] = make([]float64, n)
		for j := 0; j < n; j++ {
			total := 0.0
			for d := range data[i] {
				diff := data[i][d] - data[j][d]
				total += diff * diff
			}
			result[i][j] = total
		}
	}
	return result
}

// conditionalRow is p_j|i proportional to exp(-beta * d_ij^2), with the entropy of that
// distribution in nats. Distances are counted from the nearest neighbour's. That changes no
// probability, but the nearest term is exp(0) = 1, so the sum cannot underflow to 0 however narrow
// the bell.
func conditionalRow(distances []float64, i int, beta float64) ([]float64, float64) {
	nearest := -1.0
	for j := range distances {
		if j != i && (nearest < 0.0 || distances[j] < nearest) {
			nearest = distances[j]
		}
	}
	row := make([]float64, len(distances))
	total := 0.0
	for j := range distances {
		value := 0.0
		if j != i {
			value = fmath.Exp(-beta * (distances[j] - nearest))
		}
		row[j] = value
		total += value
	}
	if total == 0.0 {
		return row, 0.0 // a point with no neighbours at all
	}
	weighted := 0.0
	for j := range distances {
		row[j] = row[j] / total
		weighted += (distances[j] - nearest) * row[j]
	}
	return row, fmath.Log(total) + beta*weighted
}

// calibrate finds, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity.
func calibrate(distances []float64, i int, perplexity float64) []float64 {
	target := fmath.Log(perplexity) // perplexity 2^H in bits is e^H in nats
	beta := 1.0
	low := 0.0
	high := -1.0 // no upper bound found yet
	row, entropy := conditionalRow(distances, i, beta)
	for attempt := 0; attempt < 50; attempt++ {
		if entropy-target < 1e-5 && target-entropy < 1e-5 {
			break
		}
		if entropy > target {
			low = beta // too many neighbours: narrow the bell
			if high < 0.0 {
				beta = beta * 2.0
			} else {
				beta = (beta + high) / 2.0
			}
		} else {
			high = beta // too few: widen it
			beta = (beta + low) / 2.0
		}
		row, entropy = conditionalRow(distances, i, beta)
	}
	return row
}

// affinities are the symmetric p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs.
func affinities(data [][]float64, perplexity float64, table *algoviz.Grid) [][]float64 {
	n := len(data)
	distances := squaredDistances(data)
	conditional := make([][]float64, n)
	for i := 0; i < n; i++ {
		conditional[i] = calibrate(distances[i], i, perplexity)
	}
	p := make([][]float64, n)
	for i := 0; i < n; i++ {
		p[i] = make([]float64, n)
		for j := 0; j < n; j++ {
			p[i][j] = (conditional[i][j] + conditional[j][i]) / (2.0 * float64(n))
			table.SetReal(i, j, p[i][j])
		}
	}
	return p
}

// lowAffinities is the unnormalised 1 / (1 + d^2) for every pair on the plane, and their sum.
func lowAffinities(plane *algoviz.Plane, points []int) ([][]float64, float64) {
	n := len(points)
	kernel := make([][]float64, n)
	total := 0.0
	for i := 0; i < n; i++ {
		kernel[i] = make([]float64, n)
		for j := 0; j < n; j++ {
			if i != j {
				dx := plane.X(points[i]) - plane.X(points[j])
				dy := plane.Y(points[i]) - plane.Y(points[j])
				kernel[i][j] = 1.0 / (1.0 + dx*dx + dy*dy)
				total += kernel[i][j]
			}
		}
	}
	return kernel, total
}

// divergence is KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods.
func divergence(p, kernel [][]float64, total float64) float64 {
	result := 0.0
	for i := range p {
		for j := range p {
			if i != j && p[i][j] > 0.0 {
				result += p[i][j] * fmath.Log(p[i][j]*total/kernel[i][j])
			}
		}
	}
	return result
}

// step takes one step of gradient descent with momentum. Returns the divergence before the step.
func step(p [][]float64, plane *algoviz.Plane, points []int, velocity [][]float64, rate,
	momentum, exaggeration float64) float64 {
	n := len(points)
	kernel, total := lowAffinities(plane, points)
	loss := divergence(p, kernel, total)
	gradients := make([][2]float64, n)
	for i := 0; i < n; i++ {
		gx := 0.0
		gy := 0.0
		for j := 0; j < n; j++ {
			if i != j {
				// 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
				strength := 4.0 * (exaggeration*p[i][j] - kernel[i][j]/total) * kernel[i][j]
				gx += strength * (plane.X(points[i]) - plane.X(points[j]))
				gy += strength * (plane.Y(points[i]) - plane.Y(points[j]))
			}
		}
		gradients[i] = [2]float64{gx, gy}
	}
	for i := 0; i < n; i++ {
		velocity[i][0] = momentum*velocity[i][0] - rate*gradients[i][0]
		velocity[i][1] = momentum*velocity[i][1] - rate*gradients[i][1]
		plane.Move(points[i], plane.X(points[i])+velocity[i][0], plane.Y(points[i])+velocity[i][1])
	}
	return loss
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var data [][]float64
	for _, row := range input.Get("data").Items() {
		data = append(data, row.Floats())
	}
	n := len(data)
	names := input.Get("names").Strs()
	table := t.Table("affinity", names, names)
	p := affinities(data, input.Get("perplexity").Float(), table)

	plane := t.Plane("layout", input.Get("plane"))
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	var points []int
	for i := 0; i < n; i++ {
		x := prng.NextGaussian() * 0.1
		y := prng.NextGaussian() * 0.1
		point := plane.AddPoint(x, y, names[i], "dot")
		plane.Group(point, input.Get("groups").At(i).Int())
		points = append(points, point)
	}
	chart := t.Plot("divergence", []string{"KL divergence"}, "iteration", "KL(P || Q)")

	velocity := make([][]float64, n)
	for i := range velocity {
		velocity[i] = make([]float64, 2)
	}
	iterations := input.Get("iterations").Int()
	every := input.Get("every").Int()
	early := input.Get("early").Int()
	rate := input.Get("rate").Float()
	momentum := input.Get("momentum").Float()
	exaggerated := input.Get("exaggeration").Float()
	t.Set("exaggeration", exaggerated)
	t.Pause() // the layout is redrawn only every few iterations
	for k := 1; k <= iterations; k++ {
		exaggeration := 1.0
		if k <= early {
			exaggeration = exaggerated
		}
		if k == early+1 {
			t.Resume()
			t.Set("exaggeration", 1.0)
			t.Note("Early exaggeration ends: the affinities p are no longer multiplied")
			t.Pause()
		}
		loss := step(p, plane, points, velocity, rate, momentum, exaggeration)
		if k%every == 0 || k == iterations {
			t.Resume()
			t.Set("iteration", k)
			for i := 0; i < n; i++ {
				plane.Move(points[i], plane.X(points[i]), plane.Y(points[i]))
			}
			chart.Add("KL divergence", float64(k), loss)
			t.Pause()
		}
	}
	t.Resume()
}
