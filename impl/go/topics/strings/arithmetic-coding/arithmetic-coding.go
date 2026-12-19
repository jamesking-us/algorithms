// Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits
// name a point inside it.
//
// This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
// interval lies in one half of the code values, the leading bit of every number in it is known:
// that bit is sent and the interval is doubled, so it never gets too narrow to split.
package arithmeticcoding

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	bits    = 8
	whole   = 1 << bits // code values run from 0 to 255
	half    = whole / 2
	quarter = whole / 4
)

const rowFrom, rowTo = 0, 1 // the rows of the model: each symbol owns the counts from..to-1 of the total

const lineY, splitY, labelsY = 3.0, 2.0, 1.3 // heights in the picture of the number line

// buildModel makes a table of where each symbol's share of the counts starts and ends.
func buildModel(symbols string, counts []int, t *algoviz.Tracer) *algoviz.Grid {
	var labels []string
	for k := 0; k < len(symbols); k++ {
		labels = append(labels, symbols[k:k+1])
	}
	model := t.Table("model", []string{"from", "to"}, labels)
	below := 0
	for column := 0; column < len(symbols); column++ {
		model.Set(rowFrom, column, below)
		below += counts[column]
		model.Set(rowTo, column, below)
	}
	return model
}

// interval is the interval of code values low..high that every number still possible lies in,
// drawn on a number line.
type interval struct {
	symbols string
	model   *algoviz.Grid
	total   int
	line    *algoviz.Plane
	t       *algoviz.Tracer
	low     int
	high    int
}

func newInterval(symbols string, model *algoviz.Grid, t *algoviz.Tracer) *interval {
	iv := &interval{symbols: symbols, model: model, t: t}
	iv.total = model.Value(rowTo, len(symbols)-1)
	iv.line = t.Plane("number line", algoviz.MustParseJSON(
		"{\"x_min\": 0, \"x_max\": "+strconv.Itoa(whole)+", \"y_min\": 0, \"y_max\": 4, \"x_label\": \"code value\"}"))
	names := []string{"quarter", "half", "three quarters"}
	guides := []int{quarter, half, half + quarter}
	for k := range guides {
		g := float64(guides[k])
		iv.line.Path(names[k], [][2]float64{{g, 0.0}, {g, 4.0}}, false, "rejected")
		iv.line.AddPoint(g, 0.4, strconv.Itoa(guides[k]), "dot")
	}
	iv.reset()
	return iv
}

// reset starts again from the whole range of code values.
func (iv *interval) reset() {
	iv.low = 0
	iv.high = whole - 1
	iv.show()
}

// show draws the interval as a bar from low to high + 1, and shows its ends.
func (iv *interval) show() {
	low, high := float64(iv.low), float64(iv.high)
	iv.line.Path("interval", [][2]float64{
		{low, lineY - 0.2}, {high + 1, lineY - 0.2},
		{high + 1, lineY + 0.2}, {low, lineY + 0.2}}, true, "active")
	iv.t.Set("interval", strconv.Itoa(iv.low)+".."+strconv.Itoa(iv.high))
}

// boundary says where the given number of counts ends within the interval, rounded down.
func (iv *interval) boundary(count int) int {
	return iv.low + (iv.high-iv.low+1)*count/iv.total
}

// narrow keeps the part of the interval that belongs to the symbol in the given column of the
// model.
func (iv *interval) narrow(column int) {
	// Show how the interval divides among the symbols, each in proportion to its count.
	comb := [][2]float64{{float64(iv.low), splitY + 0.4}}
	var labels []int
	for k := 0; k < len(iv.symbols); k++ {
		left := iv.boundary(iv.model.Value(rowFrom, k))
		right := iv.boundary(iv.model.Value(rowTo, k))
		l, r := float64(left), float64(right)
		comb = append(comb, [2]float64{l, splitY}, [2]float64{r, splitY}, [2]float64{r, splitY + 0.4}, [2]float64{r, splitY})
		labels = append(labels, iv.line.AddPoint(float64(left+right)/2.0, labelsY, iv.symbols[k:k+1], "dot"))
	}
	iv.line.Path("split", comb, false, nil)
	iv.line.Mark(labels[column], "path")
	start := iv.model.Get(rowFrom, column)
	end := iv.model.Get(rowTo, column)
	newHigh := iv.boundary(end) - 1
	iv.low = iv.boundary(start)
	iv.high = newHigh
	iv.show()
	iv.line.Path("split", nil, false, nil)
	iv.line.RemoveAll(labels)
}

// encode narrows the interval for each symbol of the message; it sends a bit each time it falls in
// one half.
func encode(message *algoviz.Text, iv *interval, out *algoviz.Text, t *algoviz.Tracer) string {
	pending := 0 // bits whose value is not known yet: each will be the opposite of the next bit sent
	for i := 0; i < message.Len(); i++ {
		ch := message.Get(i)
		iv.narrow(strings.IndexByte(iv.symbols, ch))
		message.Mark(i, "done")
		for {
			if iv.high < half {
				pending = send(out, 0, pending, t) // every number in the interval starts with 0
			} else if iv.low >= half {
				pending = send(out, 1, pending, t) // every number in the interval starts with 1
				iv.low -= half
				iv.high -= half
			} else if iv.low >= quarter && iv.high < half+quarter {
				// Astride the middle, and narrow: the first bit is not known yet, but the
				// second will be its opposite. Zoom in on the middle half and remember that.
				pending++
				t.Set("pending", pending)
				iv.low -= quarter
				iv.high -= quarter
			} else {
				break
			}
			iv.low = 2 * iv.low
			iv.high = 2*iv.high + 1
			iv.show()
		}
	}
	// Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
	pending++
	if iv.low < quarter {
		send(out, 0, pending, t)
	} else {
		send(out, 1, pending, t)
	}
	return out.String()
}

// send sends a bit, then the pending bits, each its opposite. It returns the number still
// pending: none.
func send(out *algoviz.Text, bit, pending int, t *algoviz.Tracer) int {
	out.Append(strconv.Itoa(bit) + strings.Repeat(strconv.Itoa(1-bit), pending))
	if pending > 0 {
		t.Set("pending", 0)
	}
	return 0
}

// reader reads the received bits one at a time; past the end, the bits are taken to be 0.
type reader struct {
	bits     *algoviz.Text
	position int // the next bit to read
}

func (r *reader) nextBit() int {
	bit := 0
	if r.position < r.bits.Len() {
		bit = int(r.bits.Get(r.position) - '0')
	}
	r.position++
	return bit
}

// decode follows the encoder's intervals, choosing at each step the symbol whose part contains the
// received value.
func decode(received *algoviz.Text, iv *interval, decoded *algoviz.Text, t *algoviz.Tracer) string {
	r := &reader{bits: received}
	value := 0
	for k := 0; k < bits; k++ {
		value = 2*value + r.nextBit()
	}
	point := iv.line.AddPoint(float64(value), lineY, "value", "diamond")
	end := iv.symbols[len(iv.symbols)-1]
	for {
		// Which share of the counts does the value fall in? The same rounding as the encoder's.
		scaled := ((value-iv.low+1)*iv.total - 1) / (iv.high - iv.low + 1)
		t.Set("scaled", scaled)
		column := 0
		for iv.model.Get(rowTo, column) <= scaled {
			column++
		}
		iv.narrow(column)
		decoded.Append(iv.symbols[column : column+1])
		if iv.symbols[column] == end {
			break
		}
		for {
			if iv.high < half {
				// the lower half: nothing to take away before doubling
			} else if iv.low >= half {
				iv.low -= half
				iv.high -= half
				value -= half
			} else if iv.low >= quarter && iv.high < half+quarter {
				iv.low -= quarter
				iv.high -= quarter
				value -= quarter
			} else {
				break
			}
			iv.low = 2 * iv.low
			iv.high = 2*iv.high + 1
			value = 2*value + r.nextBit()
			iv.show()
			iv.line.Move(point, float64(value), lineY)
		}
	}
	t.Set("scaled", nil)
	t.Note(string(end) + " marks the end of the message: the decoder stops")
	return decoded.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	symbols := input.Get("symbols").Str() // the last one marks the end of the message
	t.Legend("done", "Encoded")
	t.Legend("path", "Chosen symbol")
	model := buildModel(symbols, input.Get("counts").Ints(), t)
	message := t.Text("message", input.Get("message").Str())
	out := t.Text("bits", "")
	iv := newInterval(symbols, model, t)
	encode(message, iv, out, t)
	t.Note(strconv.Itoa(message.Len()) + " symbols became " + strconv.Itoa(out.Len()) + " bits")
	iv.reset()
	decoded := t.Text("decoded", "")
	decode(out, iv, decoded, t)
}
