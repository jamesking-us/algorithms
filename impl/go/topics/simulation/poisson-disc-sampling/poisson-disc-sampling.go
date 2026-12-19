// Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.
//
// An active list holds the points that may still have room around them. Repeatedly pick one at random and throw
// up to k candidates into the ring between r and 2r around it. A candidate is kept if no point lies within r of
// it; then it becomes active too. If all k candidates fail, the point is retired. A background grid of cells of
// side r / sqrt(2) holds at most one point per cell, so checking a candidate means looking at the 5 by 5 cells
// around it, not at every point.
package poissondiscsampling

import (
	"strings"

	"algoviz"
	"algoviz/fmath"
)

var tau = 6.283185307179586
var sqrt2 = 1.4142135623730951

// ring returns twenty-four points round a circle.
func ring(x, y, radius float64) [][2]float64 {
	var points [][2]float64
	for k := 0; k < 24; k++ {
		points = append(points, [2]float64{x + radius*fmath.Cos(tau*float64(k)/24), y + radius*fmath.Sin(tau*float64(k)/24)})
	}
	return points
}

type sampler struct {
	plane      *algoviz.Plane
	background *algoviz.Grid
	radius     float64
	cell       float64
	owner      [][]int // owner[j][i]: the point in a cell
}

func newSampler(plane *algoviz.Plane, background *algoviz.Grid, radius, cell float64) *sampler {
	s := &sampler{plane: plane, background: background, radius: radius, cell: cell}
	s.owner = make([][]int, background.Rows())
	for j := range s.owner {
		s.owner[j] = make([]int, background.Cols())
		for i := range s.owner[j] {
			s.owner[j][i] = -1
		}
	}
	return s
}

// cellOf is the background cell (column i, row j counted from the bottom) that holds the position.
func (s *sampler) cellOf(x, y float64) (int, int) {
	return int((x - s.plane.XMin()) / s.cell), int((y - s.plane.YMin()) / s.cell)
}

// conflict returns a point closer than r to (x, y), or -1. Only the 5 by 5 cells around its cell can hold one.
func (s *sampler) conflict(x, y float64) int {
	i, j := s.cellOf(x, y)
	for jj := max(j-2, 0); jj < min(j+3, len(s.owner)); jj++ {
		for ii := max(i-2, 0); ii < min(i+3, len(s.owner[0])); ii++ {
			q := s.owner[jj][ii]
			if q >= 0 {
				dx := s.plane.X(q) - x
				dy := s.plane.Y(q) - y
				if dx*dx+dy*dy < s.radius*s.radius {
					return q
				}
			}
		}
	}
	return -1
}

// keep adds a point, records it in its background cell and makes it active.
func (s *sampler) keep(x, y float64) int {
	p := s.plane.Add(x, y)
	i, j := s.cellOf(x, y)
	s.owner[j][i] = p
	s.background.Set(s.background.Rows()-1-j, i, p) // the grid's top row is the top of the plane
	s.plane.Mark(p, "frontier")
	return p
}

// poissonDisc is Bridson's algorithm. Returns the points, in the order they were kept.
func poissonDisc(plane *algoviz.Plane, background *algoviz.Grid, t *algoviz.Tracer, radius float64, tries int,
	prng *algoviz.Prng) []int {
	s := newSampler(plane, background, radius, radius/sqrt2)
	width := plane.XMax() - plane.XMin()
	height := plane.YMax() - plane.YMin()
	x := plane.XMin() + prng.NextDouble()*width
	y := plane.YMin() + prng.NextDouble()*height
	points := []int{s.keep(x, y)}
	active := []int{points[0]}
	t.Set("active", len(active))
	for len(active) > 0 {
		k := prng.NextInt(len(active))
		p := active[k]
		plane.Mark(p, "active")
		plane.Path("inner", ring(plane.X(p), plane.Y(p), radius), true, "active")
		plane.Path("outer", ring(plane.X(p), plane.Y(p), 2.0*radius), true, "active")
		found := false
		var thrown []int // candidates that failed, removed together at the end of the round
		for attempt := 0; attempt < tries; attempt++ {
			angle := tau * prng.NextDouble()
			distance := radius * (1.0 + prng.NextDouble())
			x = plane.X(p) + distance*fmath.Cos(angle)
			y = plane.Y(p) + distance*fmath.Sin(angle)
			if plane.XMin() > x || x >= plane.XMax() || plane.YMin() > y || y >= plane.YMax() {
				continue // outside the plane: a wasted try
			}
			q := s.conflict(x, y)
			if q < 0 {
				points = append(points, s.keep(x, y))
				active = append(active, points[len(points)-1])
				found = true
				break
			}
			candidate := plane.Add(x, y)
			plane.Pair(candidate, q) // too close to q
			thrown = append(thrown, candidate)
		}
		if len(thrown) > 0 {
			plane.RemoveAll(thrown)
		}
		if found {
			plane.Mark(p, "frontier")
		} else {
			active[k] = active[len(active)-1] // no room around p: retire it
			active = active[:len(active)-1]
			plane.Mark(p, "done")
		}
		t.Set("active", len(active))
		t.Set("points", len(points))
	}
	plane.Path("inner", nil, false, nil)
	plane.Path("outer", nil, false, nil)
	return points
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Active")
	t.Legend("active", "Throwing around this point")
	t.Legend("done", "Retired: no room left")
	plane := t.Plane("plane", input.Get("plane"))
	radius := input.Get("radius").Float()
	tries := input.Get("tries").Int()
	cell := radius / sqrt2
	cols := int((plane.XMax()-plane.XMin())/cell) + 1
	rows := int((plane.YMax()-plane.YMin())/cell) + 1
	row := "\"" + strings.Repeat(".", cols) + "\""
	lines := make([]string, rows)
	for r := range lines {
		lines[r] = row
	}
	background := t.Grid("background", algoviz.MustParseJSON("{\"cells\": ["+strings.Join(lines, ", ")+"]}"))
	t.Set("r", radius)
	t.Set("k", tries)
	poissonDisc(plane, background, t, radius, tries, algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
