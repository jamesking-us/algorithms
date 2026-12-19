// Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
// commit both lines of history share, by walking back through parents. Then replay each commit of the
// branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
// tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
// whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
// instead makes one commit with two parents and rewrites nothing. Every letter stands for one line.
package rebase

import (
	"slices"
	"strconv"
	"strings"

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

// hex4 is a 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
func hex4(h uint32) string {
	folded := int((h >> 16) ^ (h % 65536))
	digits := "0123456789abcdef"
	var out strings.Builder
	for shift := 12; shift >= 0; shift -= 4 {
		out.WriteByte(digits[(folded>>shift)%16])
	}
	return out.String()
}

// history is commits, each with one parent (-1 for the first), the file as it is at that commit, and an
// id that is the hash of the parent's id, the file and the message. A merge commit has a second parent.
type history struct {
	names   []string
	parent  []int
	other   []int // the second parent of a merge commit, or -1
	files   []string
	ids     []string
	picture *algoviz.Graph
}

func (h *history) size() int {
	return len(h.names)
}

func (h *history) indexOf(name string) int {
	return slices.Index(h.names, name)
}

func (h *history) add(name string, parent int, file, message string) int {
	return h.addMerge(name, parent, file, message, -1)
}

func (h *history) addMerge(name string, parent int, file, message string, other int) int {
	above := ""
	if parent >= 0 {
		above = h.ids[parent]
	}
	if other >= 0 {
		above += "+" + h.ids[other]
	}
	h.names = append(h.names, name)
	h.parent = append(h.parent, parent)
	h.other = append(h.other, other)
	h.files = append(h.files, file)
	h.ids = append(h.ids, hex4(fnv1a(above+"|"+file+"|"+message)))
	return len(h.names) - 1
}

func (h *history) mark(commit int, state string) {
	if h.picture != nil {
		h.picture.MarkNode(commit, state)
	}
}

// align lines `side` up with `base` along a longest common subsequence. Return, for each line of the
// base, the line of `side` it is matched with, or -1 if the side changed or deleted it.
func align(base, side string) []int {
	n := len(base)
	m := len(side)
	longest := make([][]int, n+1) // longest[i][j]: the most lines base[i..] and side[j..] share
	for i := range longest {
		longest[i] = make([]int, m+1)
	}
	for i := n - 1; i >= 0; i-- {
		for j := m - 1; j >= 0; j-- {
			if base[i] == side[j] {
				longest[i][j] = longest[i+1][j+1] + 1
			} else {
				longest[i][j] = max(longest[i+1][j], longest[i][j+1])
			}
		}
	}
	match := make([]int, n)
	for k := range match {
		match[k] = -1
	}
	i := 0
	j := 0
	for i < n && j < m {
		if base[i] == side[j] {
			match[i] = j
			i++
			j++
		} else if longest[i+1][j] >= longest[i][j+1] {
			i++
		} else {
			j++
		}
	}
	return match
}

// show is a run of lines as it is named in a caption.
func show(lines string) string {
	if lines == "" {
		return "nothing"
	}
	return lines
}

// replay applies to `tip` the change that turns `before` into `after`: a three-way merge whose base is
// `before`. Return how many regions of the tip were changed, or -1 at a conflict.
func replay(before, after, tip *algoviz.Text, t *algoviz.Tracer) int {
	base := before.String()
	theirs := after.String()
	ours := tip.String()
	inOurs := align(base, ours)
	inTheirs := align(base, theirs)
	n := len(base)
	b := 0 // how far the walk has come in the base, in the tip and in the commit
	o := 0
	th := 0
	shift := 0 // how much longer the tip has grown through the regions already applied
	applied := 0
	for b < n || o < len(ours) || th < len(theirs) {
		end := b
		for end < n && (inOurs[end] < 0 || inTheirs[end] < 0) {
			end++
		}
		ourEnd := len(ours)
		theirEnd := len(theirs)
		if end < n {
			ourEnd = inOurs[end]
			theirEnd = inTheirs[end]
		}
		if end == b && ourEnd == o && theirEnd == th { // a line all three have: step over it
			b++
			o++
			th++
			continue
		}
		was := base[b:end]
		mine := ours[o:ourEnd]
		changed := theirs[th:theirEnd]
		if changed != was { // the commit changed this region
			for k := th; k < theirEnd; k++ {
				after.Mark(k, "frontier")
			}
			if mine == was {
				tip.Splice(o+shift, ourEnd-o, changed)
				for k := 0; k < len(changed); k++ {
					tip.Mark(o+shift+k, "done")
				}
				shift += len(changed) - (ourEnd - o)
				applied++
			} else if mine != changed {
				for k := o + shift; k < ourEnd+shift; k++ {
					tip.Mark(k, "target")
				}
				t.Note("Conflict: the commit turns " + show(was) + " into " + show(changed) +
					", but the new base has " + show(mine) + " there")
				return -1
			}
		}
		b = end
		o = ourEnd
		th = theirEnd
	}
	return applied
}

// mergeBase is the nearest commit that both `a` and `b` descend from: mark every ancestor of `a`, then
// walk back from `b` to the first marked commit.
func mergeBase(h *history, a, b int) int {
	seen := make([]bool, h.size())
	c := a
	for c >= 0 {
		seen[c] = true
		h.mark(c, "visited")
		c = h.parent[c]
	}
	c = b
	for c >= 0 && !seen[c] {
		h.mark(c, "frontier")
		c = h.parent[c]
	}
	if c >= 0 {
		h.mark(c, "pivot")
	}
	return c
}

// load shows another version of the file on a strip.
func load(strip *algoviz.Text, file string) {
	strip.Splice(0, strip.Len(), file)
}

func baseName(h *history, base int) string {
	if base >= 0 {
		return h.names[base]
	}
	return "none"
}

// rebase replays the commits that `branch` has and `onto` has not on top of `onto`. Return the new tip
// of the branch, or -1 if the replay stopped at a conflict.
func rebase(h *history, branch, onto int, before, after, tip *algoviz.Text, t *algoviz.Tracer) int {
	base := mergeBase(h, onto, branch)
	t.Set("merge base", baseName(h, base))
	if base == onto {
		t.Note(h.names[branch] + " already starts from " + h.names[onto] + ": there is nothing to replay")
		return branch
	}
	todo := []int{} // the commits to replay, oldest first
	for c := branch; c != base; c = h.parent[c] {
		todo = append([]int{c}, todo...)
	}
	at := onto
	for _, c := range todo {
		h.mark(c, "active")
		t.Set("replaying", h.names[c])
		if h.parent[c] >= 0 {
			load(before, h.files[h.parent[c]])
		} else {
			load(before, "")
		}
		load(after, h.files[c])
		applied := replay(before, after, tip, t)
		if applied < 0 {
			h.mark(c, "target")
			return -1
		}
		if applied == 0 {
			h.mark(c, "tree")
			t.Note("The change of " + h.names[c] + " is already in the new base: it is dropped")
			continue
		}
		at = h.add(h.names[c]+"'", at, tip.String(), h.names[c])
		h.mark(at, "done")
		h.mark(c, "path")
		t.Note(h.names[at] + " makes the change of " + h.names[c] + " on a new parent, so it is a new commit: id " +
			h.ids[at] + ", where " + h.names[c] + " is " + h.ids[c])
	}
	return at
}

// merge merges `branch` into `onto`: one three-way merge of the two tips with the merge base as the
// base. Return the merge commit, or -1 at a conflict.
func merge(h *history, branch, onto int, before, after, tip *algoviz.Text, t *algoviz.Tracer) int {
	base := mergeBase(h, onto, branch)
	t.Set("merge base", baseName(h, base))
	if base == onto || base == branch {
		t.Note("One tip is an ancestor of the other: there is nothing to merge")
		if base == onto {
			return branch
		}
		return onto
	}
	if base >= 0 {
		load(before, h.files[base])
	} else {
		load(before, "")
	}
	load(after, h.files[branch])
	if replay(before, after, tip, t) < 0 {
		h.mark(branch, "target")
		return -1
	}
	made := h.addMerge("m", onto, tip.String(), "merge", branch)
	h.mark(made, "done")
	return made
}

// drawing is the history as a picture: the line that leads to `onto`, and anything made by the run, in
// one row, and the other commits in a row below; a commit sits one column to the right of its parent.
func drawing(h *history, onto, firstNew int) algoviz.JSON {
	count := h.size()
	upper := make([]bool, count)
	for k := firstNew; k < count; k++ {
		upper[k] = true
	}
	for c := onto; c >= 0; c = h.parent[c] {
		upper[c] = true
	}
	column := make([]int, count)
	columns := 1
	for k := 0; k < count; k++ {
		if h.parent[k] >= 0 {
			column[k] = column[h.parent[k]] + 1
		}
		columns = max(columns, column[k]+1)
	}
	nodes := []string{}
	edges := []string{}
	for k := 0; k < count; k++ {
		x := (2.0*float64(column[k]) + 1) / (2.0 * float64(columns))
		y := 0.8
		if upper[k] {
			y = 0.25
		}
		nodes = append(nodes, "{\"label\": \""+h.names[k]+"\", \"x\": "+strconv.FormatFloat(x, 'g', -1, 64)+
			", \"y\": "+strconv.FormatFloat(y, 'g', -1, 64)+"}")
		if h.parent[k] >= 0 {
			edges = append(edges, "["+strconv.Itoa(k)+", "+strconv.Itoa(h.parent[k])+"]")
		}
		if h.other[k] >= 0 {
			edges = append(edges, "["+strconv.Itoa(k)+", "+strconv.Itoa(h.other[k])+"]")
		}
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") + "], \"edges\": [" +
		strings.Join(edges, ", ") + "]}")
}

func read(input algoviz.JSON) *history {
	h := &history{}
	for _, commit := range input.Get("commits").Items() {
		above := commit.Get("parent").Str()
		name := commit.Get("name").Str()
		parent := -1
		if above != "" {
			parent = h.indexOf(above)
		}
		h.add(name, parent, commit.Get("file").Str(), name)
	}
	return h
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Not made yet")
	t.Legend("visited", "Ancestor of the new base")
	t.Legend("frontier", "On the branch only")
	t.Legend("pivot", "Merge base")
	t.Legend("active", "Being replayed")
	t.Legend("done", "New commit, and the lines it changed")
	t.Legend("path", "Replayed: the old commit is left behind")
	t.Legend("tree", "Dropped: already in the new base")
	t.Legend("target", "Conflict")
	merging := input.Get("mode").Str() == "merge"
	h := read(input)
	originals := h.size()
	branch := h.indexOf(input.Get("branch").Str())
	onto := h.indexOf(input.Get("onto").Str())
	// A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
	plan := read(input)
	quiet := algoviz.Silent()
	quietBefore := quiet.Text("parent", "")
	quietAfter := quiet.Text("commit", "")
	quietTip := quiet.Text("tip", plan.files[onto])
	if merging {
		merge(plan, branch, onto, quietBefore, quietAfter, quietTip, quiet)
	} else {
		rebase(plan, branch, onto, quietBefore, quietAfter, quietTip, quiet)
	}
	h.picture = t.Graph("history", drawing(plan, onto, originals))
	for k := originals; k < plan.size(); k++ {
		h.mark(k, "rejected")
	}
	before := t.Text("parent", "")
	after := t.Text("commit", "")
	tip := t.Text("new tip", h.files[onto])
	if merging {
		made := merge(h, branch, onto, before, after, tip, t)
		if made < 0 {
			t.Note("The merge stops with a conflict left to resolve by hand")
		} else if made >= originals {
			t.Note("One new commit, m, has two parents, " + h.names[onto] + " and " + h.names[branch] +
				". Nothing was rewritten: every old commit is still in the history, and the history is no" +
				" longer a line")
		}
		return
	}
	made := rebase(h, branch, onto, before, after, tip, t)
	replayed := h.size() - originals
	if made < 0 {
		plural := ""
		if replayed != 1 {
			plural = "s"
		}
		t.Note("The replay stops after " + strconv.Itoa(replayed) + " new commit" + plural +
			". Someone has to resolve the conflict and continue, or give up and go back to " + h.names[branch])
	} else if made >= originals {
		t.Note("The branch now ends at " + h.names[made] + ", in one line after " + h.names[onto] +
			", as if the work had started there. The commits are new ones; the old ones are left behind" +
			" with no branch on them")
	} else if made == onto {
		t.Note("Every change of the branch is already in " + h.names[onto] + ": the branch now ends there")
	}
}
