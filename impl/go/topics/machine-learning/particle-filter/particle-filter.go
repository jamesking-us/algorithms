// Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.
//
// The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
// position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
// random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
// how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
// is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
// and likely ones multiply.
package particlefilter

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// nearestDoor is the distance from x to the closest door.
func nearestDoor(doors []float64, x float64) float64 {
	best := -1.0
	for _, door := range doors {
		var d float64
		if door > x {
			d = door - x
		} else {
			d = x - door
		}
		if best < 0.0 || d < best {
			best = d
		}
	}
	return best
}

// likelihood is how likely the reading is from position x: a bell curve around the true distance to the nearest door.
func likelihood(doors []float64, x, reading, noise float64) float64 {
	errorTerm := reading - nearestDoor(doors, x)
	return fmath.Exp(-(errorTerm * errorTerm) / (2.0 * noise * noise))
}

// resample is systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights.
func resample(weights []float64, prng *algoviz.Prng) []int {
	n := len(weights)
	total := 0.0
	for _, w := range weights {
		total += w
	}
	step := total / float64(n)
	pointer := prng.NextDouble() * step
	chosen := make([]int, n)
	running := weights[0]
	i := 0
	for k := 0; k < n; k++ {
		for pointer > running && i < n-1 {
			i++
			running += weights[i]
		}
		chosen[k] = i
		pointer += step
	}
	return chosen
}

func fill(values []float64, value float64) {
	for i := range values {
		values[i] = value
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Robot")
	t.Legend("path", "Door")
	plane := t.Plane("corridor", input.Get("plane"))
	length := plane.XMax()
	doors := input.Get("doors").Floats()
	for d := range doors {
		plane.Path("door "+strconv.Itoa(d+1), [][2]float64{{doors[d], 0.0}, {doors[d], plane.YMax()}}, false, "path")
	}
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	count := input.Get("particles").Int()
	noise := input.Get("sensor_noise").Float()
	slip := input.Get("motion_noise").Float()
	resampling := input.Get("resample").Bool()

	// With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
	// A particle's height on the picture is its weight, as a fraction of the heaviest one's.
	xs := make([]float64, count)
	weights := make([]float64, count)
	particles := make([]int, count)
	for k := 0; k < count; k++ {
		x := (float64(k) + 0.5) * length / float64(count)
		xs[k] = x
		weights[k] = 1.0
		particles[k] = plane.Add(x, 1.0)
	}
	robotX := input.Get("start").Float()
	robot := plane.AddPoint(robotX, 0.0, "robot", "diamond")
	plane.Mark(robot, "target")
	if !resampling {
		t.Note("Without resampling the particles never move to where the evidence points; only their weights change")
	}

	moves := input.Get("moves").Floats()
	for step := 1; step <= len(moves); step++ {
		t.Set("step", step)
		// Move: the robot moves, and every particle makes the same move with its own random slip.
		move := moves[step-1]
		robotX = robotX + move
		plane.Move(robot, robotX, 0.0)
		for k := 0; k < count; k++ {
			slipK := prng.NextGaussian() * slip
			x := min(max(xs[k]+move+slipK, 0.0), length)
			xs[k] = x
			plane.Move(particles[k], x, weights[k])
		}

		// Weight: the robot reads its distance to the nearest door, with noise, and each weight is
		// multiplied by how well its particle explains the reading.
		errorTerm := prng.NextGaussian() * noise
		reading := max(nearestDoor(doors, robotX)+errorTerm, 0.0)
		t.Set("reading", reading)
		heaviest := 0.0
		for k := 0; k < count; k++ {
			weights[k] = weights[k] * likelihood(doors, xs[k], reading, noise)
			if weights[k] > heaviest {
				heaviest = weights[k]
			}
		}
		if heaviest == 0.0 {
			t.Note("No particle explains the reading at all; the weights are reset to equal")
			heaviest = 1.0
			fill(weights, 1.0)
		}
		total := 0.0
		squares := 0.0
		estimate := 0.0
		for k := 0; k < count; k++ {
			weights[k] = weights[k] / heaviest // only the ratios matter; this keeps them from underflowing
			plane.Move(particles[k], xs[k], weights[k])
			total += weights[k]
			squares += weights[k] * weights[k]
			estimate += weights[k] * xs[k]
		}
		t.Set("estimate", estimate/total)
		t.Set("effective particles", total*total/squares)

		// Resample: draw a new generation in proportion to the weights; they all weigh the same again.
		if resampling {
			chosen := resample(weights, prng)
			next := make([]float64, count)
			for k := 0; k < count; k++ {
				next[k] = xs[chosen[k]]
			}
			xs = next
			fill(weights, 1.0)
			for k := 0; k < count; k++ {
				plane.Move(particles[k], xs[k], 1.0)
			}
		}
	}
}
