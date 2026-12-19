// Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
// the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.
//
// Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
// after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
// than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.
package poweriteration

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// powerIteration returns the dominant eigenvalue of the 2×2 matrix, or false if the vector has not settled after maxSteps.
// The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
// negative eigenvalue does at every step).
func powerIteration(matrix *algoviz.Grid, vx, vy, tolerance float64, maxSteps int, plane *algoviz.Plane,
	chart *algoviz.Plot, t *algoviz.Tracer) (float64, bool) {
	a := matrix.GetReal(0, 0)
	b := matrix.GetReal(0, 1)
	c := matrix.GetReal(1, 0)
	d := matrix.GetReal(1, 1)
	length := math.Sqrt(vx*vx + vy*vy)
	vx /= length
	vy /= length
	point := plane.AddPoint(vx, vy, "v0", "dot")
	plane.Path("vector v", [][2]float64{{0.0, 0.0}, {vx, vy}}, false, "active")
	for step := 1; step <= maxSteps; step++ {
		wx := a*vx + b*vy
		wy := c*vx + d*vy
		plane.Path("image A v", [][2]float64{{0.0, 0.0}, {wx, wy}}, false, "frontier")
		rayleigh := vx*wx + vy*wy // v · Av, with v of length 1
		chart.Add("Rayleigh quotient", float64(step), rayleigh)
		t.Set("Rayleigh quotient", rayleigh)
		length = math.Sqrt(wx*wx + wy*wy)
		if length == 0.0 {
			t.Note("A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale")
			return 0, false
		}
		wx /= length
		wy /= length
		// How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
		minus := (wx-vx)*(wx-vx) + (wy-vy)*(wy-vy)
		plus := (wx+vx)*(wx+vx) + (wy+vy)*(wy+vy)
		turned := math.Min(minus, plus)
		vx = wx
		vy = wy
		plane.Mark(point, "visited")
		point = plane.AddPoint(vx, vy, "v"+strconv.Itoa(step), "dot")
		plane.Path("vector v", [][2]float64{{0.0, 0.0}, {vx, vy}}, false, "active")
		if turned <= tolerance*tolerance {
			plane.Path("image A v", nil, false, nil)
			plane.Mark(point, "path")
			return rayleigh, true
		}
	}
	t.Note("After " + strconv.Itoa(maxSteps) + " steps v is still turning: no single direction has taken over")
	return 0, false
}

// unitCircle is points around the circle of radius 1, where every rescaled vector ends.
func unitCircle(segments int) [][2]float64 {
	var circle [][2]float64
	for k := 0; k < segments; k++ {
		angle := 2.0 * fmath.Pi * float64(k) / float64(segments)
		circle = append(circle, [2]float64{fmath.Cos(angle), fmath.Sin(angle)})
	}
	return circle
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Vector v")
	t.Legend("frontier", "Image A v")
	plane := t.Plane("vectors", input.Get("plane"))
	plane.Path("unit circle", unitCircle(48), true, nil)
	var rows []string
	for _, row := range input.Get("matrix").Items() {
		rows = append(rows, "["+number(row.At(0).Float())+", "+number(row.At(1).Float())+"]")
	}
	matrix := t.Grid("A", algoviz.MustParseJSON("{\"values\": ["+strings.Join(rows, ", ")+
		"], \"row_labels\": [\"1\", \"2\"], \"col_labels\": [\"1\", \"2\"]}"))
	chart := t.Plot("estimates", []string{"Rayleigh quotient", "dominant eigenvalue"}, "step", "estimate")
	maxSteps := input.Get("max_steps").Int()
	if input.Has("eigenvalue") { // the answer, when known, drawn as a level line to compare against
		chart.Add("dominant eigenvalue", 1, input.Get("eigenvalue").Float())
		chart.Add("dominant eigenvalue", float64(maxSteps), input.Get("eigenvalue").Float())
	}
	start := input.Get("start")
	powerIteration(matrix, start.At(0).Float(), start.At(1).Float(), input.Get("tolerance").Float(),
		maxSteps, plane, chart, t)
}
