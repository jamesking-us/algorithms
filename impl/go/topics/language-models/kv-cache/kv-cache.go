// The key-value cache: a model writes one token at a time, and every new token attends to all the
// tokens before it through their keys and values. Without a cache each step computes the keys and
// values of the whole prefix again; with it, each step computes one new row and reuses the rest.
// A request that shares only the start of an earlier one keeps the rows up to the first difference.
//
// The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
// the cache is real, the text it writes means nothing.
package kvcache

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// The columns of both tables; the colour of a row's token cell is the row's state.
const (
	tokenCol = 0
	k1Col    = 1
	k2Col    = 2
	v1Col    = 3
	v2Col    = 4
)

var columns = []string{"token", "k1", "k2", "v1", "v2"}

// times multiplies a matrix by a vector.
func times(matrix [][]int, vector []int) []int {
	out := make([]int, len(matrix))
	for r := range matrix {
		for c := range vector {
			out[r] += matrix[r][c] * vector[c]
		}
	}
	return out
}

// model is one attention head. A position's input is the sum of the embeddings up to it: a stand-in for
// the layers below, in which every position has already taken in the tokens before it.
type model struct {
	tokens      []string
	embedding   [][]int // one vector per token
	query       [][]int
	key         [][]int
	value       [][]int
	unembedding [][]int // one vector per token
}

func newModel(spec algoviz.JSON) *model {
	return &model{
		tokens:      spec.Get("vocabulary").Strs(),
		embedding:   matrix(spec.Get("embedding")),
		query:       matrix(spec.Get("query")),
		key:         matrix(spec.Get("key")),
		value:       matrix(spec.Get("value")),
		unembedding: matrix(spec.Get("unembedding")),
	}
}

func matrix(rows algoviz.JSON) [][]int {
	var m [][]int
	for _, row := range rows.Items() {
		m = append(m, row.Ints())
	}
	return m
}

// state is the input vector of a position: the one before it plus this token's embedding.
func (m *model) state(before []int, token string) []int {
	e := m.embedding[slices.Index(m.tokens, token)]
	state := slices.Clone(e)
	if before != nil {
		for c := range e {
			state[c] += before[c]
		}
	}
	return state
}

// nextToken attends from the last position over every key, mixes the values and picks the best-scoring token.
func (m *model) nextToken(state []int, keys, values [][]int) string {
	q := times(m.query, state)
	scores := make([]int, len(keys))
	for j := range scores {
		scores[j] = q[0]*keys[j][0] + q[1]*keys[j][1]
	}
	largest := scores[0]
	for _, score := range scores {
		largest = max(largest, score)
	}
	weights := make([]float64, len(scores))
	for j := range scores {
		weights[j] = fmath.Exp(float64(scores[j] - largest))
	}
	total := 0.0
	for _, w := range weights {
		total += w
	}
	mixed := []float64{0.0, 0.0}
	for j := range values {
		mixed[0] += weights[j] / total * float64(values[j][0])
		mixed[1] += weights[j] / total * float64(values[j][1])
	}
	best := 0
	bestScore := 0.0
	for i := range m.tokens {
		score := float64(m.unembedding[i][0])*mixed[0] + float64(m.unembedding[i][1])*mixed[1]
		if i == 0 || score > bestScore {
			best = i
			bestScore = score
		}
	}
	return m.tokens[best]
}

// meter counts the key-value rows one way of generating computes: per step on the chart, and in all.
type meter struct {
	name  string
	chart *algoviz.Plot
	t     *algoviz.Tracer
	steps int
	total int
}

func (m *meter) step(rows int) {
	m.steps++
	m.total += rows
	m.chart.Add(m.name, float64(m.steps), float64(rows))
	m.t.Set("rows computed "+m.name, m.total)
}

// write shows a freshly computed key and value.
func write(table *algoviz.Grid, row int, key, value []int) {
	table.Set(row, k1Col, key[0])
	table.Set(row, k2Col, key[1])
	table.Set(row, v1Col, value[0])
	table.Set(row, v2Col, value[1])
}

// generateUncached writes count tokens after the prompt, running the model over the whole text again at every
// step. The table may be nil.
func generateUncached(m *model, prompt []string, count int, table *algoviz.Grid, meter *meter) []string {
	text := slices.Clone(prompt)
	marked := 0 // rows already coloured as computed: here every row is computed again at every step
	if table != nil {
		for _, token := range text {
			row := table.AddRow(strconv.Itoa(table.Rows() + 1))
			table.SetText(row, tokenCol, token)
		}
	}
	for step := 0; step < count; step++ {
		var state []int
		var keys, values [][]int
		for j := 0; j < len(text); j++ {
			state = m.state(state, text[j])
			keys = append(keys, times(m.key, state))
			values = append(values, times(m.value, state))
			if table != nil {
				write(table, j, keys[j], values[j])
				if j >= marked {
					table.Mark(j, tokenCol, "frontier")
					marked = j + 1
				}
			}
		}
		meter.step(len(text))
		token := m.nextToken(state, keys, values)
		text = append(text, token)
		if table != nil {
			row := table.AddRow(strconv.Itoa(table.Rows() + 1))
			table.SetText(row, tokenCol, token)
		}
	}
	return text
}

// cache holds the keys and values of the text so far, one row per token, kept between steps and between requests.
type cache struct {
	table  *algoviz.Grid
	text   []string // the tokens the rows belong to
	states [][]int  // each position's input vector: what the layers below would cache
	keys   [][]int
	values [][]int
	fresh  []int // the rows computed in the latest step
	filled int   // how many rows of the table show a key and a value
}

// settle: the rows computed in the latest step are from now on rows that are reused.
func (c *cache) settle() {
	for _, row := range c.fresh {
		c.table.Mark(row, tokenCol, "done")
	}
	c.fresh = c.fresh[:0]
}

// keepPrefix keeps the rows of the longest prefix shared with the new prompt and throws the rest away: every
// later row was computed from a token that is no longer there. Returns the number of rows kept.
func (c *cache) keepPrefix(prompt []string) int {
	kept := 0
	for kept < len(prompt) && kept < len(c.text) && prompt[kept] == c.text[kept] {
		kept++
	}
	c.settle()
	for row := kept; row < c.table.Rows(); row++ {
		computed := row < c.filled
		if computed || row >= len(prompt) { // a row with nothing computed that the prompt overwrites needs no mark
			c.table.Mark(row, tokenCol, "rejected")
		}
		if computed {
			for _, col := range []int{k1Col, k2Col, v1Col, v2Col} {
				c.table.Clear(row, col)
			}
		}
	}
	c.filled = min(c.filled, kept)
	c.text = c.text[:kept]
	c.states = c.states[:kept]
	c.keys = c.keys[:kept]
	c.values = c.values[:kept]
	return kept
}

// show puts a token in the table, in a new row or in a row that was thrown away. Its key and value are not
// computed yet.
func (c *cache) show(row int, token string) {
	if row == c.table.Rows() {
		c.table.AddRow(strconv.Itoa(row + 1))
	} else {
		c.table.Mark(row, tokenCol, "idle")
	}
	c.table.SetText(row, tokenCol, token)
}

// append computes the key and value of one more token. Nothing already stored is touched.
func (c *cache) append(m *model, token string) {
	row := len(c.text)
	var before []int
	if row > 0 {
		before = c.states[row-1]
	}
	state := m.state(before, token)
	c.text = append(c.text, token)
	c.states = append(c.states, state)
	c.keys = append(c.keys, times(m.key, state))
	c.values = append(c.values, times(m.value, state))
	write(c.table, row, c.keys[row], c.values[row])
	c.filled = row + 1
	c.table.Mark(row, tokenCol, "frontier")
	c.fresh = append(c.fresh, row)
}

// generateCached writes count tokens after the prompt, computing only the rows the cache does not hold.
func generateCached(m *model, prompt []string, count int, c *cache, meter *meter) []string {
	kept := c.keepPrefix(prompt)
	text := slices.Clone(prompt)
	for row := kept; row < len(text); row++ {
		c.show(row, text[row])
	}
	for step := 0; step < count; step++ {
		c.settle()
		computed := 0
		for len(c.text) < len(text) {
			c.append(m, text[len(c.text)])
			computed++
		}
		meter.step(computed)
		token := m.nextToken(c.states[len(c.states)-1], c.keys, c.values)
		text = append(text, token)
		c.show(len(text)-1, token)
	}
	return text
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Computed in this step")
	t.Legend("done", "Reused from the cache")
	t.Legend("rejected", "Thrown away")
	m := newModel(input.Get("model"))
	chart := t.Plot("work per step", []string{"without cache", "with cache"}, "step", "rows computed")
	var recomputed *algoviz.Grid
	if input.Get("show_uncached").Bool() {
		recomputed = t.Table("recomputed", []string{}, columns)
	}
	c := &cache{table: t.Table("cache", []string{}, columns)}
	plain := &meter{name: "without cache", chart: chart, t: t}
	cached := &meter{name: "with cache", chart: chart, t: t}
	requests := input.Get("requests").Items()
	for r := 0; r < len(requests); r++ {
		prompt := strings.Fields(requests[r].Get("prompt").Str())
		count := requests[r].Get("generate").Int()
		if len(requests) > 1 {
			t.Set("request", r+1)
		}
		// Only the first request's uncached run is drawn; later ones are run just to count their work.
		plainBefore := plain.total
		cachedBefore := cached.total
		var drawn *algoviz.Grid
		if r == 0 {
			drawn = recomputed
		}
		expected := generateUncached(m, prompt, count, drawn, plain)
		text := generateCached(m, prompt, count, c, cached)
		same := "a different text"
		if slices.Equal(text, expected) {
			same = "the same text"
		}
		t.Note("Request " + strconv.Itoa(r+1) + ": \"" + strings.Join(text[len(prompt):], " ") + "\" after \"" +
			strings.Join(prompt, " ") + "\". With the cache: " + same + ", " + strconv.Itoa(cached.total-cachedBefore) +
			" rows computed instead of " + strconv.Itoa(plain.total-plainBefore))
	}
}
