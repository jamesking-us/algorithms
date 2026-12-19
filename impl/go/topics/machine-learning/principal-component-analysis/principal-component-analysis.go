// Principal component analysis: find the direction along which the data varies most, and measure every point along it.
package principalcomponentanalysis

import (
	"math"

	"algoviz"
)

// covarianceMatrix is the covariance matrix [[xx, xy], [xy, yy]], as its three different entries.
type covarianceMatrix struct {
	xx, xy, yy float64
}

// centre moves the data so that its mean sits at the origin: PCA is about spread, not position.
func centre(plane *algoviz.Plane, points []int) {
	sumX := 0.0
	sumY := 0.0
	for _, p := range points {
		sumX += plane.X(p)
		sumY += plane.Y(p)
	}
	meanX := sumX / float64(len(points))
	meanY := sumY / float64(len(points))
	mean := plane.AddPoint(meanX, meanY, "mean", "diamond")
	for _, p := range points {
		plane.Move(p, plane.X(p)-meanX, plane.Y(p)-meanY)
	}
	plane.Move(mean, 0.0, 0.0)
}

// covariance returns the covariance matrix of centred data.
func covariance(plane *algoviz.Plane, points []int) covarianceMatrix {
	xx := 0.0
	xy := 0.0
	yy := 0.0
	for _, p := range points {
		xx += plane.X(p) * plane.X(p)
		xy += plane.X(p) * plane.Y(p)
		yy += plane.Y(p) * plane.Y(p)
	}
	divisor := float64(max(len(points)-1, 1))
	return covarianceMatrix{xx / divisor, xy / divisor, yy / divisor}
}

// varianceAlong is the variance of the data measured along the unit vector v: v · (C v).
func varianceAlong(c covarianceMatrix, vx, vy float64) float64 {
	return vx*(c.xx*vx+c.xy*vy) + vy*(c.xy*vx+c.yy*vy)
}

// lineThroughOrigin returns two ends of the line through the origin along (vx, vy), far enough
// apart to cross the whole plane.
func lineThroughOrigin(plane *algoviz.Plane, vx, vy float64) [][2]float64 {
	reach := (plane.XMax() - plane.XMin()) + (plane.YMax() - plane.YMin())
	return [][2]float64{{-reach * vx, -reach * vy}, {reach * vx, reach * vy}}
}

// firstComponent is power iteration: multiply a vector by the matrix and rescale it to length 1,
// until it stops turning.
//
// Each multiplication stretches the vector most along the direction of greatest variance, so
// that direction takes over. Returns the unit vector it settles on.
func firstComponent(plane *algoviz.Plane, t *algoviz.Tracer, c covarianceMatrix, startX, startY float64,
	maxIterations int, tolerance float64) (float64, float64) {
	length := math.Sqrt(startX*startX + startY*startY)
	vx := startX / length
	vy := startY / length
	plane.Path("direction", lineThroughOrigin(plane, vx, vy), false, nil)
	t.Set("variance along it", varianceAlong(c, vx, vy))
	for iteration := 1; iteration <= maxIterations; iteration++ {
		wx := c.xx*vx + c.xy*vy
		wy := c.xy*vx + c.yy*vy
		length = math.Sqrt(wx*wx + wy*wy)
		if length == 0.0 {
			break // no variance in this direction at all: nothing to follow
		}
		wx /= length
		wy /= length
		turned := (wx-vx)*(wx-vx) + (wy-vy)*(wy-vy)
		vx = wx
		vy = wy
		t.Set("iteration", iteration)
		plane.Path("direction", lineThroughOrigin(plane, vx, vy), false, nil)
		t.Set("variance along it", varianceAlong(c, vx, vy))
		if turned < tolerance*tolerance {
			break
		}
	}
	return vx, vy
}

// project replaces each point by the nearest point of the line: one coordinate along v instead of two.
func project(plane *algoviz.Plane, points []int, vx, vy float64) []float64 {
	var scores []float64
	for _, p := range points {
		along := plane.X(p)*vx + plane.Y(p)*vy
		plane.Move(p, along*vx, along*vy)
		scores = append(scores, along)
	}
	return scores
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points []int
	for _, item := range input.Get("points").Items() {
		points = append(points, plane.Add(item.At(0).Float(), item.At(1).Float()))
	}
	centre(plane, points)
	c := covariance(plane, points)
	t.Set("variance of x", c.xx)
	t.Set("variance of y", c.yy)
	t.Set("covariance", c.xy)
	start := input.Get("start")
	vx, vy := firstComponent(plane, t, c, start.At(0).Float(), start.At(1).Float(), input.Get("max_iterations").Int(),
		input.Get("tolerance").Float())
	project(plane, points, vx, vy)
	if c.xx+c.yy > 0.0 {
		t.Set("share of variance kept", varianceAlong(c, vx, vy)/(c.xx+c.yy))
	}
}
