// A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path.
package tournamenttree

import "algoviz"

const nobody = -1 // a node whose runs are all used up

func runName(r int) string { return "run " + string(rune('A'+r)) }

// tree is a winner tree over k sorted runs, stored as a binary heap is.
//
// Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner
// node holds the winner of the match between its two children, the smaller value, so the root
// holds the smallest head of all. The number of leaves is k rounded up to a power of two; the
// extra leaves hold runs that are empty from the start.
type tree struct {
	t      *algoviz.Tracer
	k      int
	leaves int
	runs   []*algoviz.Array
	cursor []int // the position of each run's head
	tree   *algoviz.Array
	who    []int // which run each node's value came from
	total  int
	output *algoviz.Array
	marked []int // tree nodes the last replay marked
}

func newTree(t *algoviz.Tracer, runs [][]int) *tree {
	tr := &tree{t: t, k: len(runs)}
	tr.leaves = leavesFor(tr.k)
	for r := 0; r < tr.k; r++ {
		tr.runs = append(tr.runs, t.Array(runName(r), runs[r]))
	}
	tr.cursor = make([]int, tr.k)
	tr.tree = t.Array("tree", make([]int, 2*tr.leaves-1), "heap")
	tr.tree.Range("heap", 0, 2*tr.leaves-2)
	tr.who = make([]int, 2*tr.leaves-1)
	for i := range tr.who {
		tr.who[i] = nobody
	}
	for _, run := range runs {
		tr.total += len(run)
	}
	tr.output = t.Array("output", make([]int, tr.total))
	tr.output.Extent(0, tr.total)
	return tr
}

// build puts each run's head in its leaf, then plays every match from the bottom level up.
func (tr *tree) build() {
	tr.t.Note("Each leaf takes the head of its run")
	for r := 0; r < tr.leaves; r++ {
		tr.loadLeaf(r)
	}
	tr.t.Note("Play every match, from the last inner node back to the root: the smaller value wins")
	for node := tr.leaves - 2; node >= 0; node-- {
		tr.play(node)
	}
}

// merge outputs the root's value, takes the next value from its run, and replays the matches
// on that leaf's path.
func (tr *tree) merge() []int {
	var merged []int
	for tr.who[0] != nobody {
		winner := tr.who[0]
		value := tr.tree.Get(0)
		tr.output.Set(len(merged), value)
		merged = append(merged, value)
		tr.runs[winner].Mark(tr.cursor[winner], "done")
		tr.cursor[winner]++
		tr.clearMarks()
		tr.t.Set("winner", runName(winner))
		leaf := tr.leaves - 1 + winner
		tr.loadLeaf(winner)
		node := leaf
		for node > 0 { // only the matches on the path from this leaf can change
			node = (node - 1) / 2
			tr.mark(node)
			tr.play(node)
		}
	}
	tr.clearMarks()
	tr.t.Note("Every run is used up: the merge is complete")
	return merged
}

func leavesFor(k int) int {
	leaves := 1
	for leaves < k {
		leaves *= 2
	}
	return leaves
}

// loadLeaf: leaf r takes the head of run r, or is out of the game if the run is used up.
func (tr *tree) loadLeaf(r int) {
	leaf := tr.leaves - 1 + r
	if r < tr.k && tr.cursor[r] < tr.runs[r].Len() {
		run := tr.runs[r]
		run.Pointer("head", tr.cursor[r])
		head := run.Get(tr.cursor[r])
		tr.tree.Set(leaf, head)
		tr.who[leaf] = r
	} else {
		if r < tr.k {
			tr.runs[r].Pointer("head", -1)
		}
		tr.who[leaf] = nobody
		tr.tree.Set(leaf, 0)
		tr.tree.Mark(leaf, "rejected")
	}
}

// play plays the match at an inner node: the smaller of its children's values goes up; on a
// tie the left one.
func (tr *tree) play(node int) {
	left := 2*node + 1
	right := 2*node + 2
	if tr.who[left] == nobody && tr.who[right] == nobody {
		tr.who[node] = nobody
		tr.tree.Set(node, 0)
		tr.tree.Mark(node, "rejected")
		return
	}
	var winner int
	if tr.who[right] == nobody {
		winner = left // a walkover: the right side has no runs left
	} else if tr.who[left] == nobody {
		winner = right
	} else if tr.tree.Less(right, left) {
		winner = right
	} else {
		winner = left
	}
	tr.who[node] = tr.who[winner]
	value := tr.tree.Get(winner)
	tr.tree.Set(node, value)
}

func (tr *tree) mark(node int) {
	tr.tree.Mark(node, "active")
	tr.marked = append(tr.marked, node)
}

// clearMarks unmarks the path the last replay walked, except nodes that are out of the game.
func (tr *tree) clearMarks() {
	for _, node := range tr.marked {
		if tr.who[node] != nobody {
			tr.tree.Mark(node, "idle")
		}
	}
	tr.marked = tr.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var runs [][]int
	for _, run := range input.Get("runs").Items() {
		runs = append(runs, run.Ints())
	}
	tr := newTree(t, runs)
	tr.build()
	tr.merge()
}
