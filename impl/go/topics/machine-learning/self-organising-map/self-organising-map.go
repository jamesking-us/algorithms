// Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.
//
// The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
// matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
// by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
// first the chain as a whole unfolds over the data, then each unit settles on its own patch.
package selforganisingmap

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// winner is the index of the unit closest to the sample; the earliest one if several are equally close.
func winner(plane *algoviz.Plane, units []int, sample int) int {
	best := 0
	bestDistance := 0.0
	for u := range units {
		dx := plane.X(units[u]) - plane.X(sample)
		dy := plane.Y(units[u]) - plane.Y(sample)
		distance := dx*dx + dy*dy // squared: the order is the same and no square root is needed
		if u == 0 || distance < bestDistance {
			best = u
			bestDistance = distance
		}
	}
	return best
}

func chain(plane *algoviz.Plane, units []int) [][2]float64 {
	var positions [][2]float64
	for _, unit := range units {
		positions = append(positions, [2]float64{plane.X(unit), plane.Y(unit)})
	}
	return positions
}

// train presents steps random samples. Rate and neighbourhood width go from their first value to their second.
func train(plane *algoviz.Plane, t *algoviz.Tracer, units, samples []int, steps int,
	rate, width [2]float64, prng *algoviz.Prng) {
	reach := -1
	for step := 0; step < steps; step++ {
		progress := float64(step) / float64(steps)
		learningRate := rate[0] + (rate[1]-rate[0])*progress
		sigma := width[0] + (width[1]-width[0])*progress
		// Units more than two widths along the chain from the winner are left alone.
		limit := 0
		for float64((limit+1)*(limit+1)) <= 4.0*sigma*sigma && limit+1 < len(units) {
			limit++
		}
		if limit != reach {
			reach = limit
			t.Set("neighbourhood", reach)
		}

		sample := samples[prng.NextInt(len(samples))]
		best := winner(plane, units, sample)
		plane.Pair(sample, units[best])
		for u := max(0, best-reach); u < min(len(units), best+reach+1); u++ {
			d := u - best
			pull := learningRate * fmath.Exp(float64(-(d*d))/(2.0*sigma*sigma))
			x := plane.X(units[u])
			y := plane.Y(units[u])
			plane.Move(units[u], x+pull*(plane.X(sample)-x), y+pull*(plane.Y(sample)-y))
		}
		plane.Path("chain", chain(plane, units), false, nil)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var samples []int
	for _, sample := range input.Get("samples").Items() {
		samples = append(samples, plane.Add(sample.At(0).Float(), sample.At(1).Float()))
	}
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))

	// The units start in a small random cluster in the middle of the plane.
	centreX := (plane.XMin() + plane.XMax()) / 2.0
	centreY := (plane.YMin() + plane.YMax()) / 2.0
	spread := (plane.XMax() - plane.XMin()) / 10.0
	var units []int
	count := input.Get("units").Int()
	for u := 0; u < count; u++ {
		x := centreX + (prng.NextDouble()-0.5)*spread
		y := centreY + (prng.NextDouble()-0.5)*spread
		unit := plane.AddPoint(x, y, strconv.Itoa(u+1), "diamond")
		plane.Group(unit, 0)
		units = append(units, unit)
	}
	plane.Path("chain", chain(plane, units), false, nil)
	rate := [2]float64{input.Get("rate").At(0).Float(), input.Get("rate").At(1).Float()}
	width := [2]float64{input.Get("width").At(0).Float(), input.Get("width").At(1).Float()}
	train(plane, t, units, samples, input.Get("steps").Int(), rate, width, prng)
}
