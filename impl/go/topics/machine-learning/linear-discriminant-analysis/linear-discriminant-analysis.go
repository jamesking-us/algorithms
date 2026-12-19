// Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.
//
// Fisher's idea: project the points onto a line so that the two class means land far apart while each class
// stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
// adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
// the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
// for comparison: it follows the spread of all the points, which need not separate them at all.
package lineardiscriminantanalysis

import (
	"math"

	"algoviz"
)

var names = []string{"A", "B"}

// scatter is the symmetric scatter matrix [[xx, xy], [xy, yy]], as its three different entries.
type scatter struct {
	xx, xy, yy float64
}

// classMean is the mean of the points of class k, as {x, y}.
func classMean(plane *algoviz.Plane, points, labels []int, k int) [2]float64 {
	sumX := 0.0
	sumY := 0.0
	count := 0
	for i := range points {
		if labels[i] == k {
			sumX += plane.X(points[i])
			sumY += plane.Y(points[i])
			count++
		}
	}
	return [2]float64{sumX / float64(count), sumY / float64(count)}
}

// withinScatter is S_w: for every point, the outer product of its offset from its own class mean, summed.
func withinScatter(plane *algoviz.Plane, table *algoviz.Grid, points, labels []int, means [2][2]float64) scatter {
	xx := 0.0
	xy := 0.0
	yy := 0.0
	for i := range points {
		mean := means[labels[i]]
		dx := plane.X(points[i]) - mean[0]
		dy := plane.Y(points[i]) - mean[1]
		xx += dx * dx
		xy += dx * dy
		yy += dy * dy
	}
	table.SetReal(0, 0, xx)
	table.SetReal(0, 1, xy)
	table.SetReal(1, 0, xy)
	table.SetReal(1, 1, yy)
	return scatter{xx, xy, yy}
}

// fisherDirection is w = S_w^-1 d for the difference d of the means, scaled to length 1. The inverse
// of [[a, b], [b, c]] is [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every class
// lies on a line), the difference of the means itself is used.
func fisherDirection(s scatter, dx, dy float64) [2]float64 {
	det := s.xx*s.yy - s.xy*s.xy
	wx := dx
	wy := dy
	if det > 0.0 {
		wx = (s.yy*dx - s.xy*dy) / det
		wy = (s.xx*dy - s.xy*dx) / det
	}
	length := math.Sqrt(wx*wx + wy*wy)
	if length == 0.0 {
		return [2]float64{1.0, 0.0}
	}
	return [2]float64{wx / length, wy / length}
}

// principalDirection is the direction of greatest spread of all the points together, ignoring the
// classes. For the covariance [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2)
// with m = (a + c) / 2, and (b, lambda - a) or (lambda - c, b) points along it.
func principalDirection(plane *algoviz.Plane, points []int) [2]float64 {
	sumX := 0.0
	sumY := 0.0
	for _, p := range points {
		sumX += plane.X(p)
		sumY += plane.Y(p)
	}
	meanX := sumX / float64(len(points))
	meanY := sumY / float64(len(points))
	a := 0.0
	b := 0.0
	c := 0.0
	for _, p := range points {
		dx := plane.X(p) - meanX
		dy := plane.Y(p) - meanY
		a += dx * dx
		b += dx * dy
		c += dy * dy
	}
	half := (a - c) / 2.0
	largest := (a+c)/2.0 + math.Sqrt(half*half+b*b)
	vx := b
	vy := largest - a
	if a >= c {
		vx = largest - c
		vy = b
	}
	length := math.Sqrt(vx*vx + vy*vy)
	if length == 0.0 {
		return [2]float64{1.0, 0.0}
	}
	return [2]float64{vx / length, vy / length}
}

// lineAlong gives two ends of the line through (cx, cy) along (vx, vy), far enough apart to cross the whole plane.
func lineAlong(plane *algoviz.Plane, cx, cy, vx, vy float64) [][2]float64 {
	reach := (plane.XMax() - plane.XMin()) + (plane.YMax() - plane.YMin())
	return [][2]float64{{cx - reach*vx, cy - reach*vy}, {cx + reach*vx, cy + reach*vy}}
}

// misclassified puts each point in class B when its projection lies past the midpoint of the
// projected means. Returns the points that land in the wrong class.
func misclassified(plane *algoviz.Plane, points, labels []int, means [2][2]float64, vx, vy float64) []int {
	threshold := ((means[0][0]+means[1][0])/2.0)*vx + ((means[0][1]+means[1][1])/2.0)*vy
	bHigh := (means[1][0]-means[0][0])*vx+(means[1][1]-means[0][1])*vy >= 0.0 // which side is B?
	var wrong []int
	for i := range points {
		along := plane.X(points[i])*vx + plane.Y(points[i])*vy
		guess := 0
		if (along > threshold) == bHigh {
			guess = 1
		}
		if guess != labels[i] {
			wrong = append(wrong, points[i])
		}
	}
	return wrong
}

// project moves every point to the nearest point of the line through (cx, cy) along v: one number instead of two.
func project(plane *algoviz.Plane, points []int, cx, cy, vx, vy float64) {
	for _, p := range points {
		along := (plane.X(p)-cx)*vx + (plane.Y(p)-cy)*vy
		plane.Move(p, cx+along*vx, cy+along*vy)
	}
}

// lda finds the discriminant direction and its decision boundary, compares it with PCA's, and projects onto it.
func lda(plane *algoviz.Plane, table *algoviz.Grid, t *algoviz.Tracer, points, labels []int) [2]float64 {
	means := [2][2]float64{classMean(plane, points, labels, 0), classMean(plane, points, labels, 1)}
	for k := 0; k < 2; k++ {
		centre := plane.AddPoint(means[k][0], means[k][1], "mean "+names[k], "diamond")
		plane.Group(centre, k)
	}
	s := withinScatter(plane, table, points, labels, means)

	w := fisherDirection(s, means[1][0]-means[0][0], means[1][1]-means[0][1])
	midX := (means[0][0] + means[1][0]) / 2.0
	midY := (means[0][1] + means[1][1]) / 2.0
	plane.Path("LDA direction", lineAlong(plane, midX, midY, w[0], w[1]), false, "path")
	t.Set("threshold", midX*w[0]+midY*w[1])
	// The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
	plane.Path("boundary", lineAlong(plane, midX, midY, -w[1], w[0]), false, "done")
	wrong := misclassified(plane, points, labels, means, w[0], w[1])
	if len(wrong) > 0 {
		plane.MarkAll(wrong, "rejected")
	}
	t.Set("errors along LDA", len(wrong))

	p := principalDirection(plane, points)
	plane.Path("PCA direction", lineAlong(plane, midX, midY, p[0], p[1]), false, "visited")
	t.Set("errors along PCA", len(misclassified(plane, points, labels, means, p[0], p[1])))

	project(plane, points, midX, midY, w[0], w[1])
	return w
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "LDA direction")
	t.Legend("done", "Boundary")
	t.Legend("visited", "PCA direction")
	t.Legend("rejected", "Misclassified")
	plane := t.Plane("data", input.Get("plane"))
	var points []int
	var labels []int
	for k := 0; k < 2; k++ {
		for _, item := range input.Get("classes").At(k).Items() {
			p := plane.Add(item.At(0).Float(), item.At(1).Float())
			plane.Group(p, k)
			points = append(points, p)
			labels = append(labels, k)
		}
	}
	table := t.Table("within-class scatter", []string{"x", "y"}, []string{"x", "y"})
	lda(plane, table, t, points, labels)
}
