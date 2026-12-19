// Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
// assignments made earlier may still be in force when control arrives there, by passing sets along the
// edges until nothing changes.
package dataflowanalysis

import (
	"strconv"
	"strings"

	"algoviz"
)

// has tells whether definition d is in a set. A set is one integer with bit d set when d is in it.
func has(set, d int) bool {
	return (set>>d)&1 != 0
}

// reachingDefinitions: blocks of straight-line code joined by jumps, and the definitions (assignments)
// inside them.
//
// gen[b] holds the definitions block b makes that are still in force at its end; kill[b] holds every
// other definition of a variable that b assigns.
type reachingDefinitions struct {
	graph        *algoviz.Graph
	t            *algoviz.Tracer
	count        int
	name         []string
	variable     []string
	gen          []int
	kill         []int
	predecessors [][]int
	into         []int // IN: the definitions that may reach the start of each block
	out          []int // OUT: those that may reach its end
	table        *algoviz.Grid
}

func newReachingDefinitions(graph *algoviz.Graph, definitions algoviz.JSON, t *algoviz.Tracer) *reachingDefinitions {
	r := &reachingDefinitions{graph: graph, t: t}
	blocks := graph.Size()
	r.count = definitions.Len()
	r.name = make([]string, r.count)
	r.variable = make([]string, r.count)
	home := make([]int, r.count) // the block each definition is in
	for d := 0; d < r.count; d++ {
		r.name[d] = "d" + strconv.Itoa(d+1)
		r.variable[d] = definitions.At(d).Get("variable").Str()
		home[d] = definitions.At(d).Get("block").Int()
	}
	r.gen = make([]int, blocks)
	r.kill = make([]int, blocks)
	for d := 0; d < r.count; d++ {
		block := home[d]
		for other := 0; other < r.count; other++ {
			if other != d && r.variable[other] == r.variable[d] {
				if home[other] != block {
					r.kill[block] |= 1 << other
				} else if other < d {
					r.gen[block] &^= 1 << other // overwritten later in the same block
				}
			}
		}
		r.gen[block] |= 1 << d
	}
	for block := 0; block < blocks; block++ {
		r.predecessors = append(r.predecessors, []int{})
	}
	for _, edge := range graph.Edges() {
		r.predecessors[edge.V] = append(r.predecessors[edge.V], edge.U)
	}
	r.into = make([]int, blocks)
	r.out = make([]int, blocks)

	rows := []string{}
	for block := 0; block < blocks; block++ {
		rows = append(rows, "IN "+graph.Label(block))
		rows = append(rows, "OUT "+graph.Label(block))
	}
	columns := []string{}
	for d := 0; d < r.count; d++ {
		columns = append(columns, r.name[d]+": "+definitions.At(d).Get("text").Str())
	}
	r.table = t.Table("sets", rows, columns)
	for block := 0; block < blocks; block++ {
		for d := 0; d < r.count; d++ {
			if has(r.gen[block], d) {
				r.table.SetText(2*block+1, d, "gen")
			} else if has(r.kill[block], d) {
				r.table.SetText(2*block+1, d, "kill")
				r.table.Mark(2*block+1, d, "rejected")
			}
		}
	}
	return r
}

// show marks the definitions that have just joined a set.
func (r *reachingDefinitions) show(row, before, after int) {
	for d := 0; d < r.count; d++ {
		if has(after, d) && !has(before, d) {
			r.table.Mark(row, d, "done")
		}
	}
}

// analyse processes blocks from a worklist until no set changes. Returns how many times a block was
// processed.
//
// IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] & ~kill[b]). When OUT[b]
// grows, every successor of b has to be looked at again.
func (r *reachingDefinitions) analyse() int {
	worklist := r.t.Queue("worklist", "cfg")
	queued := make([]bool, r.graph.Size())
	seen := make([]bool, r.graph.Size())
	for block := 0; block < r.graph.Size(); block++ {
		queued[block] = true
		worklist.Push(block)
	}
	processed := 0
	for !worklist.Empty() {
		block := worklist.Pop()
		queued[block] = false
		processed++
		r.t.Set("blocks processed", processed)
		if seen[block] {
			r.t.Note(r.graph.Label(block) + " again: the OUT set of a block that leads here has grown since " +
				"it was last processed")
		}
		seen[block] = true
		r.graph.MarkNode(block, "active")

		arriving := 0
		for _, predecessor := range r.predecessors[block] {
			r.graph.Inspect(predecessor, block)
			arriving |= r.out[predecessor]
		}
		r.show(2*block, r.into[block], arriving)
		r.into[block] = arriving

		leaving := r.gen[block] | (arriving &^ r.kill[block])
		if leaving != r.out[block] {
			r.show(2*block+1, r.out[block], leaving)
			r.out[block] = leaving
			for successor := range r.graph.Neighbors(block) {
				if !queued[successor] {
					queued[successor] = true
					worklist.Push(successor)
				}
			}
		}
		r.graph.MarkNode(block, "visited")
	}
	return processed
}

// describe says which definitions of each variable may reach the start of a block, in words.
func (r *reachingDefinitions) describe(block int) string {
	parts := []string{}
	listed := make([]bool, r.count)
	for d := 0; d < r.count; d++ {
		if listed[d] {
			continue
		}
		names := []string{}
		for other := d; other < r.count; other++ {
			if r.variable[other] == r.variable[d] {
				listed[other] = true
				if has(r.into[block], other) {
					names = append(names, r.name[other])
				}
			}
		}
		if len(names) == 0 {
			parts = append(parts, "no definition of "+r.variable[d])
		} else {
			parts = append(parts, r.variable[d]+" from "+strings.Join(names, " or "))
		}
	}
	return "At the start of " + r.graph.Label(block) + ": " + strings.Join(parts, "; ")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "In the set")
	t.Legend("rejected", "Killed by this block")
	graph := t.Graph("cfg", input.Get("cfg"))
	analysis := newReachingDefinitions(graph, input.Get("definitions"), t)
	analysis.analyse()
	t.Note(analysis.describe(graph.Size() - 1))
}
