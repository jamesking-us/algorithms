// Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start.
package coordinatedescent

import (
	"strconv"

	"algoviz"
)

// bowl: f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from the bowl's lowest point (cx, cy). The
// cross term c tilts the bowl away from the axes; 4ab > c² keeps it a bowl.
type bowl struct {
	cx, cy, a, b, c float64
}

// value is the function to minimise. Lower is better.
func value(bw bowl, x, y float64) float64 {
	dx := x - bw.cx
	dy := y - bw.cy
	return bw.a*dx*dx + bw.b*dy*dy + bw.c*dx*dy
}

// gradient is the slope along x and along y.
func gradient(bw bowl, x, y float64) (float64, float64) {
	dx := x - bw.cx
	dy := y - bw.cy
	return 2.0*bw.a*dx + bw.c*dy, 2.0*bw.b*dy + bw.c*dx
}

// bestX is the lowest point of the bowl along the horizontal line through y: where the slope along x is zero.
func bestX(bw bowl, y float64) float64 {
	return bw.cx - bw.c*(y-bw.cy)/(2.0*bw.a)
}

// bestY is the lowest point along the vertical line through x.
func bestY(bw bowl, x float64) float64 {
	return bw.cy - bw.c*(x-bw.cx)/(2.0*bw.b)
}

// race takes one step of each method in turn until both have settled or the steps run out.
func race(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, bw bowl, start [2]float64, rate,
	tolerance float64, maxSteps int) {
	cdX := start[0]
	cdY := start[1]
	gdX := start[0]
	gdY := start[1]
	coordinate := plane.AddPoint(cdX, cdY, "coordinate", "dot")
	plane.Path("coordinate trail", [][2]float64{{cdX, cdY}}, false, "tree")
	gradientWalker := plane.AddPoint(gdX, gdY, "gradient", "dot")
	plane.Path("gradient trail", [][2]float64{{gdX, gdY}}, false, "active")
	chart.Add("coordinate", 0, value(bw, cdX, cdY))
	chart.Add("gradient", 0, value(bw, gdX, gdY))
	cdRunning := true
	gdRunning := true
	limit := tolerance * tolerance // compare squared slopes, so no square root is needed

	for step := 1; step <= maxSteps; step++ {
		if !cdRunning && !gdRunning {
			break
		}
		t.Set("step", step)
		if cdRunning {
			gx, gy := gradient(bw, cdX, cdY)
			if gx*gx+gy*gy < limit {
				cdRunning = false
				plane.Mark(coordinate, "done")
				plane.Path("line", nil, false, nil)
				t.Set("coordinate settled after", step-1)
			} else {
				// Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
				if step%2 == 1 {
					plane.Path("line", [][2]float64{{plane.XMin(), cdY}, {plane.XMax(), cdY}}, false, "frontier")
					cdX = bestX(bw, cdY)
				} else {
					plane.Path("line", [][2]float64{{cdX, plane.YMin()}, {cdX, plane.YMax()}}, false, "frontier")
					cdY = bestY(bw, cdX)
				}
				plane.Move(coordinate, cdX, cdY)
				plane.Extend("coordinate trail", cdX, cdY)
				chart.Add("coordinate", float64(step), value(bw, cdX, cdY))
			}
		}
		if gdRunning {
			gx, gy := gradient(bw, gdX, gdY)
			if gx*gx+gy*gy < limit {
				gdRunning = false
				plane.Mark(gradientWalker, "done")
				t.Set("gradient settled after", step-1)
			} else {
				// Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
				gdX = min(max(gdX-rate*gx, plane.XMin()), plane.XMax())
				gdY = min(max(gdY-rate*gy, plane.YMin()), plane.YMax())
				plane.Move(gradientWalker, gdX, gdY)
				plane.Extend("gradient trail", gdX, gdY)
				chart.Add("gradient", float64(step), value(bw, gdX, gdY))
			}
		}
	}

	if cdRunning || gdRunning {
		t.Note("Reached the steps limit, " + strconv.Itoa(maxSteps))
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shape := input.Get("bowl")
	bw := bowl{shape.At(0).Float(), shape.At(1).Float(), shape.At(2).Float(), shape.At(3).Float(), shape.At(4).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return value(bw, x, y) }, false)
	t.Legend("frontier", "Line being searched")
	t.Legend("tree", "Coordinate descent")
	t.Legend("active", "Gradient descent")
	t.Note("Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both")
	chart := t.Plot("value", []string{"coordinate", "gradient"}, "step", "value")
	start := [2]float64{input.Get("start").At(0).Float(), input.Get("start").At(1).Float()}
	race(plane, chart, t, bw, start, input.Get("rate").Float(), input.Get("tolerance").Float(), input.Get("max_steps").Int())
}
