// Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
// are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
// if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
// cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
// nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
// without its comments.
package incrementalbuild

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const keyWas = 0 // the columns of the table of hashes
const keyIs = 1
const outputWas = 2
const outputIs = 3

// fnv1a is 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
func fnv1a(text string) uint32 {
	var h uint32 = 2166136261
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= 16777619
	}
	return h
}

// fold16 folds a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
func fold16(h uint32) int {
	return int((h >> 16) ^ (h % 65536))
}

// hex4 is a 16-bit hash as four hexadecimal digits.
func hex4(h int) string {
	digits := "0123456789abcdef"
	var out strings.Builder
	for shift := 12; shift >= 0; shift -= 4 {
		out.WriteByte(digits[(h>>shift)%16])
	}
	return out.String()
}

// withoutComment is the source as the compiler sees it: without a comment that starts at "#" or the
// spaces before it.
func withoutComment(source string) string {
	end := strings.IndexByte(source, '#')
	if end < 0 {
		end = len(source)
	}
	for end > 0 && source[end-1] == ' ' {
		end--
	}
	return source[:end]
}

// inputHash is the hash of everything a target is built from: its source, byte for byte, and its
// inputs' outputs.
func inputHash(source string, inputs []int) int {
	var text strings.Builder
	text.WriteString(source)
	for _, output := range inputs {
		text.WriteString("|" + hex4(output))
	}
	return fold16(fnv1a(text.String()))
}

// compileTarget is a stand-in for the compiler. The output, here just its hash, depends on the source
// without its comments and on the outputs of the inputs.
func compileTarget(source string, inputs []int) int {
	var text strings.Builder
	text.WriteString("out:" + withoutComment(source))
	for _, output := range inputs {
		text.WriteString("|" + hex4(output))
	}
	return fold16(fnv1a(text.String()))
}

// buildOrder is a topological order of the targets: every target comes after the targets it depends on.
func buildOrder(targets int, needs [][]int) []int {
	waiting := make([]int, targets) // how many of its inputs are not yet in the order
	order := []int{}
	for v := 0; v < targets; v++ {
		waiting[v] = len(needs[v])
		if waiting[v] == 0 {
			order = append(order, v)
		}
	}
	done := 0
	for done < len(order) {
		u := order[done]
		done++
		for v := 0; v < targets; v++ {
			if slices.Contains(needs[v], u) {
				waiting[v]--
				if waiting[v] == 0 {
					order = append(order, v)
				}
			}
		}
	}
	return order
}

// fullBuild builds every target. It returns the input hash and the output hash recorded for each target.
func fullBuild(order []int, needs [][]int, sources []string) ([]int, []int) {
	keys := make([]int, len(sources))
	outputs := make([]int, len(sources))
	for _, v := range order {
		inputs := []int{}
		for _, u := range needs[v] {
			inputs = append(inputs, outputs[u])
		}
		keys[v] = inputHash(sources[v], inputs)
		outputs[v] = compileTarget(sources[v], inputs)
	}
	return keys, outputs
}

// incrementalBuild brings every target up to date after an edit to the source of target `edited`. With
// `byTimestamp` the rule is the older one: rebuild a target if its source or any of its inputs is newer
// than its output. It returns which targets were rebuilt, and the output hash of each target.
func incrementalBuild(g *algoviz.Graph, table *algoviz.Grid, order []int, needs [][]int, sources []string,
	oldKeys, oldOutputs []int, edited int, byTimestamp bool) ([]bool, []int) {
	rebuilt := make([]bool, len(sources))
	outputs := slices.Clone(oldOutputs)
	for _, v := range order {
		g.MarkNode(v, "active")
		inputs := []int{}
		newer := v == edited // is something this target is built from newer than its output?
		for _, u := range needs[v] {
			g.Inspect(u, v)
			inputs = append(inputs, outputs[u])
			if rebuilt[u] {
				newer = true
			}
		}
		key := inputHash(sources[v], inputs)
		table.SetText(v, keyIs, hex4(key))
		stale := key != oldKeys[v]
		if byTimestamp {
			stale = newer
		}
		if !stale {
			table.SetText(v, outputIs, hex4(outputs[v]))
			g.MarkNode(v, "done") // a cache hit: the output of the last build is reused
			continue
		}
		rebuilt[v] = true
		outputs[v] = compileTarget(sources[v], inputs)
		table.SetText(v, outputIs, hex4(outputs[v]))
		if outputs[v] == oldOutputs[v] {
			table.Mark(v, outputIs, "pivot")
			g.MarkNode(v, "pivot") // rebuilt, but nothing after it can tell
		} else {
			table.Mark(v, outputIs, "frontier")
			g.MarkNode(v, "frontier")
		}
	}
	return rebuilt, outputs
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Being checked")
	t.Legend("done", "Cache hit: not rebuilt")
	t.Legend("frontier", "Rebuilt")
	t.Legend("pivot", "Rebuilt, output unchanged")
	t.Legend("target", "Edited")
	g := t.Graph("targets", input.Get("graph"))
	n := g.Size()
	names := []string{}
	needs := [][]int{} // the targets each target depends on
	for v := 0; v < n; v++ {
		names = append(names, g.Label(v))
		needs = append(needs, []int{})
	}
	for _, edge := range g.Edges() {
		needs[edge.V] = append(needs[edge.V], edge.U)
	}
	sources := input.Get("sources").Strs()
	costs := input.Get("costs").Ints()
	order := buildOrder(n, needs)
	oldKeys, oldOutputs := fullBuild(order, needs, sources)
	table := t.Table("hashes", names, []string{"inputs were", "inputs are", "output was", "output is"})
	for v := 0; v < n; v++ {
		table.SetText(v, keyWas, hex4(oldKeys[v]))
		table.SetText(v, outputWas, hex4(oldOutputs[v]))
	}
	edit := input.Get("edit")
	edited := edit.Get("target").Int()
	sources[edited] = edit.Get("source").Str()
	table.Mark(edited, keyWas, "target")
	t.Note("The source of " + names[edited] + " is edited to: " + sources[edited])
	byTimestamp := input.Get("rule").Str() == "timestamp"
	rebuilt, outputs := incrementalBuild(g, table, order, needs, sources, oldKeys, oldOutputs, edited, byTimestamp)
	work := 0
	count := 0
	total := 0
	for v := 0; v < n; v++ {
		total += costs[v]
		if rebuilt[v] {
			work += costs[v]
			count++
		}
	}
	unchanged := slices.Equal(outputs, oldOutputs)
	t.Set("targets rebuilt", strconv.Itoa(count)+" of "+strconv.Itoa(n))
	t.Set("seconds of work", strconv.Itoa(work)+" of "+strconv.Itoa(total))
	if byTimestamp && unchanged {
		t.Note("By timestamps " + strconv.Itoa(count) + " of " + strconv.Itoa(n) +
			" targets were rebuilt, and every output came out as it was")
	} else if count == n {
		t.Note("Every target is built from " + names[edited] + ", directly or through others, so all " +
			strconv.Itoa(n) + " are rebuilt: nothing is saved")
	} else if count == 1 && unchanged {
		t.Note(names[edited] + " was rebuilt and its output did not change, so the build stops there: 1 of " +
			strconv.Itoa(n) + " targets, " + strconv.Itoa(work) + " of " + strconv.Itoa(total) + " seconds")
	} else {
		t.Note(strconv.Itoa(count) + " of " + strconv.Itoa(n) + " targets were rebuilt, " + strconv.Itoa(work) +
			" of " + strconv.Itoa(total) + " seconds; the rest were cache hits")
	}
}
