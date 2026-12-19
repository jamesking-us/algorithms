// Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
// not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
// matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
// node of the same kind that shares the largest part of its children. What the matching leaves over is
// the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
// update, and a matched node in another place is a move.
package syntaxtreediff

import (
	"slices"
	"strconv"

	"algoviz"
)

// fnv1a is 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
func fnv1a(text string) uint32 {
	var h uint32 = 2166136261
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= 16777619
	}
	return h
}

// tree is a syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be empty,
// and children in order. The hash of a node covers its whole subtree.
type tree struct {
	parent   []int // every parent comes before its children
	kind     []string
	name     []string
	children [][]int
	hash     []uint32
}

func newTree(spec algoviz.JSON) *tree {
	count := spec.Len()
	tr := &tree{parent: make([]int, count), kind: make([]string, count), name: make([]string, count),
		children: make([][]int, count), hash: make([]uint32, count)}
	for k := 0; k < count; k++ {
		node := spec.At(k)
		tr.parent[k] = node.At(0).Int()
		tr.kind[k] = node.At(1).Str()
		tr.name[k] = node.At(2).Str()
		tr.children[k] = []int{}
	}
	for k := 1; k < count; k++ {
		tr.children[tr.parent[k]] = append(tr.children[tr.parent[k]], k)
	}
	for k := count - 1; k >= 0; k-- {
		text := tr.kind[k] + ":" + tr.name[k]
		for _, child := range tr.children[k] {
			text += "," + strconv.FormatUint(uint64(tr.hash[child]), 10)
		}
		tr.hash[k] = fnv1a(text)
	}
	return tr
}

func (tr *tree) size() int {
	return len(tr.parent)
}

func (tr *tree) label(k int) string {
	if tr.name[k] == "" {
		return tr.kind[k]
	}
	return tr.name[k]
}

func draw(tr *tree, nodes *algoviz.Nodes) []*algoviz.Node {
	picture := []*algoviz.Node{}
	for k := 0; k < tr.size(); k++ {
		picture = append(picture, nodes.Create(k, tr.label(k)))
	}
	for k := 0; k < tr.size(); k++ {
		if len(tr.children[k]) > 0 {
			below := []*algoviz.Node{}
			for _, child := range tr.children[k] {
				below = append(below, picture[child])
			}
			picture[k].SetChildren(below)
		}
	}
	return picture
}

// edit is one step of the edit script: what is done, to which old node (or -1) and which new node (or
// -1).
type edit struct {
	what string
	a    int
	b    int
}

type diff struct {
	old        *tree
	fresh      *tree
	oldPicture []*algoviz.Node
	newPicture []*algoviz.Node
	script     *algoviz.Grid
	toNew      []int // the new node each old node is matched with, or -1
	toOld      []int
	edits      []edit
}

func newDiff(old, fresh *tree, oldPicture, newPicture []*algoviz.Node, script *algoviz.Grid) *diff {
	d := &diff{old: old, fresh: fresh, oldPicture: oldPicture, newPicture: newPicture, script: script,
		toNew: make([]int, old.size()), toOld: make([]int, fresh.size())}
	for i := range d.toNew {
		d.toNew[i] = -1
	}
	for i := range d.toOld {
		d.toOld[i] = -1
	}
	return d
}

func (d *diff) pair(a, b int, state string) {
	d.toNew[a] = b
	d.toOld[b] = a
	d.oldPicture[a].Mark(state)
	d.newPicture[b].Mark(state)
}

// pairSubtrees: two identical subtrees: every node is matched with the node in the same place.
func (d *diff) pairSubtrees(a, b int) {
	d.pair(a, b, "done")
	for i := 0; i < len(d.old.children[a]); i++ {
		d.pairSubtrees(d.old.children[a][i], d.fresh.children[b][i])
	}
}

// untouched: is nothing in the subtree of new node b matched yet?
func (d *diff) untouched(b int) bool {
	if d.toOld[b] >= 0 {
		return false
	}
	for _, child := range d.fresh.children[b] {
		if !d.untouched(child) {
			return false
		}
	}
	return true
}

// topDown matches the subtree of old node a whole if the new tree holds the same subtree, and looks
// inside it if not. A single leaf says too little to be matched this way, unless it is the root.
func (d *diff) topDown(a int) {
	if len(d.old.children[a]) > 0 || d.old.parent[a] < 0 {
		for b := 0; b < d.fresh.size(); b++ {
			if d.fresh.hash[b] == d.old.hash[a] && d.untouched(b) {
				d.pairSubtrees(a, b)
				return
			}
		}
	}
	for _, child := range d.old.children[a] {
		d.topDown(child)
	}
}

// common is how many children of old node a have a counterpart among the children of new node b: the
// child they are matched with, or an identical leaf that is still free.
func (d *diff) common(a, b int) int {
	kids := d.fresh.children[b]
	taken := make([]bool, len(kids))
	count := 0
	for _, child := range d.old.children[a] {
		if d.toNew[child] >= 0 {
			if d.fresh.parent[d.toNew[child]] == b {
				count++
			}
			continue
		}
		for j := 0; j < len(kids); j++ {
			other := kids[j]
			if !taken[j] && d.toOld[other] < 0 && d.fresh.hash[other] == d.old.hash[child] {
				taken[j] = true
				count++
				break
			}
		}
	}
	return count
}

// adopt: nodes a and b are matched. Pair off their children that are still free: first the identical
// ones, then those of the same kind, in order, and so on down. A pair that is not identical will show up
// as an update.
func (d *diff) adopt(a, b int) {
	for _, exact := range []bool{true, false} {
		for _, child := range d.old.children[a] {
			if d.toNew[child] >= 0 {
				continue
			}
			for _, other := range d.fresh.children[b] {
				if d.toOld[other] >= 0 || d.fresh.kind[other] != d.old.kind[child] {
					continue
				}
				if exact && d.fresh.hash[other] != d.old.hash[child] {
					continue
				}
				d.pair(child, other, "visited")
				d.adopt(child, other)
				break
			}
		}
	}
}

// bottomUp, after its children, matches old node a with the free new node of the same kind that shares
// the largest part of its children, if that is at least half.
func (d *diff) bottomUp(a int) {
	for _, child := range d.old.children[a] {
		d.bottomUp(child)
	}
	if d.toNew[a] >= 0 || len(d.old.children[a]) == 0 {
		return
	}
	mine := len(d.old.children[a])
	best := -1
	bestCommon := 0
	for b := 0; b < d.fresh.size(); b++ {
		if d.toOld[b] >= 0 || d.fresh.kind[b] != d.old.kind[a] {
			continue
		}
		shared := d.common(a, b)
		theirs := len(d.fresh.children[b])
		// the share is 2 * shared / (mine + theirs); compare two shares without dividing
		if 4*shared >= mine+theirs && (best < 0 ||
			shared*(mine+len(d.fresh.children[best])) > bestCommon*(mine+theirs)) {
			best = b
			bestCommon = shared
		}
	}
	if best >= 0 {
		d.pair(a, best, "visited")
		d.adopt(a, best)
	}
}

// stay tells which children of new node b can stay where they are: of those that were children of old
// node a, a longest run that is still in its old order. The others have to be moved.
func (d *diff) stay(a, b int) []bool {
	kids := d.fresh.children[b]
	was := make([]int, len(kids)) // the place each child had among the children of a, or -1
	for j := 0; j < len(kids); j++ {
		partner := d.toOld[kids[j]]
		if a >= 0 && partner >= 0 && d.old.parent[partner] == a {
			was[j] = slices.Index(d.old.children[a], partner)
		} else {
			was[j] = -1
		}
	}
	longest := make([]int, len(kids)) // the longest rising run that ends at child j
	before := make([]int, len(kids))
	for j := range before {
		before[j] = -1
	}
	end := -1
	for j := 0; j < len(kids); j++ {
		if was[j] < 0 {
			continue
		}
		longest[j] = 1
		for i := 0; i < j; i++ {
			if was[i] >= 0 && was[i] < was[j] && longest[i]+1 > longest[j] {
				longest[j] = longest[i] + 1
				before[j] = i
			}
		}
		if end < 0 || longest[j] > longest[end] {
			end = j
		}
	}
	keep := make([]bool, len(kids))
	for end >= 0 {
		keep[end] = true
		end = before[end]
	}
	return keep
}

func (d *diff) edit(what string, a, b int, text, state string) {
	d.edits = append(d.edits, edit{what, a, b})
	if a >= 0 {
		d.oldPicture[a].Mark(state)
	}
	if b >= 0 {
		d.newPicture[b].Mark(state)
	}
	row := d.script.AddRow(text)
	d.script.Set(row, 0, len(d.edits))
}

// describe writes the edits that produce new node b and everything below it.
func (d *diff) describe(b int, stays bool) {
	a := d.toOld[b]
	if a < 0 {
		d.edit("insert", -1, b, "insert "+d.fresh.label(b), "target")
	} else {
		if d.old.name[a] != d.fresh.name[b] {
			d.edit("update", a, b, "update "+d.old.label(a)+" to "+d.fresh.label(b), "path")
		}
		if !stays {
			d.edit("move", a, b, "move "+d.fresh.label(b), "frontier")
		}
	}
	keep := d.stay(a, b)
	for j := 0; j < len(d.fresh.children[b]); j++ {
		d.describe(d.fresh.children[b][j], keep[j])
	}
}

// remove deletes what is left of the old tree: the nodes nothing was matched with, children first.
func (d *diff) remove(a int) {
	for _, child := range d.old.children[a] {
		d.remove(child)
	}
	if d.toNew[a] < 0 {
		d.edit("delete", a, -1, "delete "+d.old.label(a), "target")
	}
}

func (d *diff) run() []edit {
	d.topDown(0)
	d.bottomUp(0)
	d.describe(0, d.toOld[0] == 0)
	d.remove(0)
	return d.edits
}

// commonLines is the length of a longest common subsequence of two lists of lines: what a line diff
// keeps.
func commonLines(a, b []string) int {
	longest := make([][]int, len(a)+1)
	for i := range longest {
		longest[i] = make([]int, len(b)+1)
	}
	for i := len(a) - 1; i >= 0; i-- {
		for j := len(b) - 1; j >= 0; j-- {
			if a[i] == b[j] {
				longest[i][j] = longest[i+1][j+1] + 1
			} else {
				longest[i][j] = max(longest[i+1][j], longest[i][j+1])
			}
		}
	}
	return longest[0][0]
}

func plural(n int) string {
	if n != 1 {
		return "s"
	}
	return ""
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Matched: an identical subtree")
	t.Legend("visited", "Matched: same kind, enough children in common")
	t.Legend("path", "Update: same node, new name")
	t.Legend("frontier", "Move: same node, new place")
	t.Legend("target", "Inserted or deleted")
	old := newTree(input.Get("old"))
	fresh := newTree(input.Get("new"))
	oldPicture := draw(old, t.Nodes("old tree", "tree"))
	newPicture := draw(fresh, t.Nodes("new tree", "tree"))
	script := t.Table("edit script", []string{}, []string{"step"})
	edits := newDiff(old, fresh, oldPicture, newPicture, script).run()
	oldLines := input.Get("old_lines").Strs()
	newLines := input.Get("new_lines").Strs()
	kept := commonLines(oldLines, newLines)
	removed := len(oldLines) - kept
	added := len(newLines) - kept
	t.Set("tree diff: edits", len(edits))
	t.Set("line diff: lines removed", removed)
	t.Set("line diff: lines added", added)
	onlyWhole := true
	for _, e := range edits {
		if e.what != "insert" && e.what != "delete" {
			onlyWhole = false
		}
	}
	if len(edits) == 0 {
		t.Note("The trees are the same: nothing to do")
	} else if onlyWhole && len(edits) == old.size()+fresh.size() {
		t.Note("Nothing could be matched: the tree diff deletes all " + strconv.Itoa(old.size()) +
			" old nodes and inserts all " + strconv.Itoa(fresh.size()) +
			" new ones, and says no more than the line diff does")
	} else {
		t.Note("The tree diff is " + strconv.Itoa(len(edits)) + " edit" + plural(len(edits)) +
			". A line diff of the same change removes " + strconv.Itoa(removed) + " line" + plural(removed) +
			" and adds " + strconv.Itoa(added))
	}
}
