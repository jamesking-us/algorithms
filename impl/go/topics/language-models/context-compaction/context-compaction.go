// Context compaction: a conversation fills a context window one turn at a time. Nothing is done
// until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
// replaced by a short summary; or only the stale tool results are cleared (context editing).
//
// No language model runs here. The summary is a stand-in: scriptedSummary keeps the turns the
// script flags as decisions, one short line each, and forgets the rest.
package contextcompaction

import (
	"strconv"

	"algoviz"
)

// turn is one turn of the script. decision is the text of the decision it records, if hasDecision.
type turn struct {
	kind        string
	tokens      int
	decision    string
	hasDecision bool
}

// scriptedSummary is the stand-in for a model writing a summary: one line of lineTokens tokens per decision kept.
func scriptedSummary(decisions []int, lineTokens int) int {
	return lineTokens * len(decisions)
}

// context is what the model would be sent: one slot per turn, holding the tokens that turn still costs.
type context struct {
	t           *algoviz.Tracer
	turns       []turn
	window      int // the most tokens the model can be sent
	threshold   int // compact when the context passes this
	keepRecent  int // the newest turns are never compacted
	lineTokens  int
	placeholder int // what a cleared tool result still costs
	slots       *algoviz.Array
	held        []int   // tokens each slot holds now
	remembers   [][]int // the decisions each slot still carries
	oldest      int     // every slot before this one is empty
	folded      int     // the last slot a summary has replaced
	total       int
	lost        int // decisions no longer anywhere in the context
}

func newContext(input algoviz.JSON, t *algoviz.Tracer) *context {
	c := &context{t: t, folded: -1}
	for _, item := range input.Get("turns").Items() {
		tn := turn{kind: item.Get("kind").Str(), tokens: item.Get("tokens").Int()}
		if item.Has("decision") {
			tn.decision = item.Get("decision").Str()
			tn.hasDecision = true
		}
		c.turns = append(c.turns, tn)
	}
	c.window = input.Get("window").Int()
	c.threshold = input.Get("threshold").Int()
	c.keepRecent = input.Get("keep_recent").Int()
	c.lineTokens = input.Get("summary_line_tokens").Int()
	c.placeholder = input.Get("placeholder_tokens").Int()
	n := len(c.turns)
	c.slots = t.Array("context", make([]int, n))
	c.slots.Extent(0, n)
	c.held = make([]int, n)
	c.remembers = make([][]int, n)
	return c
}

// add: turn i joins the context.
func (c *context) add(i int) {
	tn := c.turns[i]
	c.held[i] = tn.tokens
	c.total += tn.tokens
	c.slots.Set(i, tn.tokens)
	if tn.hasDecision {
		c.remembers[i] = append(c.remembers[i], i)
		c.slots.Mark(i, "done")
	} else if tn.kind == "tool" {
		c.slots.Mark(i, "visited")
	}
}

// empty cuts slot j down to keep tokens.
func (c *context) empty(j, keep int) {
	c.total -= c.held[j] - keep
	c.held[j] = keep
	c.slots.Set(j, keep)
	c.slots.Mark(j, "rejected")
}

// forget: the decisions slot j carried are gone from the context.
func (c *context) forget(j int) {
	for _, d := range c.remembers[j] {
		c.lost++
		c.t.Note("Lost with turn " + strconv.Itoa(d) + ": \"" + c.turns[d].decision + "\"")
	}
	c.remembers[j] = nil
}

// summarise replaces everything older than the last keepRecent turns by one summary block.
func (c *context) summarise(i int) bool {
	cut := i - c.keepRecent // the last slot to fold into the summary
	if cut <= c.folded {
		return false
	}
	before := c.total
	var decisions []int
	for j := c.oldest; j <= cut; j++ {
		decisions = append(decisions, c.remembers[j]...)
		c.remembers[j] = nil
		if c.held[j] > 0 {
			c.empty(j, 0)
		}
	}
	size := scriptedSummary(decisions, c.lineTokens)
	if size > 0 {
		c.held[cut] = size
		c.total += size
		c.remembers[cut] = decisions
		c.slots.Set(cut, size)
		c.slots.Mark(cut, "target")
	}
	c.oldest = cut
	c.folded = cut
	c.t.Note("Over the threshold at " + strconv.Itoa(before) + " tokens: everything up to turn " + strconv.Itoa(cut) +
		" is replaced by a summary block of " + strconv.Itoa(size) + " tokens. Context is now " + strconv.Itoa(c.total))
	return true
}

// clearToolResults is context editing: cut every tool result older than the last keepRecent turns down to a
// placeholder.
func (c *context) clearToolResults(i int) bool {
	before := c.total
	for j := c.oldest; j <= i-c.keepRecent; j++ {
		if c.turns[j].kind == "tool" && c.held[j] > c.placeholder {
			c.empty(j, c.placeholder)
			c.forget(j)
		}
	}
	if c.total == before {
		return false
	}
	c.t.Note("Over the threshold at " + strconv.Itoa(before) + " tokens: old tool results are cleared, the conversation " +
		"stays. Context is now " + strconv.Itoa(c.total))
	return true
}

// truncate: the window is full, so the oldest slots fall out until the rest fits.
func (c *context) truncate(i int) bool {
	if c.total <= c.window {
		return false
	}
	before := c.total
	for c.total > c.window && c.oldest < i {
		if c.held[c.oldest] > 0 {
			c.empty(c.oldest, 0)
		}
		c.forget(c.oldest)
		c.oldest++
	}
	c.t.Note(strconv.Itoa(before) + " tokens do not fit the window of " + strconv.Itoa(c.window) +
		": the oldest turns are dropped. Context is now " + strconv.Itoa(c.total))
	return true
}

// converse plays the scripted conversation through the context window with the input's strategy.
func converse(input algoviz.JSON, t *algoviz.Tracer) *context {
	strategy := input.Get("strategy").Str()
	c := newContext(input, t)
	series := []string{"context", "threshold", "window"}
	if strategy == "none" {
		series = []string{"context", "window"}
	}
	chart := t.Plot("context size", series, "turn", "tokens")
	decisions := 0
	for i := 0; i < len(c.turns); i++ {
		c.add(i)
		isDecision := c.turns[i].hasDecision
		if isDecision {
			decisions++
		}
		chart.Add("context", float64(i), float64(c.total))
		if strategy != "none" {
			chart.Add("threshold", float64(i), float64(c.threshold))
		}
		chart.Add("window", float64(i), float64(c.window))
		changed := false
		if strategy == "summarise" && c.total > c.threshold {
			changed = c.summarise(i)
		} else if strategy == "clear-tool-results" && c.total > c.threshold {
			changed = c.clearToolResults(i)
		}
		if c.truncate(i) {
			changed = true
		}
		if changed {
			chart.Add("context", float64(i)+0.5, float64(c.total))
		}
		t.Set("context tokens", c.total)
		if isDecision || changed {
			t.Set("decisions kept", strconv.Itoa(decisions-c.lost)+" of "+strconv.Itoa(decisions))
		}
	}
	return c
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Tool result")
	t.Legend("done", "Decision")
	t.Legend("target", "Summary")
	t.Legend("rejected", "Cleared or dropped")
	converse(input, t)
}
