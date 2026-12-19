// Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
// what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
// first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
// the permission mode's default.
//
// No language model runs here: the tool calls are scripted, where a real agent's model would choose them.
package permissionrules

import (
	"strings"

	"algoviz"
)

var precedence = []string{"deny", "ask", "allow"} // the strictest effect is tried first

type rule struct {
	effect  string
	tool    string
	pattern string
}

// call is a scripted tool call. note is a remark to show when the call arrives, or "" (hasNote false).
type call struct {
	tool    string
	arg     string
	note    string
	hasNote bool
}

// decision is what happens to a call, and the index of the rule that decided, or -1 if the mode did.
type decision struct {
	effect string
	rule   int
}

func markFor(effect string) string {
	switch effect {
	case "deny":
		return "rejected"
	case "ask":
		return "frontier"
	default:
		return "done"
	}
}

// patternMatches: a pattern ending in * matches any argument that starts with the rest of it; any other
// pattern must equal the argument.
func patternMatches(pattern, argument string) bool {
	if strings.HasSuffix(pattern, "*") {
		return strings.HasPrefix(argument, pattern[:len(pattern)-1])
	}
	return argument == pattern
}

// ruleMatches: does the rule speak about this call? A rule for tool * is about every tool.
func ruleMatches(r rule, c call) bool {
	return (r.tool == "*" || r.tool == c.tool) && patternMatches(r.pattern, c.arg)
}

// decide returns what happens to the call and the rule that decided.
func decide(rules []rule, mode string, cl call, c int, checks *algoviz.Grid) decision {
	for _, effect := range precedence {
		for r := 0; r < len(rules); r++ {
			rl := rules[r]
			if rl.effect != effect {
				continue
			}
			if ruleMatches(rl, cl) {
				checks.SetText(r, c, effect)
				checks.Mark(r, c, markFor(effect))
				return decision{effect, r}
			}
			checks.SetText(r, c, "no")
		}
	}
	checks.SetText(len(rules), c, mode) // no rule matched: the mode's default
	checks.Mark(len(rules), c, markFor(mode))
	return decision{mode, -1}
}

// evaluate decides every call in turn. Return each decision with the rule that made it.
func evaluate(rules []rule, mode string, calls []call, t *algoviz.Tracer) []decision {
	var rowLabels []string
	for _, r := range rules {
		rowLabels = append(rowLabels, r.effect+" "+r.tool+"("+r.pattern+")")
	}
	rowLabels = append(rowLabels, "no rule: "+mode)
	var colLabels []string
	for _, c := range calls {
		colLabels = append(colLabels, c.tool+"("+c.arg+")")
	}
	checks := t.Table("rules", rowLabels, colLabels)
	t.Set("mode default", mode)
	allowed := 0
	asked := 0
	denied := 0
	var decisions []decision
	for c := 0; c < len(calls); c++ {
		cl := calls[c]
		t.Set("call", colLabels[c])
		if cl.hasNote {
			t.Note(cl.note)
		}
		d := decide(rules, mode, cl, c, checks)
		switch d.effect {
		case "allow":
			allowed++
			t.Set("allowed", allowed)
		case "ask":
			asked++
			t.Set("approvals asked", asked)
		default:
			denied++
			t.Set("denied", denied)
		}
		decisions = append(decisions, d)
	}
	return decisions
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Allowed")
	t.Legend("frontier", "Ask the user")
	t.Legend("rejected", "Denied")
	var rules []rule
	for _, item := range input.Get("rules").Items() {
		rules = append(rules, rule{item.Get("effect").Str(), item.Get("tool").Str(), item.Get("pattern").Str()})
	}
	var calls []call
	for _, item := range input.Get("calls").Items() {
		c := call{tool: item.Get("tool").Str(), arg: item.Get("arg").Str()}
		if item.Has("note") {
			c.note = item.Get("note").Str()
			c.hasNote = true
		}
		calls = append(calls, c)
	}
	evaluate(rules, input.Get("mode").Str(), calls, t)
}
