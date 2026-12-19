package algoviz

import (
	"encoding/json"
	"fmt"
	"math"
	"reflect"
	"slices"
	"strconv"
)

// JSON is a parsed JSON value: a topic's input, or a part of it. Objects keep their keys in
// the order of the text, and a number written without a fraction or exponent stays an integer,
// so that structures built from the input (graphs, grids, planes) write it back exactly.
//
// Read it with Get (object member), At (array element) and the conversions Int, Float, Bool,
// Str, Ints, Floats, Strs and Items:
//
//	values := input.Get("values").Ints()
//	source := input.Get("source").Int()
//
// A conversion of the wrong kind of value panics: the input is part of the topic, so a mismatch
// is a bug. Get on a missing key returns null, as in the other languages.
type JSON struct {
	v any // nil, bool, int64, float64, string, []JSON or *jsonObject
}

type jsonObject struct {
	keys   []string
	values []JSON
}

// ParseJSON reads one JSON value.
func ParseJSON(text []byte) (JSON, error) {
	p := parser{text: text}
	value, err := p.value()
	if err != nil {
		return JSON{}, err
	}
	p.space()
	if p.pos != len(text) {
		return JSON{}, p.fail("unexpected trailing text")
	}
	return value, nil
}

// MustParseJSON is ParseJSON for text known to be valid, as in tests.
func MustParseJSON(text string) JSON {
	value, err := ParseJSON([]byte(text))
	if err != nil {
		panic(err)
	}
	return value
}

// IsNull reports whether the value is null (or a missing member).
func (j JSON) IsNull() bool { return j.v == nil }

// IsNumber reports whether the value is a number.
func (j JSON) IsNumber() bool {
	switch j.v.(type) {
	case int64, float64:
		return true
	}
	return false
}

// IsString reports whether the value is a string.
func (j JSON) IsString() bool { _, ok := j.v.(string); return ok }

// IsArray reports whether the value is an array.
func (j JSON) IsArray() bool { _, ok := j.v.([]JSON); return ok }

// IsObject reports whether the value is an object.
func (j JSON) IsObject() bool { _, ok := j.v.(*jsonObject); return ok }

// Get returns the member of an object with this key, or null if there is none.
func (j JSON) Get(key string) JSON {
	o := j.object("Get(" + strconv.Quote(key) + ")")
	if i := slices.Index(o.keys, key); i >= 0 {
		return o.values[i]
	}
	return JSON{}
}

// Has reports whether an object has a member with this key that is not null.
func (j JSON) Has(key string) bool { return !j.Get(key).IsNull() }

// Keys returns the keys of an object in the order of the text.
func (j JSON) Keys() []string { return slices.Clone(j.object("Keys").keys) }

// At returns element i of an array.
func (j JSON) At(i int) JSON { return j.array("At")[i] }

// Len returns the number of elements of an array or members of an object.
func (j JSON) Len() int {
	if o, ok := j.v.(*jsonObject); ok {
		return len(o.keys)
	}
	return len(j.array("Len"))
}

// Items returns the elements of an array.
func (j JSON) Items() []JSON { return j.array("Items") }

// Bool returns a boolean.
func (j JSON) Bool() bool {
	b, ok := j.v.(bool)
	if !ok {
		panic(j.mismatch("a boolean"))
	}
	return b
}

// Int returns a number as an int, dropping any fraction.
func (j JSON) Int() int {
	switch n := j.v.(type) {
	case int64:
		return int(n)
	case float64:
		return int(n)
	}
	panic(j.mismatch("a number"))
}

// Float returns a number as a float64.
func (j JSON) Float() float64 {
	switch n := j.v.(type) {
	case int64:
		return float64(n)
	case float64:
		return n
	}
	panic(j.mismatch("a number"))
}

// Str returns a string. (String, by contrast, writes any value as JSON text.)
func (j JSON) Str() string {
	s, ok := j.v.(string)
	if !ok {
		panic(j.mismatch("a string"))
	}
	return s
}

// Ints returns an array of numbers as ints.
func (j JSON) Ints() []int {
	items := j.array("Ints")
	out := make([]int, len(items))
	for i, item := range items {
		out[i] = item.Int()
	}
	return out
}

// Floats returns an array of numbers as float64s.
func (j JSON) Floats() []float64 {
	items := j.array("Floats")
	out := make([]float64, len(items))
	for i, item := range items {
		out[i] = item.Float()
	}
	return out
}

// Strs returns an array of strings.
func (j JSON) Strs() []string {
	items := j.array("Strs")
	out := make([]string, len(items))
	for i, item := range items {
		out[i] = item.Str()
	}
	return out
}

// String writes the value as compact JSON text.
func (j JSON) String() string { return string(appendValue(nil, j)) }

// Decode fills a Go value from this JSON value with encoding/json, for a topic that prefers to
// declare its input as a struct:
//
//	var in struct {
//		Values []int `json:"values"`
//	}
//	input.Decode(&in)
func (j JSON) Decode(v any) error { return json.Unmarshal([]byte(j.String()), v) }

func (j JSON) array(what string) []JSON {
	a, ok := j.v.([]JSON)
	if !ok {
		panic(fmt.Sprintf("JSON %s: %s", what, j.mismatch("an array")))
	}
	return a
}

func (j JSON) object(what string) *jsonObject {
	o, ok := j.v.(*jsonObject)
	if !ok {
		panic(fmt.Sprintf("JSON %s: %s", what, j.mismatch("an object")))
	}
	return o
}

func (j JSON) mismatch(want string) string {
	text := j.String()
	if len(text) > 60 {
		text = text[:60] + "..."
	}
	return fmt.Sprintf("JSON value %s is not %s", text, want)
}

// -- writing ---------------------------------------------------------------------------

// appendValue writes v as compact JSON. Integers are written as integers and float64s in the
// shortest form that reads back as the same number (see appendFloat).
// A nil slice is an empty array; only a nil interface (or JSON null) is null. Maps are written
// with their keys sorted, so the output never depends on Go's map order.
func appendValue(b []byte, v any) []byte {
	switch x := v.(type) {
	case nil:
		return append(b, "null"...)
	case JSON:
		return appendJSON(b, x)
	case bool:
		return strconv.AppendBool(b, x)
	case int:
		return strconv.AppendInt(b, int64(x), 10)
	case int64:
		return strconv.AppendInt(b, x, 10)
	case int32:
		return strconv.AppendInt(b, int64(x), 10)
	case float64:
		return appendFloat(b, x)
	case string:
		return appendString(b, x)
	case []int:
		return appendSlice(b, x, func(b []byte, n int) []byte { return strconv.AppendInt(b, int64(n), 10) })
	case []float64:
		return appendSlice(b, x, appendFloat)
	case []string:
		return appendSlice(b, x, appendString)
	case []any:
		return appendSlice(b, x, appendValue)
	case [][]float64:
		return appendSlice(b, x, func(b []byte, row []float64) []byte { return appendSlice(b, row, appendFloat) })
	case [][]int:
		return appendSlice(b, x, func(b []byte, row []int) []byte { return appendValue(b, row) })
	case *Object:
		return appendObject(b, *x)
	case Object:
		return appendObject(b, x)
	}
	return appendReflect(b, reflect.ValueOf(v))
}

func appendSlice[T any](b []byte, items []T, write func([]byte, T) []byte) []byte {
	b = append(b, '[')
	for i, item := range items {
		if i > 0 {
			b = append(b, ',')
		}
		b = write(b, item)
	}
	return append(b, ']')
}

func appendObject(b []byte, o Object) []byte {
	b = append(b, '{')
	for i, field := range o {
		if i > 0 {
			b = append(b, ',')
		}
		b = appendString(b, field.Key)
		b = append(b, ':')
		b = appendValue(b, field.Value)
	}
	return append(b, '}')
}

func appendReflect(b []byte, v reflect.Value) []byte {
	switch v.Kind() {
	case reflect.Bool:
		return strconv.AppendBool(b, v.Bool())
	case reflect.Int, reflect.Int8, reflect.Int16, reflect.Int32, reflect.Int64:
		return strconv.AppendInt(b, v.Int(), 10)
	case reflect.Uint, reflect.Uint8, reflect.Uint16, reflect.Uint32, reflect.Uint64:
		return strconv.AppendUint(b, v.Uint(), 10)
	case reflect.Float32, reflect.Float64:
		return appendFloat(b, v.Float())
	case reflect.String:
		return appendString(b, v.String())
	case reflect.Slice, reflect.Array:
		b = append(b, '[')
		for i := 0; i < v.Len(); i++ {
			if i > 0 {
				b = append(b, ',')
			}
			b = appendValue(b, v.Index(i).Interface())
		}
		return append(b, ']')
	case reflect.Map:
		if v.Type().Key().Kind() != reflect.String {
			break
		}
		keys := v.MapKeys()
		slices.SortFunc(keys, func(a, b reflect.Value) int { return compareStrings(a.String(), b.String()) })
		b = append(b, '{')
		for i, key := range keys {
			if i > 0 {
				b = append(b, ',')
			}
			b = appendString(b, key.String())
			b = append(b, ':')
			b = appendValue(b, v.MapIndex(key).Interface())
		}
		return append(b, '}')
	case reflect.Pointer, reflect.Interface:
		if v.IsNil() {
			return append(b, "null"...)
		}
		return appendValue(b, v.Elem().Interface())
	}
	panic(fmt.Sprintf("a trace cannot hold a value of type %s", v.Type()))
}

func compareStrings(a, b string) int {
	switch {
	case a < b:
		return -1
	case a > b:
		return 1
	}
	return 0
}

func appendJSON(b []byte, j JSON) []byte {
	switch x := j.v.(type) {
	case nil:
		return append(b, "null"...)
	case bool:
		return strconv.AppendBool(b, x)
	case int64:
		return strconv.AppendInt(b, x, 10)
	case float64:
		return appendFloat(b, x)
	case string:
		return appendString(b, x)
	case []JSON:
		return appendSlice(b, x, appendJSON)
	case *jsonObject:
		b = append(b, '{')
		for i, key := range x.keys {
			if i > 0 {
				b = append(b, ',')
			}
			b = appendString(b, key)
			b = append(b, ':')
			b = appendJSON(b, x.values[i])
		}
		return append(b, '}')
	}
	panic("unreachable")
}

// appendFloat writes a float64 in the shortest form that reads back as the same number. A
// whole number below 10^16 is written as an integer ("3", "-0"), as C++'s std::to_chars and
// JavaScript write it, so that a count or a coordinate held in a float64 reads like the golden
// trace, where Python mostly holds it as an int. Other numbers are written as Python's repr
// writes them: positional ("0.25") when the decimal exponent is from -4 to 15, otherwise
// scientific with a signed exponent of at least two digits ("1e-05", "2.5e+16"). NaN and
// infinities are not allowed in a trace.
func appendFloat(b []byte, f float64) []byte {
	if math.IsNaN(f) || math.IsInf(f, 0) {
		panic(fmt.Sprintf("a trace can only hold finite numbers, not %v", f))
	}
	if f == math.Trunc(f) && math.Abs(f) < 1e16 {
		return strconv.AppendFloat(b, f, 'f', -1, 64)
	}
	var scratch [32]byte
	sci := strconv.AppendFloat(scratch[:0], f, 'e', -1, 64)
	exp := 0
	for i := len(sci) - 1; i >= 0; i-- {
		if sci[i] == 'e' {
			exp, _ = strconv.Atoi(string(sci[i+1:]))
			break
		}
	}
	if exp < -4 || exp >= 16 {
		return append(b, sci...)
	}
	return strconv.AppendFloat(b, f, 'f', -1, 64)
}

// appendString writes a string as Python's json.dumps(ensure_ascii=False) does: UTF-8 as it is,
// with quotes, backslashes and control characters escaped.
func appendString(b []byte, s string) []byte {
	const hex = "0123456789abcdef"
	b = append(b, '"')
	for i := 0; i < len(s); i++ {
		c := s[i]
		switch c {
		case '"':
			b = append(b, '\\', '"')
		case '\\':
			b = append(b, '\\', '\\')
		case '\n':
			b = append(b, '\\', 'n')
		case '\r':
			b = append(b, '\\', 'r')
		case '\t':
			b = append(b, '\\', 't')
		case '\b':
			b = append(b, '\\', 'b')
		case '\f':
			b = append(b, '\\', 'f')
		default:
			if c < 0x20 {
				b = append(b, '\\', 'u', '0', '0', hex[c>>4], hex[c&15])
			} else {
				b = append(b, c)
			}
		}
	}
	return append(b, '"')
}

// -- reading ---------------------------------------------------------------------------

type parser struct {
	text []byte
	pos  int
}

func (p *parser) fail(why string) error {
	return fmt.Errorf("JSON parse error at offset %d: %s", p.pos, why)
}

func (p *parser) space() {
	for p.pos < len(p.text) {
		switch p.text[p.pos] {
		case ' ', '\n', '\t', '\r':
			p.pos++
		default:
			return
		}
	}
}

func (p *parser) peek() (byte, error) {
	p.space()
	if p.pos >= len(p.text) {
		return 0, p.fail("unexpected end")
	}
	return p.text[p.pos], nil
}

func (p *parser) take(c byte) bool {
	if next, err := p.peek(); err == nil && next == c {
		p.pos++
		return true
	}
	return false
}

func (p *parser) word(w string, value JSON) (JSON, error) {
	if len(p.text)-p.pos < len(w) || string(p.text[p.pos:p.pos+len(w)]) != w {
		return JSON{}, p.fail("unexpected token")
	}
	p.pos += len(w)
	return value, nil
}

func (p *parser) value() (JSON, error) {
	c, err := p.peek()
	if err != nil {
		return JSON{}, err
	}
	switch c {
	case '{':
		return p.object()
	case '[':
		return p.array()
	case '"':
		s, err := p.string()
		return JSON{s}, err
	case 't':
		return p.word("true", JSON{true})
	case 'f':
		return p.word("false", JSON{false})
	case 'n':
		return p.word("null", JSON{})
	}
	return p.number()
}

func (p *parser) object() (JSON, error) {
	o := &jsonObject{}
	p.pos++
	if p.take('}') {
		return JSON{o}, nil
	}
	for {
		if c, err := p.peek(); err != nil || c != '"' {
			return JSON{}, p.fail("expected a key")
		}
		key, err := p.string()
		if err != nil {
			return JSON{}, err
		}
		if !p.take(':') {
			return JSON{}, p.fail("expected ':'")
		}
		value, err := p.value()
		if err != nil {
			return JSON{}, err
		}
		if i := slices.Index(o.keys, key); i >= 0 {
			o.values[i] = value // the last of repeated keys wins, as in Python
		} else {
			o.keys = append(o.keys, key)
			o.values = append(o.values, value)
		}
		if !p.take(',') {
			break
		}
	}
	if !p.take('}') {
		return JSON{}, p.fail("expected '}'")
	}
	return JSON{o}, nil
}

func (p *parser) array() (JSON, error) {
	items := []JSON{}
	p.pos++
	if p.take(']') {
		return JSON{items}, nil
	}
	for {
		item, err := p.value()
		if err != nil {
			return JSON{}, err
		}
		items = append(items, item)
		if !p.take(',') {
			break
		}
	}
	if !p.take(']') {
		return JSON{}, p.fail("expected ']'")
	}
	return JSON{items}, nil
}

func (p *parser) string() (string, error) {
	p.pos++ // the opening quote
	var out []byte
	for {
		if p.pos >= len(p.text) {
			return "", p.fail("unterminated string")
		}
		c := p.text[p.pos]
		p.pos++
		if c == '"' {
			return string(out), nil
		}
		if c != '\\' {
			out = append(out, c)
			continue
		}
		if p.pos >= len(p.text) {
			return "", p.fail("unterminated escape")
		}
		e := p.text[p.pos]
		p.pos++
		switch e {
		case 'n':
			out = append(out, '\n')
		case 't':
			out = append(out, '\t')
		case 'r':
			out = append(out, '\r')
		case 'b':
			out = append(out, '\b')
		case 'f':
			out = append(out, '\f')
		case 'u':
			r, err := p.hex4()
			if err != nil {
				return "", err
			}
			if 0xD800 <= r && r < 0xDC00 && p.pos+6 <= len(p.text) && p.text[p.pos] == '\\' && p.text[p.pos+1] == 'u' {
				p.pos += 2
				low, err := p.hex4()
				if err != nil {
					return "", err
				}
				r = 0x10000 + (r-0xD800)<<10 + (low - 0xDC00)
			}
			out = append(out, string(rune(r))...)
		default: // \" \\ \/
			out = append(out, e)
		}
	}
}

func (p *parser) hex4() (int, error) {
	if p.pos+4 > len(p.text) {
		return 0, p.fail("bad \\u escape")
	}
	n, err := strconv.ParseUint(string(p.text[p.pos:p.pos+4]), 16, 32)
	if err != nil {
		return 0, p.fail("bad \\u escape")
	}
	p.pos += 4
	return int(n), nil
}

func (p *parser) number() (JSON, error) {
	start := p.pos
	integral := true
	for p.pos < len(p.text) {
		c := p.text[p.pos]
		if c == '.' || c == 'e' || c == 'E' {
			integral = false
		} else if c != '-' && c != '+' && (c < '0' || c > '9') {
			break
		}
		p.pos++
	}
	token := string(p.text[start:p.pos])
	if token == "" {
		return JSON{}, p.fail("unexpected character")
	}
	if integral {
		if i, err := strconv.ParseInt(token, 10, 64); err == nil {
			return JSON{i}, nil
		}
	}
	f, err := strconv.ParseFloat(token, 64)
	if err != nil {
		return JSON{}, p.fail("bad number " + strconv.Quote(token))
	}
	return JSON{f}, nil
}

// Object is a JSON object whose members keep the order they are given in, for a value passed
// to Tracer.Set: algoviz.Object{{"lo", 0}, {"hi", 7}}. A Go map is written with its keys sorted.
type Object []Field

// Field is one member of an Object.
type Field struct {
	Key   string
	Value any
}
