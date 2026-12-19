// Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper.
package bigintegerarithmetic

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	carryRow = 0 // the rows of the addition table
	addendX  = 1
	addendY  = 2
	sumRow   = 3
)

const (
	factorX    = 0 // the rows of the multiplication table
	factorY    = 1
	productRow = 2
)

func quoted(items []string) string {
	var out []string
	for _, item := range items {
		out = append(out, "\""+item+"\"")
	}
	return "[" + strings.Join(out, ", ") + "]"
}

// digitTable makes a table with a column for each decimal place, the units on the right. The column headed k is
// worth 10^k. numbers[r] fills row r, written from the right; the other rows start blank.
func digitTable(rows, numbers []string, width int, t *algoviz.Tracer) *algoviz.Grid {
	var values []string
	for r := 0; r < len(rows); r++ {
		number := ""
		if r < len(numbers) {
			number = numbers[r]
		}
		blank := width - len(number)
		var row []string
		for c := 0; c < width; c++ {
			if c < blank {
				row = append(row, "null")
			} else {
				row = append(row, strconv.Itoa(int(number[c-blank]-'0')))
			}
		}
		values = append(values, "["+strings.Join(row, ", ")+"]")
	}
	var places []string
	for k := width - 1; k >= 0; k-- {
		places = append(places, strconv.Itoa(k))
	}
	return t.Grid("digits", algoviz.MustParseJSON("{\"values\": ["+strings.Join(values, ", ")+"], \"row_labels\": "+
		quoted(rows)+", \"col_labels\": "+quoted(places)+"}"))
}

// readRow is the number in a row of the table, without leading zeros or blanks.
func readRow(digits *algoviz.Grid, row int) string {
	var text strings.Builder
	for c := 0; c < digits.Cols(); c++ {
		if text.Len() > 0 || digits.Value(row, c) != 0 {
			text.WriteByte(byte('0' + digits.Value(row, c)))
		}
	}
	if text.Len() > 0 {
		return text.String()
	}
	return "0"
}

// add returns x + y. Both are strings of decimal digits.
func add(x, y string, t *algoviz.Tracer) string {
	width := max(len(x), len(y)) + 1 // one more place for a final carry
	digits := digitTable([]string{"carry", "x", "y", "x + y"}, []string{"", x, y}, width, t)
	carry := 0
	for k := 0; k < width-1; k++ { // place k, from the units up; its column is width - 1 - k
		column := width - 1 - k
		total := carry
		if k < len(x) {
			total += digits.Get(addendX, column)
		}
		if k < len(y) {
			total += digits.Get(addendY, column)
		}
		digits.Set(sumRow, column, total%10)
		carry = total / 10 // at most 9 + 9 + 1 = 19, so the carry is 0 or 1
		if carry > 0 {
			digits.Set(carryRow, column-1, carry) // written above the next place, as on paper
		}
	}
	if carry > 0 {
		digits.Set(sumRow, 0, carry)
	}
	return readRow(digits, sumRow)
}

// multiply returns x × y by long multiplication: each digit of y times all of x, added into the product at its place.
func multiply(x, y string, t *algoviz.Tracer) string {
	m, n := len(x), len(y)
	width := m + n // a product of an m-digit and an n-digit number has at most m + n digits
	digits := digitTable([]string{"x", "y", "x × y"}, []string{x, y}, width, t)
	for j := 0; j < n; j++ { // digit j of y, from the units up
		digits.Mark(factorY, width-1-j, "active")
		multiplier := digits.Get(factorY, width-1-j)
		carry := 0
		for i := 0; i < m; i++ { // digit i of x times digit j of y belongs at place i + j
			column := width - 1 - (i + j)
			digit := digits.Get(factorX, width-1-i)
			current := digits.Get(productRow, column)
			total := current + digit*multiplier + carry // at most 9 + 81 + 9 = 99
			digits.Set(productRow, column, total%10)
			carry = total / 10
			t.Set("carry", carry)
		}
		digits.Set(productRow, width-1-(j+m), carry) // place j + m has not been written yet: no addition needed
		digits.Mark(factorY, width-1-j, "idle")
	}
	t.Set("carry", nil)
	return readRow(digits, productRow)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	x := input.Get("x").Str()
	y := input.Get("y").Str()
	if input.Get("operation").Str() == "add" {
		result := add(x, y, t)
		t.Note(x + " + " + y + " = " + result)
	} else {
		result := multiply(x, y, t)
		t.Note(x + " × " + y + " = " + result)
	}
}
