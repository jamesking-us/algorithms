// Tool search: an agent with a large catalogue of tools can put every tool definition in the
// context up front, or keep only a small search tool there, search the catalogue with the words of
// the task, and load the definitions of the best matches alone.
//
// No language model runs here. The task's own wording is used as the search query, where a real
// agent would write the query itself, and each task names the tool it needs so the result can be
// checked. The token counts are illustrative.
package toolsearch

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

type tool struct {
	name        string
	description string
	tokens      int
}

type task struct {
	query string
	needs string
}

// terms is the distinct words of a text in order of first appearance, without the ignored ones.
func terms(text string, ignore []string) []string {
	var found []string
	for _, word := range strings.Split(strings.ReplaceAll(text, "_", " "), " ") {
		if word != "" && !slices.Contains(ignore, word) && !slices.Contains(found, word) {
			found = append(found, word)
		}
	}
	return found
}

// sharedTerms is the query's words that also appear in the tool's name or description.
func sharedTerms(query, toolTerms []string) []string {
	var shared []string
	for _, word := range query {
		if slices.Contains(toolTerms, word) {
			shared = append(shared, word)
		}
	}
	return shared
}

// bestMatches is the topK tools with the highest scores above zero, earlier tool first among equals.
func bestMatches(scores []int, topK int) []int {
	var order []int
	for k := 0; k < len(scores); k++ {
		at := len(order)
		for at > 0 && scores[order[at-1]] < scores[k] {
			at--
		}
		order = slices.Insert(order, at, k)
	}
	var best []int
	for k := 0; k < len(order) && k < topK; k++ {
		if scores[order[k]] > 0 {
			best = append(best, order[k])
		}
	}
	return best
}

// compare serves every task both ways: with every definition up front, and with tool search. It returns the
// context tokens spent on tool definitions with every tool loaded up front, the tokens spent with tool
// search, and how many tasks got the tool they need.
func compare(tools []tool, tasks []task, ignore []string, topK, searchTool int, t *algoviz.Tracer) (int, int, int) {
	var names []string
	for _, tl := range tools {
		names = append(names, tl.name)
	}
	var numbers []string
	for k := 0; k < len(tasks); k++ {
		numbers = append(numbers, "task "+strconv.Itoa(k+1))
	}
	columns := []string{"tokens"}
	columns = append(columns, numbers...)
	catalogue := t.Table("catalogue", names, columns)
	spent := t.Table("context tokens", []string{"all tools up front", "tool search"}, numbers)
	chart := t.Plot("tokens per task", []string{"all tools up front", "tool search"}, "task", "context tokens")
	upFront := 0
	for k := 0; k < len(tools); k++ {
		catalogue.Set(k, 0, tools[k].tokens)
		upFront += tools[k].tokens
	}
	t.Set("all definitions", upFront)

	totalUpFront := 0
	totalSearch := 0
	served := 0
	for c := 0; c < len(tasks); c++ {
		tk := tasks[c]
		t.Set("task", tk.query)
		query := terms(tk.query, ignore)
		var scores []int
		for k := 0; k < len(tools); k++ {
			tl := tools[k]
			t.Set("tool", tl.name+": "+tl.description)
			shared := sharedTerms(query, terms(tl.name+" "+tl.description, ignore))
			if len(shared) == 0 {
				t.Set("shared words", "none")
			} else {
				t.Set("shared words", strings.Join(shared, " "))
			}
			scores = append(scores, len(shared))
			catalogue.Set(k, c+1, len(shared))
		}

		loaded := bestMatches(scores, topK)
		needed := slices.Index(names, tk.needs)
		cost := searchTool // the definition of the search tool itself
		for _, k := range loaded {
			cost += tools[k].tokens
			if k == needed {
				catalogue.Mark(k, c+1, "target")
			} else {
				catalogue.Mark(k, c+1, "done")
			}
		}
		if slices.Contains(loaded, needed) {
			served++
		} else {
			catalogue.Mark(needed, c+1, "rejected")
			if len(loaded) > 0 {
				t.Note("Task " + strconv.Itoa(c+1) + " needs " + tk.needs + ", but other tools share more words with the task: " +
					"the wrong definitions are loaded")
			} else {
				t.Note("Task " + strconv.Itoa(c+1) + " needs " + tk.needs + ", but its description shares no word with the task: " +
					"nothing is loaded")
			}
		}
		spent.Set(0, c, upFront)
		spent.Set(1, c, cost)
		chart.Add("all tools up front", float64(c+1), float64(upFront))
		chart.Add("tool search", float64(c+1), float64(cost))
		totalUpFront += upFront
		totalSearch += cost
	}
	t.Set("tool", nil)
	t.Set("shared words", nil)
	t.Set("tokens up front", totalUpFront)
	t.Set("tokens with search", totalSearch)
	t.Set("right tool loaded", strconv.Itoa(served)+" of "+strconv.Itoa(len(tasks))+" tasks")
	return totalUpFront, totalSearch, served
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Right tool, loaded")
	t.Legend("done", "Loaded")
	t.Legend("rejected", "Right tool, missed")
	var tools []tool
	for _, item := range input.Get("tools").Items() {
		tools = append(tools, tool{item.Get("name").Str(), item.Get("description").Str(), item.Get("tokens").Int()})
	}
	var tasks []task
	for _, item := range input.Get("tasks").Items() {
		tasks = append(tasks, task{item.Get("query").Str(), item.Get("needs").Str()})
	}
	ignore := input.Get("ignore").Strs()
	compare(tools, tasks, ignore, input.Get("top_k").Int(), input.Get("search_tool_tokens").Int(), t)
}
