// Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
// possible, instead of filling each line as full as it will go.
//
// A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
// square of the room left over, except on the last line, which may end short for free. First fit puts each
// word on the current line if it fits and starts a new line if not. Least badness tries every place to
// break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
// best[i] + badness(i, j) over every line i..j-1 that fits.
package knuthplass

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// lineStates colour alternate lines of a layout.
var lineStates = [2]string{"frontier", "tree"}

// lineWidth is the width of a line holding words i..j-1, with one space between neighbours.
func lineWidth(lengths []int, i, j int) int {
	width := j - i - 1
	for k := i; k < j; k++ {
		width += lengths[k]
	}
	return width
}

// badness is the square of the space left on a line; the last line may end short for free.
func badness(width, room int, last bool) int {
	if last {
		return 0
	}
	return (room - width) * (room - width)
}

// firstFit fills each line as far as it will go. It returns the index after the last word of every line.
func firstFit(words *algoviz.Array, room int) []int {
	var breaks []int
	start := 0
	width := 0
	for k := 0; k < words.Len(); k++ {
		length := words.Get(k)
		if k > start && width+1+length > room {
			breaks = append(breaks, k) // word k does not fit: the line ends before it
			start = k
			width = length
		} else if k == start {
			width = length
		} else {
			width = width + 1 + length
		}
		words.Range("line", start, k)
	}
	breaks = append(breaks, words.Len())
	words.Range("line", 1, 0)
	return breaks
}

// leastBadness fills best[j] for every j by trying each line that can end after word j. It returns
// the chosen line ends.
func leastBadness(words *algoviz.Array, best *algoviz.Grid, names []string, lengths []int, room int) []int {
	n := len(lengths)
	starts := make([]int, n+1) // where the last line of the best paragraph up to j begins
	best.Set(0, 0, 0)
	for j := 1; j <= n; j++ {
		words.Pointer("line ends", j-1)
		choice := -1
		lowest := 0
		for i := j - 1; i >= 0; i-- { // longer and longer last lines, until one no longer fits
			width := lineWidth(lengths, i, j)
			if width > room {
				break
			}
			words.Range("line", i, j-1)
			cost := best.Get(0, i) + badness(width, room, j == n)
			if choice < 0 || cost < lowest {
				choice = i
				lowest = cost
			}
		}
		best.Set(0, j, lowest)
		starts[j] = choice
		best.SetText(1, j, names[choice])
	}
	words.Range("line", 1, 0)
	words.Pointer("line ends", -1)
	var breaks []int
	end := n
	for end > 0 { // follow the choices back from the end
		best.Mark(0, end, "path")
		breaks = append(breaks, end)
		end = starts[end]
	}
	best.Mark(0, 0, "path")
	slices.Reverse(breaks)
	return breaks
}

func totalBadness(lengths []int, breaks []int, room int) int {
	total := 0
	start := 0
	for _, end := range breaks {
		total += badness(lineWidth(lengths, start, end), room, end == len(lengths))
		start = end
	}
	return total
}

func box(x0, x1, y float64) [][2]float64 {
	return [][2]float64{{x0, y - 0.3}, {x1, y - 0.3}, {x1, y + 0.3}, {x0, y + 0.3}}
}

// draw sets the paragraph on the page: a box for each word, and the room left over on each line shaded.
func draw(page *algoviz.Plane, names []string, lengths []int, breaks []int, room int) {
	start := 0
	for line := 0; line < len(breaks); line++ {
		end := breaks[line]
		y := float64(-line)
		x := 0.0
		for k := start; k < end; k++ {
			length := float64(lengths[k])
			page.FilledPath("word "+strconv.Itoa(k+1), box(x, x+length, y), lineStates[line%2])
			page.AddPoint(x+length/2.0, y, names[k], "dot")
			x += length + 1
		}
		x -= 1
		if end < len(lengths) && x < float64(room) {
			page.FilledPath("room "+strconv.Itoa(line+1), box(x, float64(room), y), "rejected")
		}
		start = end
	}
}

func page(t *algoviz.Tracer, id string, room, lines int) *algoviz.Plane {
	plane := t.Plane(id, algoviz.MustParseJSON("{\"x_min\":-1,\"x_max\":"+strconv.Itoa(room+1)+",\"y_min\":"+
		strconv.Itoa(-lines)+",\"y_max\":1}"))
	plane.Path("margin", [][2]float64{{float64(room), 0.6}, {float64(room), 0.4 - float64(lines)}}, false, "target")
	return plane
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Room left over")
	t.Legend("target", "Right margin")
	names := strings.Split(input.Get("text").Str(), " ")
	room := input.Get("width").Int()
	lengths := make([]int, len(names))
	for k := 0; k < len(names); k++ {
		lengths[k] = len(names[k])
	}
	words := t.LabelledArray("words", lengths, names)
	t.Set("width", room)

	t.Note("First fit: put each word on the current line if it fits there")
	greedy := firstFit(words, room)
	t.Set("first fit badness", totalBadness(lengths, greedy, room))
	draw(page(t, "first fit", room, len(greedy)), names, lengths, greedy, room)

	t.Note("Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j")
	columns := append([]string{"start"}, names...)
	best := t.Table("best", []string{"badness", "line starts"}, columns)
	chosen := leastBadness(words, best, names, lengths, room)
	t.Set("least badness", totalBadness(lengths, chosen, room))
	draw(page(t, "least badness", room, len(chosen)), names, lengths, chosen, room)
}
