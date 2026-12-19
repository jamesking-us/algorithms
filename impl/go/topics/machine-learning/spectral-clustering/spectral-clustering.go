// Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.
//
// Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
// one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
// (x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
// smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
// linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
// iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
// direction that grows fastest once the constant direction is taken out at every step.
package spectralclustering

import (
	"cmp"
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// nearestNeighbourEdges gives edges {i, j}, i < j, wherever j is among the k nearest points of i or
// i among those of j. Ties in distance go to the point that comes first.
func nearestNeighbourEdges(points [][2]float64, k int) [][2]int {
	n := len(points)
	linked := make([][]bool, n)
	for i := range linked {
		linked[i] = make([]bool, n)
	}
	for i := 0; i < n; i++ {
		var order [][2]float64 // {squared distance, point}
		for j := 0; j < n; j++ {
			if j != i {
				dx := points[i][0] - points[j][0]
				dy := points[i][1] - points[j][1]
				order = append(order, [2]float64{dx*dx + dy*dy, float64(j)})
			}
		}
		slices.SortStableFunc(order, func(a, b [2]float64) int {
			if c := cmp.Compare(a[0], b[0]); c != 0 {
				return c
			}
			return cmp.Compare(a[1], b[1])
		})
		for m := 0; m < min(k, len(order)); m++ {
			j := int(order[m][1])
			linked[i][j] = true
			linked[j][i] = true
		}
	}
	var edges [][2]int
	for i := 0; i < n; i++ {
		for j := i + 1; j < n; j++ {
			if linked[i][j] {
				edges = append(edges, [2]int{i, j})
			}
		}
	}
	return edges
}

// deflateAndNormalise takes out the constant direction (subtracts the mean) and scales to length 1.
func deflateAndNormalise(v []float64) {
	mean := 0.0
	for _, x := range v {
		mean += x
	}
	mean /= float64(len(v))
	length := 0.0
	for i := range v {
		v[i] -= mean
		length += v[i] * v[i]
	}
	length = math.Sqrt(length)
	if length > 0.0 {
		for i := range v {
			v[i] /= length
		}
	}
}

// rayleigh is v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes.
func rayleigh(v []float64, edges [][2]int) float64 {
	total := 0.0
	for _, e := range edges {
		d := v[e[0]] - v[e[1]]
		total += d * d
	}
	return total
}

func show(graph *algoviz.Graph, chart *algoviz.Plot, t *algoviz.Tracer, v []float64, edges [][2]int, iteration int) {
	t.Set("iteration", iteration)
	for i := range v {
		graph.SetValue(i, v[i])
	}
	estimate := rayleigh(v, edges)
	t.Set("v . L v", estimate)
	chart.Add("v . L v", float64(iteration), estimate)
}

// fiedlerVector is power iteration with c I - L, keeping the vector at right angles to the constant
// vector. The first shown multiplications are shown, then one in every, and the last.
func fiedlerVector(graph *algoviz.Graph, chart *algoviz.Plot, t *algoviz.Tracer, seed uint64, maxIterations,
	shown, every int, tolerance float64) []float64 {
	n := graph.Size()
	var edges [][2]int
	for _, e := range graph.Edges() {
		edges = append(edges, [2]int{e.U, e.V})
	}
	neighbours := make([][]int, n)
	for _, e := range edges {
		neighbours[e[0]] = append(neighbours[e[0]], e[1])
		neighbours[e[1]] = append(neighbours[e[1]], e[0])
	}
	shift := 0.0 // c = twice the largest degree: no eigenvalue of L is larger
	for i := 0; i < n; i++ {
		shift = max(shift, 2.0*float64(len(neighbours[i])))
	}
	t.Set("c", shift)
	prng := algoviz.NewPrng(seed)
	v := make([]float64, n)
	for i := 0; i < n; i++ {
		v[i] = 2.0*prng.NextDouble() - 1.0
	}
	deflateAndNormalise(v)
	show(graph, chart, t, v, edges, 0)
	iteration := 0
	for iteration < maxIterations {
		iteration++
		next := make([]float64, n)
		for i := 0; i < n; i++ {
			total := (shift - float64(len(neighbours[i]))) * v[i] // (c I - L) v, one row at a time
			for _, j := range neighbours[i] {
				total += v[j]
			}
			next[i] = total
		}
		deflateAndNormalise(next)
		change := 0.0
		for i := 0; i < n; i++ {
			change += (next[i] - v[i]) * (next[i] - v[i])
		}
		v = next
		settled := change < tolerance*tolerance
		if iteration <= shown || iteration%every == 0 || settled || iteration == maxIterations {
			show(graph, chart, t, v, edges, iteration)
		}
		if settled {
			break
		}
		if iteration == shown && shown < maxIterations {
			t.Note("Skipping ahead: showing one multiplication in " + strconv.Itoa(every))
		}
	}
	return v
}

// split puts cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative, and marks the edges cut.
func split(graph *algoviz.Graph, t *algoviz.Tracer, v []float64) []int {
	side := make([]int, len(v))
	for i := range v {
		if v[i] < 0.0 {
			side[i] = 1
		}
	}
	for i := range v {
		if side[i] == 0 {
			graph.MarkNode(i, "visited")
		} else {
			graph.MarkNode(i, "done")
		}
	}
	cut := 0
	for _, e := range graph.Edges() {
		if side[e.U] != side[e.V] {
			graph.MarkEdge(e.U, e.V, "rejected")
			cut++
		}
	}
	t.Set("edges cut", cut)
	return side
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Cluster 1")
	t.Legend("done", "Cluster 2")
	t.Legend("rejected", "Cut")
	box := input.Get("plane")
	var points [][2]float64
	for _, item := range input.Get("points").Items() {
		points = append(points, [2]float64{item.At(0).Float(), item.At(1).Float()})
	}
	edges := nearestNeighbourEdges(points, input.Get("k").Int())
	xMin := box.Get("x_min").Float()
	yMax := box.Get("y_max").Float()
	width := box.Get("x_max").Float() - xMin
	height := yMax - box.Get("y_min").Float()
	var nodes []string
	for i := range points {
		x := (points[i][0] - xMin) / width
		y := (yMax - points[i][1]) / height
		nodes = append(nodes, "{\"label\": \""+string(rune('A'+i))+"\", \"x\": "+number(x)+", \"y\": "+number(y)+"}")
	}
	var links []string
	for _, e := range edges {
		links = append(links, "["+strconv.Itoa(e[0])+", "+strconv.Itoa(e[1])+"]")
	}
	graph := t.Graph("neighbours", algoviz.MustParseJSON("{\"directed\": false, \"nodes\": ["+strings.Join(nodes, ", ")+
		"], \"edges\": ["+strings.Join(links, ", ")+"]}"))
	chart := t.Plot("cut size", []string{"v . L v"}, "iteration", "v . L v")
	v := fiedlerVector(graph, chart, t, uint64(input.Get("seed").Int()), input.Get("max_iterations").Int(),
		input.Get("shown").Int(), input.Get("every").Int(), input.Get("tolerance").Float())
	split(graph, t, v)
}
