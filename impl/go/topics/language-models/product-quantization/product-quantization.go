// Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
// k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
// the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
// distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
// stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
// The ranking this gives is compared with exact search.
//
// The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
// the query. The other parts are trained the same way without being drawn.
package productquantization

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
)

const (
	low  = 0.0 // the range the data is drawn from
	high = 10.0
)

// squared is the squared Euclidean distance between two vectors of the same length.
func squared(a, b []float64) float64 {
	total := 0.0
	for k := 0; k < len(a); k++ {
		d := a[k] - b[k]
		total += d * d
	}
	return total
}

// partOf is part m of a vector: its coordinates m*width to (m+1)*width - 1.
func partOf(v []float64, m, width int) []float64 {
	return slices.Clone(v[m*width : (m+1)*width])
}

// nearest is the centroid closest to the point; the first of them if several are equally close.
func nearest(point []float64, centroids [][]float64) int {
	best := 0
	bestDistance := squared(point, centroids[0])
	for c := 1; c < len(centroids); c++ {
		distance := squared(point, centroids[c])
		if distance < bestDistance {
			best = c
			bestDistance = distance
		}
	}
	return best
}

// ranked is vector numbers from the nearest to the farthest; equal distances keep their order.
func ranked(distances []float64) []int {
	var order []int
	for i := 0; i < len(distances); i++ {
		k := len(order)
		for k > 0 && distances[order[k-1]] > distances[i] {
			k--
		}
		order = slices.Insert(order, k, i)
	}
	return order
}

// draw is one vector: around a randomly chosen centre, or anywhere in the range.
func draw(prng *algoviz.Prng, dims int, clustered bool, centres [][]float64, spread float64) []float64 {
	v := make([]float64, dims)
	if clustered {
		centre := centres[prng.NextInt(len(centres))]
		for k := 0; k < dims; k++ {
			v[k] = centre[k] + spread*prng.NextGaussian()
		}
	} else {
		for k := 0; k < dims; k++ {
			v[k] = low + (high-low)*prng.NextDouble()
		}
	}
	return v
}

// codebook is the codebook of one part and the code of every vector in it.
type codebook struct {
	centroids [][]float64
	codes     []int
}

// kmeans is Lloyd's k-means, started from k distinct points chosen at random. With a plane (which may be nil),
// the points' groups and the centroids are shown as they change.
func kmeans(points [][]float64, k, iterations int, prng *algoviz.Prng, plane *algoviz.Plane, t *algoviz.Tracer) codebook {
	var starts []int
	for len(starts) < k {
		i := prng.NextInt(len(points))
		if !slices.Contains(starts, i) {
			starts = append(starts, i)
		}
	}
	var centroids [][]float64
	for _, i := range starts {
		centroids = append(centroids, slices.Clone(points[i]))
	}
	var shown []int
	if plane != nil {
		for c := 0; c < k; c++ {
			shown = append(shown, plane.AddPoint(centroids[c][0], centroids[c][1], "c"+strconv.Itoa(c), "diamond"))
		}
	}
	codes := make([]int, len(points))
	for i := range codes {
		codes[i] = -1
	}
	for iteration := 1; iteration <= iterations; iteration++ {
		changed := 0
		for i := 0; i < len(points); i++ {
			code := nearest(points[i], centroids)
			if code != codes[i] {
				codes[i] = code
				changed++
				if plane != nil {
					plane.Group(i, code)
				}
			}
		}
		if plane != nil {
			t.Set("iteration", iteration)
			t.Set("codes changed", changed)
		}
		if changed == 0 {
			break
		}
		for c := 0; c < k; c++ {
			members := 0
			mean := make([]float64, len(centroids[c]))
			for i := 0; i < len(points); i++ {
				if codes[i] == c {
					members++
					for d := 0; d < len(mean); d++ {
						mean[d] += points[i][d]
					}
				}
			}
			if members > 0 { // an empty cluster keeps its centroid
				for d := 0; d < len(mean); d++ {
					mean[d] = mean[d] / float64(members)
				}
				centroids[c] = mean
				if plane != nil {
					plane.Move(shown[c], mean[0], mean[1])
				}
			}
		}
	}
	return codebook{centroids, codes}
}

// overlap is, for one more query, untraced: how many of the true top nearest vectors the codes also rank in the top.
func overlap(query []float64, vectors [][]float64, codebooks []codebook, top int) int {
	parts := len(codebooks)
	width := len(query) / parts
	approximate := make([]float64, len(vectors))
	exact := make([]float64, len(vectors))
	for i := 0; i < len(vectors); i++ {
		for m := 0; m < parts; m++ {
			book := codebooks[m]
			approximate[i] += squared(partOf(query, m, width), book.centroids[book.codes[i]])
		}
		exact[i] = squared(vectors[i], query)
	}
	truth := ranked(exact)[:top]
	found := 0
	for _, i := range ranked(approximate)[:top] {
		if slices.Contains(truth, i) {
			found++
		}
	}
	return found
}

// decimal is the number to two decimal places without trailing zeros, written the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Abs(value)*100.0 + 0.5)
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Among the true nearest")
	t.Legend("rejected", "Not among the true nearest")
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	count := input.Get("count").Int()
	dims := input.Get("dims").Int()
	parts := input.Get("parts").Int()
	k := input.Get("centroids").Int()
	width := dims / parts
	clustered := input.Get("data").Str() == "clustered"
	spread := input.Get("spread").Float()
	var centres [][]float64
	for c := 0; c < input.Get("clusters").Int(); c++ {
		centre := make([]float64, dims)
		for d := 0; d < dims; d++ {
			centre[d] = low + 1.0 + (high-low-2.0)*prng.NextDouble()
		}
		centres = append(centres, centre)
	}
	var vectors [][]float64
	for i := 0; i < count; i++ {
		vectors = append(vectors, draw(prng, dims, clustered, centres, spread))
	}
	query := draw(prng, dims, clustered, centres, spread)
	var names []string
	for i := 0; i < count; i++ {
		names = append(names, "v"+strconv.Itoa(i+1))
	}
	plane := t.Plane("part 1", input.Get("plane"))
	for i := 0; i < count; i++ {
		plane.AddPoint(vectors[i][0], vectors[i][1], names[i], "dot")
	}
	q := plane.AddPoint(query[0], query[1], "q", "diamond")
	plane.Mark(q, "target")
	// Train one codebook per part; only the first is drawn.
	var codebooks []codebook
	for m := 0; m < parts; m++ {
		var sub [][]float64
		for _, v := range vectors {
			sub = append(sub, partOf(v, m, width))
		}
		if m == 1 {
			t.Note("Part 1 has its " + strconv.Itoa(k) + " centroids. The other parts are trained the same way, without being drawn")
		}
		var shownPlane *algoviz.Plane
		if m == 0 {
			shownPlane = plane
		}
		codebooks = append(codebooks, kmeans(sub, k, input.Get("iterations").Int(), prng, shownPlane, t))
	}
	var partNames []string
	for m := 0; m < parts; m++ {
		partNames = append(partNames, "part "+strconv.Itoa(m+1))
	}
	columns := slices.Clone(partNames)
	columns = append(columns, "PQ", "exact")
	stored := t.Table("codes", names, columns)
	for i := 0; i < count; i++ {
		for m := 0; m < parts; m++ {
			stored.Set(i, m, codebooks[m].codes[i])
		}
	}
	t.Note("Each vector of " + strconv.Itoa(dims) + " numbers is now stored as " + strconv.Itoa(parts) +
		" codes of 0 to " + strconv.Itoa(k-1))
	var centroidNames []string
	for c := 0; c < k; c++ {
		centroidNames = append(centroidNames, "c"+strconv.Itoa(c))
	}
	lookup := t.Table("query to centroids", partNames, centroidNames)
	for m := 0; m < parts; m++ {
		part := partOf(query, m, width)
		for c := 0; c < k; c++ {
			lookup.SetReal(m, c, squared(part, codebooks[m].centroids[c]))
		}
	}
	approximate := make([]float64, count)
	exact := make([]float64, count)
	for i := 0; i < count; i++ {
		for m := 0; m < parts; m++ {
			approximate[i] += lookup.GetReal(m, codebooks[m].codes[i])
		}
		stored.SetReal(i, parts, approximate[i])
		exact[i] = squared(vectors[i], query)
		stored.SetReal(i, parts+1, exact[i])
	}
	byPq := ranked(approximate)
	byExact := ranked(exact)
	top := input.Get("top").Int()
	var ranks []string
	for r := 0; r < top; r++ {
		ranks = append(ranks, strconv.Itoa(r+1))
	}
	results := t.Table("nearest", ranks, []string{"exact", "PQ"})
	trueTop := byExact[:top]
	found := 0
	for r := 0; r < top; r++ {
		results.SetText(r, 0, names[byExact[r]])
		results.SetText(r, 1, names[byPq[r]])
		if slices.Contains(trueTop, byPq[r]) {
			found++
			results.Mark(r, 1, "target")
		} else {
			results.Mark(r, 1, "rejected")
		}
	}
	plane.Mark(byExact[0], "target")
	t.Note("Of the " + strconv.Itoa(top) + " true nearest vectors, product quantization ranks " + strconv.Itoa(found) +
		" in its top " + strconv.Itoa(top) + ", reading " + strconv.Itoa(parts) + " table entries per vector instead of " +
		strconv.Itoa(dims) + " coordinates")
	others := input.Get("more_queries").Int()
	total := 0
	for j := 0; j < others; j++ {
		total += overlap(draw(prng, dims, clustered, centres, spread), vectors, codebooks, top)
	}
	t.Note("Over " + strconv.Itoa(others) + " more queries drawn the same way, it ranks " +
		decimal(float64(total)/float64(others)) + " of the true " + strconv.Itoa(top) + " in its top " +
		strconv.Itoa(top) + " on average")
}
