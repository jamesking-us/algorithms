// Package algoviz is the Go tracer library.
//
// A Tracer writes trace events (spec/trace-v1.md) to a stream. Algorithms never build events
// by hand: they use the traced structures that the Tracer makes (t.Array, t.Graph, t.Queue,
// ...), which behave like ordinary containers and record what is done to them. Every event
// carries the line of the topic's own source file that caused it, found by walking up the call
// stack to the first function outside this package.
//
// A topic lives in its own package under topics/ and exports one function,
//
//	func Run(input algoviz.JSON, t *algoviz.Tracer)
//
// which the runner finds through the generated registry (see docs/lang-go.md).
package algoviz

import (
	"fmt"
	"io"
	"runtime"
	"strconv"
	"strings"
)

// Tracer records events. Make one with NewTracer, or Silent for one that records nothing.
type Tracer struct {
	out    io.Writer
	paused bool
	kinds  map[string]string // the kind of structure each id names
	buf    []byte
	err    error
}

// NewTracer writes events to out, one JSON object per line. Each event is one Write call, so
// give it a bufio.Writer when writing to a file. A nil out records nothing.
func NewTracer(out io.Writer) *Tracer {
	return &Tracer{out: out, kinds: map[string]string{}}
}

// Silent returns a tracer that records nothing, for running a topic's algorithm in tests.
func Silent() *Tracer { return NewTracer(nil) }

// Enabled reports whether the tracer records anything.
func (t *Tracer) Enabled() bool { return t.out != nil }

// Err returns the first error from writing, if any.
func (t *Tracer) Err() error { return t.err }

// Pause stops recording until Resume. The algorithm runs on; its steps are just not shown.
func (t *Tracer) Pause() { t.paused = true }

// Resume starts recording again after Pause.
func (t *Tracer) Resume() { t.paused = false }

// Note shows a caption.
func (t *Tracer) Note(text string) { t.emit("note", "text", text) }

// Legend calls a mark state by another name in the legend and captions, e.g. "done" -> "Alive".
func (t *Tracer) Legend(state, name string) { t.emit("legend", "state", state, "name", name) }

// Set shows a named variable. A nil value removes it. The value may be a number, a string, a
// bool, a slice or an Object.
func (t *Tracer) Set(name string, value any) { t.emit("var", "name", name, "value", value) }

// Enter pushes a frame on the displayed call stack. args are names and values in turn:
// t.Enter("sort", "lo", lo, "hi", hi).
func (t *Tracer) Enter(name string, args ...any) {
	t.emit("call", "name", name, "args", pairs(args))
}

// Exit pops the top frame of the displayed call stack.
func (t *Tracer) Exit() { t.emit("return") }

// Header writes the first line of a trace.
func (t *Tracer) Header(topic, input string) {
	if t.out == nil {
		return
	}
	b := append(t.buf[:0], `{"trace":1,"topic":`...)
	b = appendString(b, topic)
	b = append(b, `,"input":`...)
	b = appendString(b, input)
	b = append(b, `,"lang":"go"}`+"\n"...)
	t.write(b)
}

// pairs turns alternating names and values into an Object.
func pairs(args []any) Object {
	if len(args)%2 != 0 {
		panic("Enter needs a value for every name")
	}
	o := make(Object, 0, len(args)/2)
	for i := 0; i < len(args); i += 2 {
		key, ok := args[i].(string)
		if !ok {
			panic(fmt.Sprintf("Enter: argument %d should be a name, not %v", i, args[i]))
		}
		o = append(o, Field{key, args[i+1]})
	}
	return o
}

// claim records that id names a structure of this kind. The player draws one view per id, so a
// second kind of structure under the same id would replace the first on screen.
func (t *Tracer) claim(id, kind string) {
	if t.out == nil {
		return
	}
	if had, ok := t.kinds[id]; ok && had != kind {
		panic(fmt.Sprintf("id %q is already used by a %s", id, had))
	}
	t.kinds[id] = kind
}

// emit writes one event: the op, then the fields given as alternating names and values, then
// the line of the topic's source that made the call.
func (t *Tracer) emit(op string, fields ...any) {
	if t.out == nil || t.paused {
		return
	}
	t.emitAt(callerLine(), op, fields...)
}

// emitAt is emit with the line given, for events made inside an iterator: Go attributes the
// iterator's frame to the loop body rather than to the for statement, so Neighbors notes the
// line it is called from, the for line, and its inspections use that.
func (t *Tracer) emitAt(line int, op string, fields ...any) {
	if t.out == nil || t.paused {
		return
	}
	b := append(t.buf[:0], `{"op":`...)
	b = appendString(b, op)
	for i := 0; i < len(fields); i += 2 {
		b = append(b, ',')
		b = appendString(b, fields[i].(string))
		b = append(b, ':')
		b = appendValue(b, fields[i+1])
	}
	b = append(b, `,"line":`...)
	b = strconv.AppendInt(b, int64(line), 10)
	b = append(b, '}', '\n')
	t.write(b)
}

// line is the line of the topic's call, or 0 when nothing is recorded.
func (t *Tracer) line() int {
	if t.out == nil {
		return 0
	}
	return callerLine()
}

func (t *Tracer) write(b []byte) {
	t.buf = b
	if t.err != nil {
		return
	}
	if _, err := t.out.Write(b); err != nil {
		t.err = err
	}
}

// callerLine is the line of the nearest caller outside this package: the topic's own call.
func callerLine() int {
	var pcs [24]uintptr
	n := runtime.Callers(1, pcs[:])
	frames := runtime.CallersFrames(pcs[:n])
	for {
		frame, more := frames.Next()
		if !strings.HasPrefix(frame.Function, "algoviz.") {
			return frame.Line
		}
		if !more {
			return 0
		}
	}
}

// optional returns the one optional argument given, or the default.
func optional[T any](what string, given []T, otherwise T) T {
	switch len(given) {
	case 0:
		return otherwise
	case 1:
		return given[0]
	}
	panic(fmt.Sprintf("%s takes at most one optional argument", what))
}

// nullableString checks a value that is a string or nil (null).
func nullableString(what string, value any) any {
	switch value.(type) {
	case nil, string:
		return value
	}
	panic(fmt.Sprintf("%s must be a string or nil, not %T", what, value))
}
