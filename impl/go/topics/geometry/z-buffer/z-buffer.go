// Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.
//
// Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
// To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
// triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.
package zbuffer

import (
	"strconv"
	"strings"

	"algoviz"
)

// states is the colour of each triangle in turn.
var states = []string{"frontier", "active", "tree", "pivot", "target"}

// edge is twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b.
func edge(ax, ay, bx, by, px, py float64) float64 {
	return (bx-ax)*(py-ay) - (by-ay)*(px-ax)
}

// drawTriangle rasterizes one triangle into the buffers. Returns how many pixels it painted and how
// many were hidden.
func drawTriangle(depth, colour *algoviz.Grid, t *algoviz.Tracer, name, state string,
	corners [3][3]float64) (int, int) {
	x0, y0, z0 := corners[0][0], corners[0][1], corners[0][2]
	x1, y1, z1 := corners[1][0], corners[1][1], corners[1][2]
	x2, y2, z2 := corners[2][0], corners[2][1], corners[2][2]
	area := edge(x0, y0, x1, y1, x2, y2)
	if area < 0 { // listed clockwise: swap two corners so that "inside" means left of every edge
		x1, x2 = x2, x1
		y1, y2 = y2, y1
		z1, z2 = z2, z1
		area = -area
	}
	if area == 0 {
		return 0, 0 // seen edge-on: it covers no area
	}
	rows := depth.Rows()
	cols := depth.Cols()
	left := max(int(min(x0, min(x1, x2))), 0)
	right := min(int(max(x0, max(x1, x2))), cols-1)
	bottom := max(int(min(y0, min(y1, y2))), 0)
	top := min(int(max(y0, max(y1, y2))), rows-1)

	painted := 0
	hidden := 0
	for py := top; py >= bottom; py-- {
		for px := left; px <= right; px++ {
			cx := float64(px) + 0.5 // the pixel's centre
			cy := float64(py) + 0.5
			w0 := edge(x1, y1, x2, y2, cx, cy)
			w1 := edge(x2, y2, x0, y0, cx, cy)
			w2 := edge(x0, y0, x1, y1, cx, cy)
			if w0 < 0 || w1 < 0 || w2 < 0 {
				continue // the centre is outside the triangle
			}
			// The weights say how near the centre is to each corner; they blend the corners' depths.
			z := (w0*z0 + w1*z1 + w2*z2) / area
			r := rows - 1 - py
			stored := depth.GetReal(r, px)
			if z < stored {
				depth.SetReal(r, px, z)
				colour.SetText(r, px, name)
				colour.Mark(r, px, state)
				painted++
			} else {
				hidden++
			}
		}
	}
	t.Set("painted", painted)
	t.Set("hidden", hidden)
	return painted, hidden
}

func quoted(labels []string) string {
	var out strings.Builder
	out.WriteString("[")
	for i, label := range labels {
		if i > 0 {
			out.WriteString(",")
		}
		out.WriteString("\"" + label + "\"")
	}
	out.WriteString("]")
	return out.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	width := input.Get("width").Int()
	height := input.Get("height").Int()
	far := input.Get("far").Float()
	var rows []string
	for y := height - 1; y >= 0; y-- {
		rows = append(rows, strconv.Itoa(y))
	}
	var cols []string
	for x := 0; x < width; x++ {
		cols = append(cols, strconv.Itoa(x))
	}
	scene := t.Plane("scene", algoviz.MustParseJSON("{\"x_min\":0,\"x_max\":"+strconv.Itoa(width)+
		",\"y_min\":0,\"y_max\":"+strconv.Itoa(height)+"}"))
	var triangles [][3][3]float64
	for _, shape := range input.Get("triangles").Items() {
		var corners [3][3]float64
		for k := 0; k < 3; k++ {
			c := shape.At(k)
			corners[k] = [3]float64{c.At(0).Float(), c.At(1).Float(), c.At(2).Float()}
		}
		triangles = append(triangles, corners)
	}
	for k, corners := range triangles {
		name := string(rune('A' + k))
		state := states[k%len(states)]
		t.Legend(state, "Triangle "+name)
		var outline [][2]float64
		for _, c := range corners {
			outline = append(outline, [2]float64{c[0], c[1]})
		}
		scene.Path(name, outline, true, state)
		centre := scene.AddPoint((corners[0][0]+corners[1][0]+corners[2][0])/3.0,
			(corners[0][1]+corners[1][1]+corners[2][1])/3.0, name, "diamond")
		scene.Mark(centre, state)
	}
	// Every pixel starts as far away as anything can be, with no colour.
	var values strings.Builder
	values.WriteString("[")
	for r := 0; r < height; r++ {
		if r > 0 {
			values.WriteString(",")
		}
		values.WriteString("[")
		for c := 0; c < width; c++ {
			if c > 0 {
				values.WriteString(",")
			}
			values.WriteString(strconv.FormatFloat(far, 'g', -1, 64))
		}
		values.WriteString("]")
	}
	values.WriteString("]")
	depth := t.Grid("depth", algoviz.MustParseJSON("{\"values\":"+values.String()+",\"row_labels\":"+quoted(rows)+
		",\"col_labels\":"+quoted(cols)+"}"))
	colour := t.Table("colour", rows, cols)
	for k, corners := range triangles {
		name := string(rune('A' + k))
		t.Note("Draw triangle " + name)
		drawTriangle(depth, colour, t, name, states[k%len(states)], corners)
	}
}
