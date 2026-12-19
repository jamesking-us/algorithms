// Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
// context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
// out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
// sender's taint to the receiver. A call that would give one context all three flags is blocked.
package lethaltrifecta

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	private   = 1 // the three flags, as bits
	untrusted = 2
	external  = 4
	all       = private | untrusted | external
)

var taintState = []string{"visited", "target", "frontier", "pivot"} // taint 0, private, untrusted, both
var flagState = []string{"target", "frontier", "tree"}              // how to mark each column of the table

type context struct {
	name  string
	tools []string
}

// step is one step of the session. gives is the flag the tool's label stands for: 0 for a reply or no label.
type step struct {
	by    int
	to    int
	tool  string
	reply bool
	gives int
}

func bit(label string) int {
	switch label {
	case "private":
		return private
	case "untrusted":
		return untrusted
	case "external":
		return external
	default:
		return 0
	}
}

func number(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

// sessionGraph is the data-flow picture: one node per context along the bottom, one per step along the top.
// A send draws data out of its caller's context, a read delivers its result into a context, a reply does both.
func sessionGraph(contexts []context, steps []step) algoviz.JSON {
	var nodes, edges []string
	for j := 0; j < len(contexts); j++ {
		x := float64(j+1) / float64(len(contexts)+1)
		nodes = append(nodes, "{\"label\": \""+contexts[j].name+"\", \"x\": "+number(x)+", \"y\": 0.8}")
	}
	for i := 0; i < len(steps); i++ {
		s := steps[i]
		node := len(contexts) + i
		x := float64(i+1) / float64(len(steps)+1)
		nodes = append(nodes, "{\"label\": \""+strconv.Itoa(i+1)+" "+s.tool+"\", \"x\": "+number(x)+", \"y\": 0.2}")
		if s.reply || s.gives == external {
			edges = append(edges, "["+strconv.Itoa(s.by)+", "+strconv.Itoa(node)+"]")
		}
		if s.reply || s.gives != external {
			edges = append(edges, "["+strconv.Itoa(node)+", "+strconv.Itoa(s.to)+"]")
		}
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") + "], \"edges\": [" +
		strings.Join(edges, ", ") + "]}")
}

// describe is the flags in words, for a note.
func describe(flags int) string {
	var words []string
	if flags&private != 0 {
		words = append(words, "private data")
	}
	if flags&untrusted != 0 {
		words = append(words, "untrusted content")
	}
	if flags&external != 0 {
		words = append(words, "a way out")
	}
	if len(words) == 0 {
		return "nothing"
	}
	return strings.Join(words, " and ")
}

// monitor checks every step in turn. Return the verdict on each ("allowed", "blocked" or "refused") and the
// flags each context ends with.
func monitor(contexts []context, steps []step, graph *algoviz.Graph, table *algoviz.Grid,
	t *algoviz.Tracer) ([]string, []int) {
	flags := make([]int, len(contexts))
	var verdicts []string
	warned := false // the first untrusted content to arrive gets a note
	for i := 0; i < len(steps); i++ {
		s := steps[i]
		by := s.by
		to := s.to
		caller := contexts[by]
		node := len(contexts) + i
		if s.reply {
			t.Set("step", strconv.Itoa(i+1)+": "+caller.name+" replies to "+contexts[to].name)
		} else if to != by {
			t.Set("step", strconv.Itoa(i+1)+": "+caller.name+" calls "+s.tool+", result to "+contexts[to].name)
		} else {
			t.Set("step", strconv.Itoa(i+1)+": "+caller.name+" calls "+s.tool)
		}
		graph.MarkNode(node, "active")
		if !s.reply && !slices.Contains(caller.tools, s.tool) {
			graph.MarkNode(node, "rejected")
			t.Note("Step " + strconv.Itoa(i+1) + ": " + caller.name + " has no tool named " + s.tool +
				", so the call is refused")
			verdicts = append(verdicts, "refused")
			continue
		}
		// What the step would add: to the caller's flags, and to the flags of the context it delivers to.
		sends := !s.reply && s.gives == external
		toCaller := 0
		if sends {
			toCaller = external
		}
		var delivered int
		if s.reply {
			delivered = flags[by] & (private | untrusted) // a reply can carry anything its sender holds
		} else if sends {
			delivered = 0
		} else {
			delivered = s.gives
		}
		if sends || s.reply {
			graph.Inspect(by, node)
		}
		if !sends {
			graph.Inspect(node, to)
		}
		afterBy := flags[by] | toCaller
		afterTo := flags[to] | delivered
		if to == by {
			afterBy |= delivered
			afterTo |= toCaller
		}
		if afterBy == all || afterTo == all {
			victim := to
			if afterBy == all {
				victim = by
			}
			graph.MarkNode(node, "rejected")
			t.Note("Step " + strconv.Itoa(i+1) + " is blocked: " + contexts[victim].name + " already holds " +
				describe(flags[victim]) + ", and this would add " + describe(all&^flags[victim]) + ": all three")
			verdicts = append(verdicts, "blocked")
			continue
		}
		if sends || s.reply {
			graph.MarkEdge(by, node, taintState[flags[by]&(private|untrusted)])
		}
		if !sends {
			graph.MarkEdge(node, to, taintState[delivered])
		}
		changes := [][2]int{{by, afterBy}, {to, afterTo}}
		for _, change := range changes {
			ctx := change[0]
			after := change[1]
			gained := after &^ flags[ctx]
			for column := 0; column < 3; column++ {
				if gained&(1<<column) != 0 {
					table.SetText(ctx, column, "yes")
					table.Mark(ctx, column, flagState[column])
				}
			}
			if gained&(private|untrusted) != 0 {
				graph.MarkNode(ctx, taintState[after&(private|untrusted)])
			}
			if gained&untrusted != 0 && !warned {
				warned = true
				t.Note(contexts[ctx].name + " now holds untrusted content: whatever it does next may be " +
					"steered by instructions hidden in that content")
			}
			flags[ctx] = after
		}
		graph.MarkNode(node, "done")
		verdicts = append(verdicts, "allowed")
	}
	return verdicts, flags
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Allowed")
	t.Legend("rejected", "Blocked")
	t.Legend("target", "Private data")
	t.Legend("frontier", "Untrusted content")
	t.Legend("pivot", "Private and untrusted")
	t.Legend("tree", "Sends out")
	t.Legend("visited", "No taint")
	var contexts []context
	var names []string
	for _, c := range input.Get("contexts").Items() {
		contexts = append(contexts, context{c.Get("name").Str(), c.Get("tools").Strs()})
		names = append(names, c.Get("name").Str())
	}
	var steps []step
	for _, s := range input.Get("steps").Items() {
		tool := s.Get("tool").Str()
		gives := 0
		for _, known := range input.Get("tools").Items() {
			if known.Get("name").Str() == tool {
				gives = bit(known.Get("gives").Str())
			}
		}
		steps = append(steps, step{slices.Index(names, s.Get("by").Str()), slices.Index(names, s.Get("to").Str()), tool,
			tool == "reply", gives})
	}
	graph := t.Graph("data flow", sessionGraph(contexts, steps))
	table := t.Table("flags", names, []string{"private data", "untrusted content", "sends out"})
	verdicts, _ := monitor(contexts, steps, graph, table, t)
	stopped := 0
	for _, verdict := range verdicts {
		if verdict != "allowed" {
			stopped++
		}
	}
	if stopped == 0 {
		t.Note("Every step was allowed: no context ever held all three")
	} else {
		t.Note("Steps stopped: " + strconv.Itoa(stopped) + " of " + strconv.Itoa(len(verdicts)) +
			". No context ever held all three")
	}
}
