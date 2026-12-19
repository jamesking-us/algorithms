// RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
// point, finding the tree node nearest to it and taking one short step from that node towards the point.
// A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
// back through the parents.
package rrtmotionplanning

import (
	"slices"
	"strconv"

	"algoviz"
)

// rrt is the tree being grown: every node is a point with a parent, and the start is node 0.
type rrt struct {
	plane      *algoviz.Plane
	obstacles  [][]float64 // each x_min, y_min, x_max, y_max
	goal       []float64
	step       float64
	goalRadius float64
	goalBias   float64
	prng       *algoviz.Prng
	t          *algoviz.Tracer
	x          []float64
	y          []float64
	parent     []int
	point      []int // the plane's number for each node
	samples    int
	blocked    int
	goalPoint  int
	probe      int        // the plane's number for the sample being shown, once there is one
	interval   [2]float64 // the part of a segment still inside, while it is being clipped
}

func newRrt(plane *algoviz.Plane, obstacles [][]float64, start, goal []float64, step, goalRadius, goalBias float64,
	prng *algoviz.Prng, t *algoviz.Tracer) *rrt {
	r := &rrt{plane: plane, obstacles: obstacles, goal: goal, step: step, goalRadius: goalRadius,
		goalBias: goalBias, prng: prng, t: t, probe: -1}
	r.x = append(r.x, start[0])
	r.y = append(r.y, start[1])
	r.parent = append(r.parent, -1)
	for k, box := range obstacles {
		plane.Path("obstacle "+strconv.Itoa(k+1), [][2]float64{{box[0], box[1]}, {box[2], box[1]},
			{box[2], box[3]}, {box[0], box[3]}}, true, "visited")
	}
	r.point = append(r.point, plane.AddPoint(start[0], start[1], "start", "dot"))
	plane.Mark(r.point[0], "pivot")
	r.goalPoint = plane.AddPoint(goal[0], goal[1], "goal", "dot")
	plane.Mark(r.goalPoint, "target")
	return r
}

// squareRoot is Newton's method, written out so that every language computes the same digits: start
// above the root and step down until the steps stop getting smaller.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	root := 1.0
	if x > 1.0 {
		root = x
	}
	for {
		closer := 0.5 * (root + x/root)
		if closer >= root {
			return root
		}
		root = closer
	}
}

// clip handles one pair of opposite sides: narrow the interval of s for which a + s (b - a) lies
// between them. False if the interval becomes empty.
func clip(start, delta, low, high float64, interval *[2]float64) bool {
	if delta == 0.0 {
		return !(start < low || start > high) // parallel to these sides: inside them or outside
	}
	first := (low - start) / delta
	second := (high - start) / delta
	if first > second {
		first, second = second, first
	}
	if first > interval[0] {
		interval[0] = first
	}
	if second < interval[1] {
		interval[1] = second
	}
	return interval[0] <= interval[1]
}

// crosses reports whether the segment from a to b touches a rectangle. The segment is a + s (b - a)
// for s from 0 to 1; each pair of opposite sides admits an interval of s, and the segment touches
// the rectangle exactly when the two intervals and [0, 1] have a point in common.
func (r *rrt) crosses(ax, ay, bx, by float64, box []float64) bool {
	r.interval[0] = 0.0
	r.interval[1] = 1.0
	if !clip(ax, bx-ax, box[0], box[2], &r.interval) {
		return false
	}
	return clip(ay, by-ay, box[1], box[3], &r.interval)
}

// onePlace rounds a length to one decimal place, for showing.
func onePlace(value float64) float64 {
	return float64(int(value*10.0+0.5)) / 10.0
}

// sample returns a random point of the plane, or, with probability goalBias, the goal itself.
func (r *rrt) sample() (float64, float64) {
	towardsGoal := r.prng.NextDouble() < r.goalBias
	if towardsGoal {
		return r.goal[0], r.goal[1]
	}
	u := r.prng.NextDouble()
	v := r.prng.NextDouble()
	p := r.plane
	return p.XMin() + u*(p.XMax()-p.XMin()), p.YMin() + v*(p.YMax()-p.YMin())
}

// nearest returns the node closest to a point, by comparing squared distances; the earliest of equals.
func (r *rrt) nearest(px, py float64) int {
	best := 0
	bestDistance := (r.x[0]-px)*(r.x[0]-px) + (r.y[0]-py)*(r.y[0]-py)
	for node := 1; node < len(r.x); node++ {
		distance := (r.x[node]-px)*(r.x[node]-px) + (r.y[node]-py)*(r.y[node]-py)
		if distance < bestDistance {
			best = node
			bestDistance = distance
		}
	}
	return best
}

// free reports whether the straight segment from a to b stays clear of every obstacle.
func (r *rrt) free(ax, ay, bx, by float64) bool {
	for _, box := range r.obstacles {
		if r.crosses(ax, ay, bx, by, box) {
			return false
		}
	}
	return true
}

// extend is one round: sample, find the nearest node, step towards the sample. Returns the new
// node, or -1 if the step was blocked.
func (r *rrt) extend(detailed bool) int {
	plane := r.plane
	r.samples++
	sx, sy := r.sample()
	near := r.nearest(sx, sy)
	if detailed {
		if r.probe == -1 {
			r.probe = plane.AddPoint(sx, sy, "sample", "diamond")
			plane.Mark(r.probe, "active")
		} else {
			plane.Move(r.probe, sx, sy)
		}
		plane.Pair(r.probe, r.point[near])
	}
	fromX := r.x[near]
	fromY := r.y[near]
	dx := sx - fromX
	dy := sy - fromY
	squared := dx*dx + dy*dy
	if squared == 0.0 {
		return -1 // the sample is a node already
	}
	nx := sx
	ny := sy
	if squared > r.step*r.step {
		scale := r.step / squareRoot(squared)
		nx = fromX + dx*scale
		ny = fromY + dy*scale
	}
	if !r.free(fromX, fromY, nx, ny) {
		r.blocked++
		if detailed {
			plane.Path("blocked", [][2]float64{{fromX, fromY}, {nx, ny}}, false, "frontier")
		}
		return -1
	}
	r.x = append(r.x, nx)
	r.y = append(r.y, ny)
	r.parent = append(r.parent, near)
	r.point = append(r.point, plane.Add(nx, ny))
	node := len(r.x) - 1
	plane.Path("edge "+strconv.Itoa(node), [][2]float64{{fromX, fromY}, {nx, ny}}, false, "tree")
	return node
}

func (r *rrt) reached(node int) bool {
	dx := r.x[node] - r.goal[0]
	dy := r.y[node] - r.goal[1]
	return dx*dx+dy*dy <= r.goalRadius*r.goalRadius
}

// grow extends the tree until a node is within reach of the goal. Returns that node, or -1 if the
// samples run out. The first `detail` rounds show the sample and the nearest node.
func (r *rrt) grow(maxSamples, detail int) int {
	for round := 0; round < maxSamples; round++ {
		detailed := r.samples < detail
		node := r.extend(detailed)
		if detailed {
			r.t.Set("samples", r.samples)
		}
		if node != -1 && r.reached(node) {
			return node
		}
		if detailed && r.samples == detail {
			r.hideSample()
			r.t.Note("Every round is the same. From here on only the nodes that are added are shown")
		}
	}
	return -1
}

// hideSample takes the sample and the last blocked step off the picture.
func (r *rrt) hideSample() {
	if r.probe != -1 {
		r.plane.Remove(r.probe)
		r.probe = -1
		if r.blocked > 0 {
			r.plane.Path("blocked", nil, false, nil)
		}
	}
}

// route returns the nodes from the start to a node, read back through the parents.
func (r *rrt) route(node int) []int {
	var nodes []int
	for node != -1 {
		nodes = append(nodes, node)
		node = r.parent[node]
	}
	slices.Reverse(nodes)
	return nodes
}

// plan grows a tree for the input's map and returns the route found (empty if there is none).
func plan(input algoviz.JSON, t *algoviz.Tracer) []int {
	t.Legend("visited", "Obstacle")
	t.Legend("tree", "Tree")
	t.Legend("pivot", "Start")
	t.Legend("target", "Goal")
	t.Legend("active", "Sample")
	t.Legend("frontier", "Blocked step")
	t.Legend("path", "Route")
	plane := t.Plane("space", input.Get("plane"))
	var obstacles [][]float64
	for _, box := range input.Get("obstacles").Items() {
		obstacles = append(obstacles, box.Floats())
	}
	tree := newRrt(plane, obstacles, input.Get("start").Floats(),
		input.Get("goal").Floats(), input.Get("step").Float(), input.Get("goal_radius").Float(),
		input.Get("goal_bias").Float(), algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	last := tree.grow(input.Get("max_samples").Int(), input.Get("detail").Int())
	tree.hideSample()
	t.Set("samples", tree.samples)
	t.Set("nodes", len(tree.x))
	t.Set("blocked steps", tree.blocked)
	if last == -1 {
		t.Note("No node came within reach of the goal in " + strconv.Itoa(tree.samples) +
			" samples: that is no proof that there is no route")
		return nil
	}
	nodes := tree.route(last)
	length := 0.0
	var line [][2]float64
	var points []int
	for k, node := range nodes {
		line = append(line, [2]float64{tree.x[node], tree.y[node]})
		if k > 0 {
			before := nodes[k-1]
			dx := tree.x[node] - tree.x[before]
			dy := tree.y[node] - tree.y[before]
			length += squareRoot(dx*dx + dy*dy)
			points = append(points, tree.point[node])
		}
	}
	plane.Path("route", line, false, "path")
	plane.MarkAll(points, "path")
	t.Set("route length", onePlace(length))
	t.Note("A node is within reach of the goal after " + strconv.Itoa(tree.samples) +
		" samples. Its parents lead back to the start: a route of " + strconv.Itoa(len(nodes)-1) + " steps")
	return nodes
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plan(input, t)
}
