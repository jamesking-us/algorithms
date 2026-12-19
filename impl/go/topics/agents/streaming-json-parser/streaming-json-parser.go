// Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
// anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
// keeping a state and a stack of the containers still open, so that after every fragment it can say which
// top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
// exactly where.
package streamingjsonparser

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	statusCol = 0 // the columns of the fields table
	charsCol  = 1
)

type state int

const (
	start state = iota
	firstKey
	key
	colon
	value
	firstItem
	afterValue
	inString
	escape
	unicode
	literal
	minus
	zero
	integer
	point
	fraction
	exponent
	exponentSign
	exponentDigits
	end
)

func isDigit(ch byte) bool {
	return ch >= '0' && ch <= '9'
}

func inNumber(s state) bool {
	return s >= minus && s <= exponentDigits
}

// endedNumber: the states in which a number may stop.
func endedNumber(s state) bool {
	return s == zero || s == integer || s == fraction || s == exponentDigits
}

// streamParser is a JSON parser that can be fed one character at a time. Its whole memory is the state, the
// stack of open containers and a few counters, so it can stop after any character and go on with the next.
type streamParser struct {
	stack       *algoviz.Stack[string] // "{" or "[" for every container still open, innermost on top
	fields      *algoviz.Grid
	names       []string // the top-level fields: the rows of the table
	values      []string // the text of each complete value, "" until then
	state       state
	text        []byte // everything received so far
	problem     string // what was expected where the input went wrong
	isKey       bool   // the string being read is a key, not a value
	keyStart    int
	literal     string // the rest of true, false or null still to come
	hexLeft     int    // hexadecimal digits of a unicode escape still to come
	keyRow      int    // the row of the top-level key read last
	field       int    // the row of the top-level field whose value is arriving, -1 between values
	valueStart  int
	numberStart int
}

func newStreamParser(stack *algoviz.Stack[string], fields *algoviz.Grid, names []string) *streamParser {
	p := &streamParser{stack: stack, fields: fields, names: append([]string{}, names...), state: start,
		keyRow: -1, field: -1}
	for row := 0; row < len(names); row++ {
		p.values = append(p.values, "")
	}
	return p
}

// feed consumes one character. False if no JSON object can continue this way.
func (p *streamParser) feed(ch byte) bool {
	pos := len(p.text)
	p.text = append(p.text, ch)
	if inNumber(p.state) {
		if p.number(ch) {
			return true
		}
		if !endedNumber(p.state) {
			return p.fail("a digit")
		}
		p.endValue(pos) // the number ended before this character, which is still to be dealt with
	}
	s := p.state
	if s == inString {
		if ch == '"' {
			if p.isKey {
				p.endKey(pos)
			} else {
				p.endValue(pos + 1)
			}
		} else if ch == '\\' {
			p.state = escape
		} else if ch < ' ' {
			return p.fail("no control character inside a string")
		}
		return true
	}
	if s == escape {
		if ch == 'u' {
			p.state = unicode
			p.hexLeft = 4
		} else if strings.IndexByte("\"\\/bfnrt", ch) >= 0 {
			p.state = inString
		} else {
			return p.fail("one of \" \\ / b f n r t u after a backslash")
		}
		return true
	}
	if s == unicode {
		if strings.IndexByte("0123456789abcdefABCDEF", ch) < 0 {
			return p.fail("a hexadecimal digit")
		}
		p.hexLeft--
		if p.hexLeft == 0 {
			p.state = inString
		}
		return true
	}
	if s == literal {
		if ch != p.literal[0] {
			return p.fail("\"" + p.literal[:1] + "\"")
		}
		p.literal = p.literal[1:]
		if p.literal == "" {
			p.endValue(pos + 1)
		}
		return true
	}
	if strings.IndexByte(" \t\n\r", ch) >= 0 { // between tokens, white space means nothing
		return true
	}
	switch s {
	case start:
		if ch != '{' {
			return p.fail("{ to open the arguments")
		}
		p.stack.Push("{")
		p.state = firstKey
	case firstKey, key:
		if ch == '"' {
			p.isKey = true
			p.keyStart = pos + 1
			p.state = inString
		} else if ch == '}' && s == firstKey {
			p.close(pos)
		} else {
			expected := "a key in double quotes"
			if s == firstKey {
				expected += " or }"
			}
			return p.fail(expected)
		}
	case colon:
		if ch != ':' {
			return p.fail(":")
		}
		p.state = value
	case value, firstItem:
		if ch == ']' && s == firstItem {
			p.close(pos)
		} else {
			return p.beginValue(ch, pos)
		}
	case afterValue:
		inObject := p.stack.Top() == "{"
		if ch == ',' {
			if inObject {
				p.state = key
			} else {
				p.state = value
			}
		} else if (ch == '}' && inObject) || (ch == ']' && !inObject) {
			p.close(pos)
		} else if inObject {
			return p.fail(", or }")
		} else {
			return p.fail(", or ]")
		}
	default: // end
		return p.fail("nothing after the closing }")
	}
	return true
}

func (p *streamParser) beginValue(ch byte, pos int) bool {
	if p.stack.Len() == 1 { // directly inside the arguments object: a field's value starts here
		p.field = p.keyRow
		p.valueStart = pos
		p.values[p.field] = ""
		p.fields.SetText(p.field, statusCol, "part")
		p.fields.Mark(p.field, statusCol, "active")
	}
	switch {
	case ch == '"':
		p.isKey = false
		p.state = inString
	case ch == '{':
		p.stack.Push("{")
		p.state = firstKey
	case ch == '[':
		p.stack.Push("[")
		p.state = firstItem
	case ch == '-' || isDigit(ch):
		p.numberStart = pos
		switch ch {
		case '-':
			p.state = minus
		case '0':
			p.state = zero
		default:
			p.state = integer
		}
	case ch == 't':
		p.state = literal
		p.literal = "rue"
	case ch == 'f':
		p.state = literal
		p.literal = "alse"
	case ch == 'n':
		p.state = literal
		p.literal = "ull"
	default:
		return p.fail("a value")
	}
	return true
}

// number takes the next character of a number if it can be one. A number is an optional minus, then 0 or
// digits that do not start with 0, then optionally a point and digits, then optionally an exponent.
func (p *streamParser) number(ch byte) bool {
	s := p.state
	digit := isDigit(ch)
	if s == minus {
		if !digit {
			return false
		}
		if ch == '0' {
			p.state = zero
		} else {
			p.state = integer
		}
	} else if s == zero || s == integer || s == fraction {
		if digit && s != zero {
			return true
		}
		if ch == '.' && s != fraction {
			p.state = point
		} else if ch == 'e' || ch == 'E' {
			p.state = exponent
		} else {
			return false
		}
	} else if s == point {
		if !digit {
			return false
		}
		p.state = fraction
	} else if s == exponent && (ch == '+' || ch == '-') {
		p.state = exponentSign
	} else { // after the e, after its sign, or among the exponent's digits
		if !digit {
			return false
		}
		p.state = exponentDigits
	}
	return true
}

func (p *streamParser) endKey(pos int) {
	p.state = colon
	if p.stack.Len() != 1 {
		return
	}
	name := string(p.text[p.keyStart:pos])
	p.keyRow = -1
	for row := 0; row < len(p.names); row++ {
		if p.names[row] == name {
			p.keyRow = row
		}
	}
	if p.keyRow < 0 { // a field nobody announced
		p.keyRow = p.fields.AddRow(name)
		p.names = append(p.names, name)
		p.values = append(p.values, "")
	}
}

// endValue: a value is complete; `end` is the position just after its last character.
func (p *streamParser) endValue(endPos int) {
	p.state = afterValue
	if p.stack.Len() == 1 {
		p.values[p.field] = string(p.text[p.valueStart:endPos])
		p.fields.SetText(p.field, statusCol, "done")
		p.fields.Mark(p.field, statusCol, "done")
		p.fields.Set(p.field, charsCol, endPos-p.valueStart)
		p.field = -1
	}
}

func (p *streamParser) close(pos int) {
	p.stack.Pop()
	if p.stack.Empty() {
		p.state = end
	} else {
		p.endValue(pos + 1)
	}
}

func (p *streamParser) fail(expected string) bool {
	p.problem = expected
	return false
}

// parseStream feeds the fragments to a parser and reports how it ended: "complete", "cut off" or
// "malformed", the names of the fields, their values ("" for a field that is not complete), and the
// position of the character that was rejected (-1 if none was).
func parseStream(fragments, names []string, t *algoviz.Tracer) (string, []string, []string, int) {
	width := 1
	for _, fragment := range fragments {
		width = max(width, len(fragment))
	}
	var columns []string
	for c := 0; c < width; c++ {
		columns = append(columns, strconv.Itoa(c+1))
	}
	stream := t.Table("stream", []string{}, columns)
	stack := t.SymbolStack("open containers")
	fields := t.Table("fields", names, []string{"status", "chars"})
	for row := 0; row < len(names); row++ {
		fields.SetText(row, statusCol, "-")
	}
	parser := newStreamParser(stack, fields, names)
	warned := false
	for k := 0; k < len(fragments); k++ {
		fragment := fragments[k]
		row := stream.AddRow("fragment " + strconv.Itoa(k+1))
		for c := 0; c < len(fragment); c++ {
			stream.SetText(row, c, fragment[c:c+1])
		}
		for c := 0; c < len(fragment); c++ {
			ch := fragment[c]
			if !parser.feed(ch) {
				stream.Mark(row, c, "rejected")
				bad := len(parser.text) - 1
				if parser.field >= 0 {
					fields.SetText(parser.field, statusCol, "bad")
					fields.Mark(parser.field, statusCol, "rejected")
				}
				t.Note("Malformed at character " + strconv.Itoa(bad+1) + ": \"" + fragment[c:c+1] +
					"\" where the parser expected " + parser.problem + ". The call is rejected")
				return "malformed", parser.names, parser.values, bad
			}
			stream.Mark(row, c, "visited")
		}
		complete := 0
		for _, v := range parser.values {
			if v != "" {
				complete++
			}
		}
		t.Set("complete fields", complete)
		if parser.field >= 0 {
			fields.Set(parser.field, charsCol, len(parser.text)-parser.valueStart)
		}
		if endedNumber(parser.state) && k+1 < len(fragments) && !warned {
			warned = true
			t.Note("The fragment ends with the number " + string(parser.text[parser.numberStart:]) +
				", but more digits may follow: a number is complete only when the character after it arrives")
		}
	}
	if parser.state == end {
		t.Note("The closing } arrived: every field is complete and the call can run")
		return "complete", parser.names, parser.values, -1
	}
	if parser.field >= 0 {
		fields.SetText(parser.field, statusCol, "cut")
		fields.Mark(parser.field, statusCol, "rejected")
	}
	var usable []string
	for row := 0; row < len(parser.names); row++ {
		if parser.values[row] != "" {
			usable = append(usable, parser.names[row])
		}
	}
	cut := "it ends between fields"
	if parser.field >= 0 {
		cut = "\"" + parser.names[parser.field] + "\" was cut short and must be discarded"
	}
	containers := " containers"
	if stack.Len() == 1 {
		containers = " container"
	}
	complete := "nothing"
	if len(usable) > 0 {
		complete = strings.Join(usable, ", ")
	}
	t.Note("The stream stopped with " + strconv.Itoa(stack.Len()) + containers + " open: " + cut +
		". Complete: " + complete)
	return "cut off", parser.names, parser.values, -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Read")
	t.Legend("active", "Arriving")
	t.Legend("done", "Complete")
	t.Legend("rejected", "Rejected")
	parseStream(input.Get("fragments").Strs(), input.Get("fields").Strs(), t)
}
