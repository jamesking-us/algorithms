// Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from its top answer.
//
// The teacher is given: a table of scores, one per class, for every point. The student is softmax
// regression. It is trained twice from the same start: once on hard labels (the teacher's top class
// and nothing else) and once on the teacher's probabilities softened by a temperature.
package knowledgedistillation

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// The colour of group k on the plane is the colour of state colours[k], so a region can match its points.
var colours = []string{"tree", "active", "done"}

const (
	lossCol  = 0 // the columns of the results table
	wrongCol = 1
)

func largest(values []float64) float64 {
	top := values[0]
	for _, value := range values {
		if value > top {
			top = value
		}
	}
	return top
}

// soften is the softmax of scores / temperature. A temperature above 1 moves probability from the top class to the others.
func soften(scores []float64, temperature float64) []float64 {
	top := largest(scores)
	p := make([]float64, len(scores))
	for k := range scores {
		p[k] = fmath.Exp((scores[k] - top) / temperature)
	}
	total := 0.0
	for _, value := range p {
		total += value
	}
	for k := range p {
		p[k] /= total
	}
	return p
}

// topClass is the class with the highest score; the earliest of several equal.
func topClass(scores []float64) int {
	best := 0
	for k := 1; k < len(scores); k++ {
		if scores[k] > scores[best] {
			best = k
		}
	}
	return best
}

// studentScores gives each class's score w_x·x + w_y·y + b at a position. Each row of weights is w_x, w_y, b.
func studentScores(weights [][3]float64, x, y float64) []float64 {
	z := make([]float64, len(weights))
	for k := range weights {
		z[k] = weights[k][0]*x + weights[k][1]*y + weights[k][2]
	}
	return z
}

// distance is how far the student is from the teacher on these points: the average cross-entropy between
// the teacher's probabilities and the student's, both at temperature 1.
func distance(weights [][3]float64, points [][2]float64, teacher [][]float64) float64 {
	total := 0.0
	for i := range points {
		z := studentScores(weights, points[i][0], points[i][1])
		top := largest(z)
		spread := 0.0
		for _, score := range z {
			spread += fmath.Exp(score - top)
		}
		logSum := top + fmath.Log(spread)
		q := soften(teacher[i], 1.0)
		for k := range z {
			total += q[k] * (logSum - z[k]) // -q_k · log p_k, written so that it never asks for log(0)
		}
	}
	return total / float64(len(points))
}

// clip keeps the part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
func clip(polygon [][2]float64, a, b, c float64) [][2]float64 {
	var kept [][2]float64
	for k := range polygon {
		p := polygon[k]
		q := polygon[(k+1)%len(polygon)]
		pSide := a*p[0] + b*p[1] + c
		qSide := a*q[0] + b*q[1] + c
		if pSide >= 0.0 {
			kept = append(kept, p)
		}
		if (pSide >= 0.0) != (qSide >= 0.0) {
			share := pSide / (pSide - qSide)
			kept = append(kept, [2]float64{p[0] + share*(q[0]-p[0]), p[1] + share*(q[1]-p[1])})
		}
	}
	return kept
}

// region is where class k scores at least as high as every other class: the plane cut by one line per rival.
func region(plane *algoviz.Plane, weights [][3]float64, k int) [][2]float64 {
	polygon := [][2]float64{
		{plane.XMin(), plane.YMin()}, {plane.XMax(), plane.YMin()},
		{plane.XMax(), plane.YMax()}, {plane.XMin(), plane.YMax()}}
	for j := range weights {
		if j != k && len(polygon) > 0 {
			polygon = clip(polygon, weights[k][0]-weights[j][0], weights[k][1]-weights[j][1],
				weights[k][2]-weights[j][2])
		}
	}
	if len(polygon) >= 3 {
		return polygon
	}
	return nil
}

// task is what a training run needs besides its targets: the data and the step sizes.
type task struct {
	points         [][2]float64
	teacher        [][]float64 // the teacher's scores for each training point
	heldOut        [][2]float64
	heldOutTeacher [][]float64
	rate           float64
	epochs         int
	every          int
}

// train runs gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
// probabilities at `temperature`. Returns the weights, one row (w_x, w_y, b) per class.
func train(name string, targets [][]float64, temperature float64, tk *task, plane *algoviz.Plane,
	chart *algoviz.Plot, t *algoviz.Tracer) [][3]float64 {
	n := len(tk.points)
	classes := len(targets[0])
	weights := make([][3]float64, classes)
	for epoch := 1; epoch <= tk.epochs; epoch++ {
		chart.Add(name, float64(epoch-1), distance(weights, tk.heldOut, tk.heldOutTeacher))
		slopes := make([][3]float64, classes)
		for i := 0; i < n; i++ {
			x := tk.points[i][0]
			y := tk.points[i][1]
			p := soften(studentScores(weights, x, y), temperature)
			for k := 0; k < classes; k++ {
				// Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
				e := (p[k] - targets[i][k]) * temperature
				slopes[k][0] += e * x
				slopes[k][1] += e * y
				slopes[k][2] += e
			}
		}
		for k := 0; k < classes; k++ {
			for m := 0; m < 3; m++ {
				weights[k][m] -= tk.rate * slopes[k][m] / float64(n)
			}
		}
		if epoch%tk.every == 0 || epoch == tk.epochs {
			t.Set("epoch", epoch)
			for k := 0; k < classes; k++ {
				plane.Path(name+", class "+strconv.Itoa(k+1), region(plane, weights, k), true, colours[k])
			}
		}
	}
	chart.Add(name, float64(tk.epochs), distance(weights, tk.heldOut, tk.heldOutTeacher))
	return weights
}

// judge compares a trained student with the teacher on the held-out points. Returns the dots where their top
// classes differ.
func judge(row int, weights [][3]float64, tk *task, dots []int, plane *algoviz.Plane, results *algoviz.Grid) []int {
	var wrong []int
	for i := range tk.heldOut {
		z := studentScores(weights, tk.heldOut[i][0], tk.heldOut[i][1])
		if topClass(z) != topClass(tk.heldOutTeacher[i]) {
			wrong = append(wrong, dots[i])
		}
	}
	if len(wrong) > 0 {
		plane.MarkAll(wrong, "rejected")
	}
	results.SetReal(row, lossCol, distance(weights, tk.heldOut, tk.heldOutTeacher))
	results.Set(row, wrongCol, len(wrong))
	return wrong
}

// scoresOf returns the teacher's scores for one point of the input.
func scoresOf(item algoviz.JSON) []float64 {
	return item.At(2).Floats()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	classes := input.Get("train").At(0).At(2).Len()
	for k := 0; k < classes; k++ {
		t.Legend(colours[k], "Class "+strconv.Itoa(k+1))
	}
	t.Legend("rejected", "Disagrees with the teacher")
	t.Legend("pivot", "Hard-label student")
	temperature := input.Get("temperature").Float()
	plane := t.Plane("points", input.Get("plane"))
	tk := &task{every: 1}
	for _, item := range input.Get("train").Items() {
		scores := scoresOf(item)
		dot := plane.Add(item.At(0).Float(), item.At(1).Float())
		plane.Group(dot, topClass(scores))
		tk.points = append(tk.points, [2]float64{item.At(0).Float(), item.At(1).Float()})
		tk.teacher = append(tk.teacher, scores)
	}
	var dots []int
	for _, item := range input.Get("held_out").Items() {
		scores := scoresOf(item)
		dot := plane.AddPoint(item.At(0).Float(), item.At(1).Float(), nil, "diamond")
		plane.Group(dot, topClass(scores))
		tk.heldOut = append(tk.heldOut, [2]float64{item.At(0).Float(), item.At(1).Float()})
		tk.heldOutTeacher = append(tk.heldOutTeacher, scores)
		dots = append(dots, dot)
	}
	chart := t.Plot("distance from the teacher", []string{"hard labels", "soft targets"}, "epoch",
		"held-out cross-entropy")
	results := t.Table("results", []string{"hard labels", "soft targets"}, []string{"held-out loss", "disagreements"})
	tk.rate = input.Get("learning_rate").Float()
	tk.epochs = input.Get("epochs").Int()
	tk.every = input.Get("every").Int()

	// Student 1: only the teacher's top class for each point, as a 1 among 0s.
	var hard [][]float64
	for _, scores := range tk.teacher {
		target := make([]float64, classes)
		target[topClass(scores)] = 1.0
		hard = append(hard, target)
	}
	t.Set("temperature", 1)
	weights := train("hard labels", hard, 1.0, tk, plane, chart, t)
	wrong := judge(0, weights, tk, dots, plane, results)
	for k := 0; k < classes; k++ { // this student's regions stay on screen, in one colour, to compare with the next
		plane.Path("hard labels, class "+strconv.Itoa(k+1), region(plane, weights, k), true, "pivot")
	}

	// Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
	t.Note("The same student starts again from zero, now on the teacher's softened probabilities")
	if len(wrong) > 0 {
		plane.MarkAll(wrong, "idle")
	}
	var soft [][]float64
	for _, scores := range tk.teacher {
		soft = append(soft, soften(scores, temperature))
	}
	t.Set("temperature", temperature)
	weights = train("soft targets", soft, temperature, tk, plane, chart, t)
	judge(1, weights, tk, dots, plane, results)
}
