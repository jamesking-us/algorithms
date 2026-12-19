// Boids: a flock from three local rules, each boid steering by the neighbours it can see.
//
// Separation: move away from neighbours that are too close. Alignment: match the neighbours'
// average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
// its new velocity from the flock as it was, then all of them move at once. The box wraps around:
// a boid that leaves on one side comes back on the other.
package boids

import (
	"math"

	"algoviz"
	"algoviz/fmath"
)

var tau = 6.283185307179586

// wrapped is the shorter way across a box that wraps around: a difference between -size/2 and size/2.
func wrapped(d, size float64) float64 {
	if d > size/2.0 {
		return d - size
	}
	if d < -size/2.0 {
		return d + size
	}
	return d
}

// inside brings a coordinate that has left the box back in on the other side.
func inside(p, low, high float64) float64 {
	if p >= high {
		return p - (high - low)
	}
	if p < low {
		return p + (high - low)
	}
	return p
}

type weights struct {
	separation, alignment, cohesion float64
}

type flock struct {
	x, y, vx, vy  []float64
	points        []int
	speed         float64
	width, height float64
}

// newFlock places count boids at random places, flying in random directions.
func newFlock(plane *algoviz.Plane, count int, speed float64, prng *algoviz.Prng) *flock {
	f := &flock{speed: speed}
	f.width = plane.XMax() - plane.XMin()
	f.height = plane.YMax() - plane.YMin()
	for k := 0; k < count; k++ {
		px := plane.XMin() + prng.NextDouble()*f.width
		py := plane.YMin() + prng.NextDouble()*f.height
		pvx := (2.0*prng.NextDouble() - 1.0) * speed
		pvy := (2.0*prng.NextDouble() - 1.0) * speed
		f.x = append(f.x, px)
		f.y = append(f.y, py)
		f.vx = append(f.vx, pvx)
		f.vy = append(f.vy, pvy)
		f.points = append(f.points, plane.Add(px, py))
	}
	return f
}

func (f *flock) size() int {
	return len(f.x)
}

// steer returns the new velocity of boid i, from the boids within sight, and those neighbours.
func (f *flock) steer(i int, sight, personal float64, w weights) (float64, float64, []int) {
	var neighbours []int
	awayX, awayY := 0.0, 0.0       // pushes away from boids closer than `personal`
	towardX, towardY := 0.0, 0.0   // the sum of the offsets to the neighbours
	headingX, headingY := 0.0, 0.0 // the sum of the neighbours' velocities
	for j := 0; j < f.size(); j++ {
		if j == i {
			continue
		}
		dx := wrapped(f.x[j]-f.x[i], f.width)
		dy := wrapped(f.y[j]-f.y[i], f.height)
		d2 := dx*dx + dy*dy // squared distances: no square root needed to compare them
		if d2 < sight*sight {
			neighbours = append(neighbours, j)
			towardX += dx
			towardY += dy
			headingX += f.vx[j]
			headingY += f.vy[j]
			if d2 < personal*personal {
				awayX -= dx
				awayY -= dy
			}
		}
	}
	newVx := f.vx[i] + w.separation*awayX
	newVy := f.vy[i] + w.separation*awayY
	if len(neighbours) > 0 {
		count := float64(len(neighbours))
		newVx += w.alignment*(headingX/count-f.vx[i]) + w.cohesion*(towardX/count)
		newVy += w.alignment*(headingY/count-f.vy[i]) + w.cohesion*(towardY/count)
	}
	return newVx, newVy, neighbours
}

// cruise keeps the direction, at cruising speed: boids turn, but neither stop nor race.
func (f *flock) cruise(newVx, newVy float64) (float64, float64) {
	speed2 := newVx*newVx + newVy*newVy
	if speed2 == 0.0 {
		return newVx, newVy
	}
	scale := f.speed / math.Sqrt(speed2)
	return newVx * scale, newVy * scale
}

// order is how well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1.
func (f *flock) order() float64 {
	sumX, sumY, total := 0.0, 0.0, 0.0
	for i := 0; i < f.size(); i++ {
		sumX += f.vx[i]
		sumY += f.vy[i]
		total += math.Sqrt(f.vx[i]*f.vx[i] + f.vy[i]*f.vy[i])
	}
	if total > 0.0 {
		return math.Sqrt(sumX*sumX+sumY*sumY) / total
	}
	return 0.0
}

// predator is a hunter that flies straight across the box. Boids within fear of it flee.
type predator struct {
	x, y, vx, vy, fear, flee float64
}

func newPredator(spec algoviz.JSON) *predator {
	return &predator{
		x:    spec.Get("at").At(0).Float(),
		y:    spec.Get("at").At(1).Float(),
		vx:   spec.Get("velocity").At(0).Float(),
		vy:   spec.Get("velocity").At(1).Float(),
		fear: spec.Get("fear").Float(),
		flee: spec.Get("flee").Float(),
	}
}

// sightCircle returns sixteen points round a circle, to show how far a boid can see.
func sightCircle(x, y, radius float64) [][2]float64 {
	var out [][2]float64
	for k := 0; k < 16; k++ {
		out = append(out, [2]float64{x + radius*fmath.Cos(tau*float64(k)/16), y + radius*fmath.Sin(tau*float64(k)/16)})
	}
	return out
}

// boids runs the flock for frames frames. Boid 0 is highlighted, with the neighbours it can see.
func boids(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, f *flock, frames int, sight, personal float64,
	w weights, hunt *predator) {
	plane.Mark(f.points[0], "active")
	var seen []int
	hunter := -1
	if hunt != nil {
		hunter = plane.AddPoint(hunt.x, hunt.y, "predator", "diamond")
	}
	plane.Path("sight", sightCircle(f.x[0], f.y[0], sight), true, "active")
	chart.Add("order", 0, f.order())
	for frame := 1; frame <= frames; frame++ {
		t.Set("frame", frame)
		var newVx, newVy []float64
		for i := 0; i < f.size(); i++ {
			vx, vy, neighbours := f.steer(i, sight, personal, w)
			if hunt != nil {
				dx := wrapped(hunt.x-f.x[i], f.width)
				dy := wrapped(hunt.y-f.y[i], f.height)
				if dx*dx+dy*dy < hunt.fear*hunt.fear {
					vx -= hunt.flee * dx // flee: steer straight away from the predator
					vy -= hunt.flee * dy
				}
			}
			cx, cy := f.cruise(vx, vy)
			newVx = append(newVx, cx)
			newVy = append(newVy, cy)
			if i == 0 && (len(seen) > 0 || len(neighbours) > 0) {
				plane.MarkAll(seen, "idle")
				seen = []int{}
				for _, j := range neighbours {
					seen = append(seen, f.points[j])
				}
				plane.MarkAll(seen, "frontier")
			}
		}
		// Every boid has decided; now they all move.
		for i := 0; i < f.size(); i++ {
			f.vx[i] = newVx[i]
			f.vy[i] = newVy[i]
			f.x[i] = inside(f.x[i]+f.vx[i], plane.XMin(), plane.XMax())
			f.y[i] = inside(f.y[i]+f.vy[i], plane.YMin(), plane.YMax())
			plane.Move(f.points[i], f.x[i], f.y[i])
		}
		plane.Path("sight", sightCircle(f.x[0], f.y[0], sight), true, "active")
		if hunt != nil {
			hunt.x = inside(hunt.x+hunt.vx, plane.XMin(), plane.XMax())
			hunt.y = inside(hunt.y+hunt.vy, plane.YMin(), plane.YMax())
			plane.Move(hunter, hunt.x, hunt.y)
		}
		chart.Add("order", float64(frame), f.order())
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("box", input.Get("plane"))
	chart := t.Plot("alignment", []string{"order"}, "frame", "order, 0 to 1")
	f := newFlock(plane, input.Get("boids").Int(), input.Get("speed").Float(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())))
	w := weights{input.Get("separation").Float(), input.Get("alignment").Float(), input.Get("cohesion").Float()}
	var hunt *predator
	if input.Has("predator") {
		hunt = newPredator(input.Get("predator"))
	}
	boids(plane, chart, t, f, input.Get("frames").Int(), input.Get("sight").Float(),
		input.Get("personal").Float(), w, hunt)
}
