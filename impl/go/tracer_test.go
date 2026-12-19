package algoviz_test

import (
	"bytes"
	"math"
	"os"
	"path/filepath"
	"runtime"
	"slices"
	"strconv"
	"strings"
	"testing"

	. "algoviz"
)

func spec(t *testing.T, name string) JSON {
	t.Helper()
	text, err := os.ReadFile(filepath.Join("..", "..", "spec", name))
	if err != nil {
		t.Fatal(err)
	}
	value, err := ParseJSON(text)
	if err != nil {
		t.Fatal(err)
	}
	return value
}

func TestPrngVectors(t *testing.T) {
	vectors := spec(t, "prng-vectors.json").Get("vectors").Items()
	if len(vectors) == 0 {
		t.Fatal("no vectors")
	}
	for _, vector := range vectors {
		seed, err := strconv.ParseUint(vector.Get("seed").Str(), 10, 64)
		if err != nil {
			t.Fatal(err)
		}
		a := NewPrng(seed)
		for _, want := range vector.Get("next_u64").Strs() {
			if got := strconv.FormatUint(a.NextU64(), 10); got != want {
				t.Errorf("seed %d: NextU64 = %s, want %s", seed, got, want)
			}
		}
		b := NewPrng(seed)
		for _, want := range vector.Get("next_int_100").Ints() {
			if got := b.NextInt(100); got != want {
				t.Errorf("seed %d: NextInt(100) = %d, want %d", seed, got, want)
			}
		}
		c := NewPrng(seed)
		for _, want := range vector.Get("next_double").Floats() {
			if got := c.NextDouble(); got != want {
				t.Errorf("seed %d: NextDouble = %v, want %v", seed, got, want)
			}
		}
		d := NewPrng(seed)
		items := []int{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}
		Shuffle(d, items)
		if want := vector.Get("shuffle_0_to_9").Ints(); !slices.Equal(items, want) {
			t.Errorf("seed %d: Shuffle = %v, want %v", seed, items, want)
		}
		g := NewPrng(seed)
		for _, want := range vector.Get("next_gaussian").Floats() {
			if got := g.NextGaussian(); got != want {
				t.Errorf("seed %d: NextGaussian = %v, want %v", seed, got, want)
			}
		}
	}
}

func TestJSONRoundTrip(t *testing.T) {
	text := `{"a":[1,-2,3.5,true,false,null],"s":"q\"\\\n\u00e9","o":{"k":1e-7},"big":12345678901234567890}`
	value := MustParseJSON(text)
	if value.Get("a").At(0).Int() != 1 || value.Get("a").At(2).Float() != 3.5 || !value.Get("a").At(5).IsNull() {
		t.Errorf("array members read wrong: %s", value.Get("a"))
	}
	if got := value.Get("s").Str(); got != "q\"\\\né" {
		t.Errorf("string = %q", got)
	}
	if value.Get("o").Get("k").Float() != 1e-7 || !value.Get("missing").IsNull() || value.Has("missing") {
		t.Error("object members read wrong")
	}
	if got := value.Keys(); !slices.Equal(got, []string{"a", "s", "o", "big"}) {
		t.Errorf("keys out of order: %v", got)
	}
	again := MustParseJSON(value.String())
	if again.String() != value.String() {
		t.Errorf("round trip changed %s to %s", value, again)
	}
	if got := value.Get("a").String(); got != `[1,-2,3.5,true,false,null]` {
		t.Errorf("integers must stay integers: %s", got)
	}
	var decoded struct {
		A []any `json:"a"`
		S string
	}
	if err := value.Decode(&decoded); err != nil || decoded.S != "q\"\\\né" || len(decoded.A) != 6 {
		t.Errorf("Decode: %v %+v", err, decoded)
	}
	for _, bad := range []string{"", "[1,", `{"a" 1}`, "tru", `"open`, "[1] 2"} {
		if _, err := ParseJSON([]byte(bad)); err == nil {
			t.Errorf("ParseJSON(%q) should fail", bad)
		}
	}
}

// Numbers are written in the shortest form that reads back the same: whole numbers below 10^16 as
// integers, as C++ and JavaScript write them, and others as Python's repr writes them.
func TestNumberFormat(t *testing.T) {
	tenth := 0.1
	for _, c := range []struct {
		value any
		want  string
	}{
		{3, "3"}, {-7, "-7"}, {3.0, "3"}, {-0.0, "0"}, {math.Copysign(0, -1), "-0"}, {0.25, "0.25"},
		{tenth + 2*tenth, "0.30000000000000004"}, {1e-4, "0.0001"}, {1e-5, "1e-05"}, {1.5e-7, "1.5e-07"},
		{123456789012345.0, "123456789012345"}, {1234567890123456.0, "1234567890123456"}, {123456.5, "123456.5"},
		{1e16, "1e+16"}, {2.6881171418161356e+43, "2.6881171418161356e+43"}, {5e-324, "5e-324"},
		{1.7976931348623157e308, "1.7976931348623157e+308"}, {100.0, "100"}, {-2.5, "-2.5"}, {1e15 + 0.5, "1000000000000000.5"},
		{true, "true"}, {nil, "null"}, {"a\"b\\c\n\t\x01é∞", `"a\"b\\c\n\t\u0001é∞"`},
		{[]int(nil), "[]"}, {[]string{"x"}, `["x"]`}, {[][]float64{{1, 2.5}}, "[[1,2.5]]"},
		{map[string]int{"b": 2, "a": 1}, `{"a":1,"b":2}`}, {Object{{"z", 1}, {"a", []any{nil, "s"}}}, `{"z":1,"a":[null,"s"]}`},
		{[3]int{1, 2, 3}, "[1,2,3]"}, {uint8(7), "7"},
	} {
		if got := written(c.value); got != c.want {
			t.Errorf("%#v is written %s, want %s", c.value, got, c.want)
		}
	}
	refused(t, "NaN", func() { written(math.NaN()) })
	refused(t, "infinity", func() { written(math.Inf(-1)) })
}

// written is how a value is written in a trace: the value of a var event.
func written(value any) string {
	var out bytes.Buffer
	NewTracer(&out).Set("v", value)
	line := out.String()
	start := len(`{"op":"var","name":"v","value":`)
	return line[start:strings.LastIndex(line, `,"line":`)]
}

// here is the line it is called from.
func here() int {
	_, _, line, _ := runtime.Caller(1)
	return line
}

func lines(t *testing.T, out *bytes.Buffer) []JSON {
	t.Helper()
	var events []JSON
	for _, line := range strings.Split(strings.TrimSpace(out.String()), "\n") {
		events = append(events, MustParseJSON(line))
	}
	return events
}

func TestEvents(t *testing.T) {
	var out bytes.Buffer
	tr := NewTracer(&out)
	tr.Header("sorting/x", "small")
	a := tr.Array("a", []int{3, 1, 2})
	less, lessLine := a.Less(1, 0), here()
	if !less {
		t.Error("Less")
	}
	a.Swap(0, 1)
	if !slices.Equal(a.Values(), []int{1, 3, 2}) {
		t.Errorf("Values = %v", a.Values())
	}
	tr.Enter("sort", "lo", 0, "hi", 2)
	tr.Exit()
	events := lines(t, &out)
	if got := events[0].String(); got != `{"trace":1,"topic":"sorting/x","input":"small","lang":"go"}` {
		t.Errorf("header = %s", got)
	}
	if got := events[4].String(); !strings.HasPrefix(got, `{"op":"call","name":"sort","args":{"lo":0,"hi":2},"line":`) {
		t.Errorf("call = %s", got)
	}
	// The line is the line of this file that made the call.
	if got := events[2].Get("line").Int(); got != lessLine {
		t.Errorf("array.compare has line %d, want %d", got, lessLine)
	}
	for _, event := range events[1:] {
		if event.Get("line").Int() <= 0 {
			t.Errorf("no line in %s", event)
		}
	}

	silent := Silent()
	b := silent.Array("b", []int{2, 1})
	b.Swap(0, 1)
	if !slices.Equal(b.Values(), []int{1, 2}) || silent.Enabled() {
		t.Error("a silent tracer must still run the algorithm")
	}
}

func TestPauseAndNeighbourLines(t *testing.T) {
	var out bytes.Buffer
	tr := NewTracer(&out)
	g := tr.Graph("g", MustParseJSON(`{"nodes":[{"label":"A"},{"label":"B"},{"label":"C"}],"edges":[[0,1],[0,2,2.5]]}`))
	var seen []int
	forLine := here() + 1
	for v := range g.Neighbors(0) {
		tr.Note("visit") // each inspection comes just before the body that sees the neighbour
		seen = append(seen, v)
	}
	tr.Pause()
	g.MarkNode(0, "done")
	tr.Resume()
	grid := tr.Grid("m", MustParseJSON(`{"cells":["..","#."]}`))
	for cell := range grid.Neighbors(grid.Cell(0, 0)) {
		seen = append(seen, cell)
		break
	}
	if !slices.Equal(seen, []int{1, 2, 1}) {
		t.Errorf("neighbours = %v", seen)
	}
	var ops []string
	for _, event := range lines(t, &out) {
		ops = append(ops, event.Get("op").Str())
	}
	want := []string{"graph.new", "graph.inspect", "note", "graph.inspect", "note", "grid.new", "grid.inspect"}
	if !slices.Equal(ops, want) {
		t.Errorf("ops = %v, want %v", ops, want)
	}
	events := lines(t, &out)
	if events[1].Get("line").Int() != forLine || events[2].Get("line").Int() != forLine+1 {
		t.Errorf("inspection on line %d, note on %d: want %d and %d", events[1].Get("line").Int(), events[2].Get("line").Int(), forLine, forLine+1)
	}
	if got := events[0].Get("edges").String(); got != "[[0,1,1],[0,2,2.5]]" {
		t.Errorf("edges = %s", got)
	}
}

// record makes the calls behind spec/tracer-vectors.json, as impl/python/tests/test_tracer_extensions.py does.
func record(t *testing.T, tr *Tracer) {
	g := tr.EmptyGraph("history", true, "layers")
	a := g.AddNode("A")
	b := g.AddNodeAt("B", 0.5, 0.25)
	g.AddEdge(a, b)
	c := g.AddNode("C")
	g.AddEdge(b, c, 2.5)
	g.AddEdge(a, c)
	g.RemoveEdge(a, b)
	if g.Size() != 3 || !slices.Equal(g.Edges(), []Edge{{1, 2, 2.5}, {0, 2, 1}}) {
		t.Errorf("edges = %v", g.Edges())
	}
	var next []int
	for v := range g.Neighbors(a) {
		next = append(next, v)
	}
	if !slices.Equal(next, []int{2}) {
		t.Errorf("neighbours = %v", next)
	}

	h := tr.Graph("h", MustParseJSON(`{"directed":false,"nodes":[{"label":"X"},{"label":"Y"}],"edges":[[0,1]]}`), "layers-down")
	h.RemoveEdge(1, 0)
	if len(h.Edges()) != 0 {
		t.Error("edge not removed")
	}

	chart := tr.Plot("chart", []string{"cost", "queue"}, "step", "size", LogY(), YRange(1, 1000), Steps("queue"))
	chart.Add("queue", 1, 4)
	chart.Reference("budget", 250.5)
	chart.ClearReference("budget")

	plane := tr.Plane("region", MustParseJSON(`{"x_min":0,"x_max":1,"y_min":0,"y_max":1}`))
	plane.SetFieldScale(2, 2, func(x, y float64) float64 { return x + y }, false, 0, 4)
	plane.FilledPath("box", [][2]float64{{0.25, 0.25}, {0.75, 0.25}, {0.75, 0.75}}, "tree")

	q := tr.SymbolQueue("ready")
	q.Push("P1")
	q.Push("P2")
	if q.Pop() != "P1" {
		t.Error("queue order")
	}
	words := tr.SymbolList("words")
	words.Append("cat")
	jobs := tr.SymbolPriorityQueue("jobs")
	jobs.Push("b", 2)
	jobs.Push("a", 2)
	jobs.Push("c", 1)
	if jobs.Pop() != "c" || jobs.Pop() != "a" {
		t.Error("priority order")
	}

	counts := tr.LabelledArray("counts", []int{3, 0, 2}, []string{"a", "b", "c"})
	counts.Swap(0, 2)
}

// canonical keeps key order and compares numbers as numbers.
func canonical(j JSON) any {
	switch {
	case j.IsNumber():
		return j.Float()
	case j.IsString():
		return j.Str()
	case j.IsArray():
		var out []any
		for _, item := range j.Items() {
			out = append(out, canonical(item))
		}
		return append(out, "]")
	case j.IsObject():
		var out []any
		for _, key := range j.Keys() {
			if key != "line" {
				out = append(out, key, canonical(j.Get(key)))
			}
		}
		return append(out, "}")
	case j.IsNull():
		return nil
	}
	return j.Bool()
}

func TestExtensionsMatchSharedVectors(t *testing.T) {
	var out bytes.Buffer
	record(t, NewTracer(&out))
	got := lines(t, &out)
	want := spec(t, "tracer-vectors.json").Get("events").Items()
	if len(got) != len(want) {
		t.Fatalf("%d events, want %d", len(got), len(want))
	}
	for i := range want {
		if got[i].Get("line").Int() <= 0 {
			t.Errorf("event %d has no line", i)
		}
		if a, b := canonical(got[i]), canonical(want[i]); !equalAny(a, b) {
			t.Errorf("event %d:\n got  %s\n want %s", i, got[i], want[i])
		}
	}
}

func equalAny(a, b any) bool {
	as, aok := a.([]any)
	bs, bok := b.([]any)
	if aok || bok {
		return aok && bok && slices.EqualFunc(as, bs, equalAny)
	}
	return a == b
}

func TestExistingCallsAreUnchanged(t *testing.T) {
	var out bytes.Buffer
	tr := NewTracer(&out)
	tr.Array("a", []int{1, 2})
	tr.Graph("g", MustParseJSON(`{"nodes":[{"label":"A"}],"edges":[]}`))
	tr.Plot("p", []string{"s"}, nil, nil)
	plane := tr.Plane("q", MustParseJSON(`{"x_min":0,"x_max":1,"y_min":0,"y_max":1}`))
	plane.SetField(2, 2, func(x, y float64) float64 { return x }, false)
	plane.Path("l", [][2]float64{{0, 0}, {1, 1}}, false, nil)
	want := [][]string{
		{"op", "id", "values", "line"},
		{"op", "id", "directed", "nodes", "edges", "line"},
		{"op", "id", "series", "x_label", "y_label", "line"},
		{"op", "id", "x_min", "x_max", "y_min", "y_max", "x_label", "y_label", "line"},
		{"op", "id", "cols", "rows", "values", "relief", "line"},
		{"op", "id", "name", "points", "closed", "state", "line"},
	}
	for i, event := range lines(t, &out) {
		if !slices.Equal(event.Keys(), want[i]) {
			t.Errorf("event %d has keys %v, want %v", i, event.Keys(), want[i])
		}
	}
}

func refused(t *testing.T, what string, f func()) {
	t.Helper()
	defer func() {
		if recover() == nil {
			t.Errorf("%s should panic", what)
		}
	}()
	f()
}

func TestMisuseIsRefused(t *testing.T) {
	tr := Silent()
	refused(t, "a label per element", func() { tr.LabelledArray("a", []int{1, 2}, []string{"x"}) })
	refused(t, "an unknown step series", func() { tr.Plot("p", []string{"s"}, nil, nil, Steps("t")) })
	g := tr.EmptyGraph("g", false)
	g.AddNode("A")
	refused(t, "removing a missing edge", func() { g.RemoveEdge(0, 0) })
	refused(t, "a label that is not a string", func() { tr.Plot("p", nil, 3, nil) })
	table := tr.Table("t", []string{"a"}, []string{"x"})
	refused(t, "a row without a label", func() { table.AddRow() })
	var out bytes.Buffer
	loud := NewTracer(&out)
	loud.Array("same", []int{1})
	refused(t, "an id used for two kinds", func() { loud.Text("same", "abc") })
}

// The structures not covered above, each event checked whole.
func TestStructures(t *testing.T) {
	var out bytes.Buffer
	tr := NewTracer(&out)
	tr.Legend("done", "Alive")
	tr.Set("k", 3)
	tr.Set("k", nil)
	dp := tr.Table("dp", []string{"", "a"}, []string{"", "b"})
	dp.Set(1, 1, 4)
	dp.SetReal(0, 1, 0.5)
	dp.SetText(0, 0, "∞")
	dp.Clear(1, 1)
	if dp.AddRow("c") != 2 || dp.Rows() != 3 || dp.Get(1, 1) != 0 || dp.GetReal(0, 1) != 0.5 {
		t.Error("table")
	}
	m := tr.Grid("map", MustParseJSON(`{"values":[[1,null],[2.5,4]]}`))
	if m.Value(1, 0) != 2 || m.RealValue(1, 0) != 2.5 || m.AddRow() != 2 {
		t.Error("grid values")
	}
	nodes := tr.Nodes("tree", "tree")
	root := nodes.Create(5)
	leaf := nodes.Create(3, "three")
	root.SetLeft(leaf)
	if root.Left() != leaf || root.Right() != nil || root.Value() != 5 {
		t.Error("links")
	}
	nodes.Pointer("cur", nil)
	btree := nodes.CreateKeys([]int{10, 20})
	btree.SetChildren([]*Node{root, leaf})
	if btree.Key(1) != 20 || btree.ChildAt(1) != leaf {
		t.Error("keys")
	}
	nodes.Free(leaf)
	buckets := tr.Buckets("table", 2, "x", "y")
	buckets.PutValueLabelled(1, 7, 70, "seven")
	buckets.Put(0, 4)
	if buckets.Key(1, 0) != 7 || buckets.Value(1, 0) != 70 || buckets.Size(0) != 1 {
		t.Error("buckets")
	}
	text := tr.Text("s", "abc")
	text.Set(1, 'X')
	text.Insert(0, ">")
	text.Remove(3, 1)
	if text.String() != ">aX" || !text.Equal(1, text, 1) {
		t.Errorf("text = %q", text.String())
	}
	pegs := tr.Pegs("towers", []string{"A", "B", "C"}, 2)
	pegs.Move(0, 2)
	refused(t, "a disc on a smaller one", func() { pegs.Move(0, 2) })
	net := tr.Net("n", []int{2, 1}, []string{"x", "y"}, nil)
	net.SetWeights(1, [][]float64{{0.5, -1}}, []float64{0})
	pq := tr.PriorityQueue("pq", "g")
	pq.Push(3, 1)
	pq.Push(2, 1)
	if pq.Pop() != 2 || pq.Len() != 1 {
		t.Error("priority queue")
	}
	want := []string{
		`{"op":"legend","state":"done","name":"Alive"}`,
		`{"op":"var","name":"k","value":3}`,
		`{"op":"var","name":"k","value":null}`,
		`{"op":"grid.new","id":"dp","rows":2,"cols":2,"walls":[],"values":null,"row_labels":["","a"],"col_labels":["","b"]}`,
		`{"op":"grid.set","id":"dp","r":1,"c":1,"value":4}`,
		`{"op":"grid.set","id":"dp","r":0,"c":1,"value":0.5}`,
		`{"op":"grid.text","id":"dp","r":0,"c":0,"text":"∞"}`,
		`{"op":"grid.set","id":"dp","r":1,"c":1,"value":null}`,
		`{"op":"grid.add_row","id":"dp","label":"c"}`,
		`{"op":"grid.get","id":"dp","r":1,"c":1}`,
		`{"op":"grid.get","id":"dp","r":0,"c":1}`,
		`{"op":"grid.new","id":"map","rows":2,"cols":2,"walls":[],"values":[[1,null],[2.5,4]],"row_labels":null,"col_labels":null}`,
		`{"op":"grid.add_row","id":"map","label":null}`,
		`{"op":"nodes.new","id":"tree","layout":"tree"}`,
		`{"op":"nodes.add","id":"tree","node":0,"value":5,"label":null}`,
		`{"op":"nodes.add","id":"tree","node":1,"value":3,"label":"three"}`,
		`{"op":"nodes.link","id":"tree","node":0,"field":"left","to":1}`,
		`{"op":"nodes.read","id":"tree","node":0}`,
		`{"op":"nodes.pointer","id":"tree","name":"cur","node":null}`,
		`{"op":"nodes.add","id":"tree","node":2,"keys":[10,20]}`,
		`{"op":"nodes.children","id":"tree","node":2,"children":[0,1]}`,
		`{"op":"nodes.read","id":"tree","node":2,"i":1}`,
		`{"op":"nodes.free","id":"tree","node":1}`,
		`{"op":"buckets.new","id":"table","count":2,"labels":["x","y"]}`,
		`{"op":"buckets.put","id":"table","bucket":1,"key":7,"value":70,"label":"seven"}`,
		`{"op":"buckets.put","id":"table","bucket":0,"key":4,"value":null,"label":null}`,
		`{"op":"buckets.read","id":"table","bucket":1,"i":0}`,
		`{"op":"text.new","id":"s","text":"abc"}`,
		`{"op":"text.splice","id":"s","i":1,"count":1,"text":"X"}`,
		`{"op":"text.splice","id":"s","i":0,"count":0,"text":">"}`,
		`{"op":"text.splice","id":"s","i":3,"count":1,"text":""}`,
		`{"op":"text.compare","id":"s","i":1,"other":"s","j":1}`,
		`{"op":"pegs.new","id":"towers","pegs":["A","B","C"],"discs":2}`,
		`{"op":"pegs.move","id":"towers","from":0,"to":2}`,
		`{"op":"net.new","id":"n","layers":[2,1],"inputs":["x","y"],"outputs":null}`,
		`{"op":"net.weights","id":"n","layer":1,"weights":[[0.5,-1]],"biases":[0]}`,
		`{"op":"seq.new","id":"pq","kind":"priority","of":"g"}`,
		`{"op":"seq.insert","id":"pq","i":0,"value":3,"priority":1}`,
		`{"op":"seq.insert","id":"pq","i":0,"value":2,"priority":1}`,
		`{"op":"seq.pop_front","id":"pq"}`,
	}
	got := strings.Split(strings.TrimSpace(out.String()), "\n")
	if len(got) != len(want) {
		t.Fatalf("%d events, want %d:\n%s", len(got), len(want), out.String())
	}
	for i := range want {
		line := got[i][:strings.LastIndex(got[i], `,"line":`)] + "}"
		if line != want[i] {
			t.Errorf("event %d:\n got  %s\n want %s", i, line, want[i])
		}
	}
}
