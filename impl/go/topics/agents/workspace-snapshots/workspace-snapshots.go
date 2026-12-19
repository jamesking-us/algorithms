// Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
// once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
// root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
// taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
// branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
// not in the tree and no rewind brings it back. The steps are scripted; no agent runs here.
package workspacesnapshots

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	filesCol  = 0
	copiedCol = 1
	fullCol   = 2 // the columns of the cost table
)

// entry is a file or a directory in one or more versions of the workspace. Never changed once the step
// that made it is over.
type entry struct {
	name     string
	version  int      // of a file's content; 0 for a directory
	children []*entry // nil for a file
	madeIn   int      // the step that made this entry
	node     *algoviz.Node
}

// fileVersion is a file's path and the version of its content.
type fileVersion struct {
	path    string
	version int
}

func holds(entries []*entry, e *entry) bool {
	for _, other := range entries {
		if other == e {
			return true
		}
	}
	return false
}

func pictures(children []*entry) []*algoviz.Node {
	nodes := []*algoviz.Node{}
	for _, child := range children {
		nodes = append(nodes, child.node)
	}
	return nodes
}

type workspace struct {
	nodes     *algoviz.Nodes
	all       []*entry // every entry that still exists, in the order made
	step      int
	fresh     []*entry // the entries the last step made
	current   *entry
	snapshots []*entry
}

func newWorkspace(t *algoviz.Tracer, spec algoviz.JSON) *workspace {
	w := &workspace{nodes: t.Nodes("workspace", "tree")}
	w.current = w.build(spec)
	w.nodes.Pointer("head", w.current.node)
	return w
}

func (w *workspace) make(name string, version int, children []*entry) *entry {
	e := &entry{name, version, children, w.step, w.nodes.Create(version, name)}
	if children != nil {
		e.node.SetChildren(pictures(children))
	}
	w.all = append(w.all, e)
	return e
}

func (w *workspace) build(spec algoviz.JSON) *entry {
	name := spec.Get("name").Str()
	if !spec.Has("children") {
		return w.make(name, 1, nil)
	}
	children := []*entry{}
	for _, child := range spec.Get("children").Items() {
		children = append(children, w.build(child))
	}
	return w.make(name, 0, children)
}

// count is the number of entries in the tree under `e`: what a full copy would have to make.
func (w *workspace) count(e *entry) int {
	total := 1
	if e.children != nil {
		for _, child := range e.children {
			total += w.count(child)
		}
	}
	return total
}

// snapshot remembers the current tree. Nothing is copied: a snapshot is its root. Returns its number;
// if nothing has changed since the last snapshot, that one is returned.
func (w *workspace) snapshot() int {
	for k := 0; k < len(w.snapshots); k++ {
		if w.snapshots[k] == w.current {
			return k
		}
	}
	w.snapshots = append(w.snapshots, w.current)
	w.current.node.Note("s" + strconv.Itoa(len(w.snapshots)-1))
	return len(w.snapshots) - 1
}

func (w *workspace) beginStep() {
	for _, e := range w.fresh {
		e.node.Mark("idle")
	}
	w.fresh = nil
	w.step++
}

// write gives the file at `path` new content, in a new version of the tree.
func (w *workspace) write(path []string) {
	root := w.writeAt(w.current, path, 0)
	if root != w.current {
		w.current = root
		w.nodes.Pointer("head", root.node)
	}
}

// writeAt is a version of `e` in which the file at path[depth..] is new. Entries this step has already
// made are its own to change; anything older is copied, sharing all its other children.
func (w *workspace) writeAt(e *entry, path []string, depth int) *entry {
	if depth == len(path) {
		leaf := w.make(e.name, e.version+1, nil)
		leaf.node.Note("v" + strconv.Itoa(leaf.version))
		w.markFresh(leaf)
		return leaf
	}
	k := 0
	for e.children[k].name != path[depth] {
		k++
	}
	changed := w.writeAt(e.children[k], path, depth+1)
	if e.madeIn == w.step {
		if changed != e.children[k] {
			e.children[k] = changed
			e.node.SetChildren(pictures(e.children))
		}
		return e
	}
	children := slices.Clone(e.children)
	children[k] = changed
	copied := w.make(e.name, 0, children)
	w.markFresh(copied)
	return copied
}

func (w *workspace) markFresh(e *entry) {
	e.node.Mark("frontier")
	w.fresh = append(w.fresh, e)
}

// rewind goes back to a snapshot: move the pointer. Entries that no snapshot and no current tree
// reaches any more are released. Returns how many were.
func (w *workspace) rewind(snapshot int) int {
	w.current = w.snapshots[snapshot]
	w.nodes.Pointer("head", w.current.node)
	var reached []*entry
	for _, root := range w.snapshots {
		reach(root, &reached)
	}
	var kept []*entry
	released := 0
	for _, e := range w.all {
		if holds(reached, e) {
			kept = append(kept, e)
		} else {
			w.nodes.Free(e.node)
			released++
		}
	}
	w.all = kept
	var stillFresh []*entry
	for _, e := range w.fresh {
		if holds(kept, e) {
			stillFresh = append(stillFresh, e)
		}
	}
	w.fresh = stillFresh
	return released
}

func reach(e *entry, reached *[]*entry) {
	if holds(*reached, e) {
		return
	}
	*reached = append(*reached, e)
	if e.children != nil {
		for _, child := range e.children {
			reach(child, reached)
		}
	}
}

// files lists every file under `e` with the version of its content, untraced.
func (w *workspace) files(e *entry, path string, found *[]fileVersion) {
	if e.children == nil {
		*found = append(*found, fileVersion{path, e.version})
		return
	}
	for _, child := range e.children {
		childPath := path + "/" + child.name
		if path == "" {
			childPath = child.name
		}
		w.files(child, childPath, found)
	}
}

// runSteps carries out the scripted steps and returns the entries copied in all and what full copies
// would have cost. `outbox` may be nil.
func runSteps(w *workspace, steps algoviz.JSON, cost, outbox *algoviz.Grid, t *algoviz.Tracer) (int, int) {
	copiedTotal := 0
	fullTotal := 0
	var sentRows []int  // rows of the outbox
	var sentAfter []int // the snapshot each message was sent after
	shown := 0          // the number of snapshots last shown
	for _, step := range steps.Items() {
		kind := step.Get("do").Str()
		if kind == "rewind" {
			to := step.Get("to").Int()
			keep := step.Get("keep").Bool()
			if keep {
				kept := w.snapshot()
				t.Note("Keep this attempt as snapshot s" + strconv.Itoa(kept) + ", then go back to s" + strconv.Itoa(to) +
					" to try another way")
				shown = len(w.snapshots)
				t.Set("snapshots", shown)
			}
			released := w.rewind(to)
			if !keep {
				t.Note("Rewind to s" + strconv.Itoa(to) + ": the pointer moves back, and the " + strconv.Itoa(released) +
					" entries only the abandoned step made are released")
			}
			stillSent := 0
			for k := 0; k < len(sentRows); k++ {
				if sentAfter[k] >= to && outbox != nil {
					outbox.Mark(sentRows[k], 0, "target")
					stillSent++
				}
			}
			if stillSent > 0 {
				t.Note("What was sent after that snapshot is not in the tree: the rewind restores every file and " +
					"leaves the message sent")
			}
			continue
		}
		before := w.snapshot()
		if len(w.snapshots) != shown {
			shown = len(w.snapshots)
			t.Set("snapshots", shown)
		}
		w.beginStep()
		if kind == "send" && outbox != nil {
			sentRow := outbox.AddRow(step.Get("text").Str())
			outbox.Set(sentRow, 0, w.step)
			sentRows = append(sentRows, sentRow)
			sentAfter = append(sentAfter, before)
			continue
		}
		full := w.count(w.current)
		paths := step.Get("paths")
		for _, path := range paths.Items() {
			w.write(strings.Split(path.Str(), "/"))
		}
		copied := len(w.fresh)
		row := cost.AddRow("step " + strconv.Itoa(w.step) + ": " + step.Get("what").Str())
		cost.Set(row, filesCol, paths.Len())
		cost.Set(row, copiedCol, copied)
		cost.Set(row, fullCol, full)
		copiedTotal += copied
		fullTotal += full
		if copied == full {
			t.Note("Every file changed, so every directory above them is copied too: " + strconv.Itoa(copied) +
				" new entries, the same as a full copy. Nothing is shared with the snapshot")
		}
	}
	return copiedTotal, fullTotal
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "New in this step")
	t.Legend("target", "Outside the workspace: a rewind cannot undo it")
	w := newWorkspace(t, input.Get("workspace"))
	cost := t.Table("cost", []string{}, []string{"files written", "entries copied", "full copy"})
	sends := false
	for _, step := range input.Get("steps").Items() {
		sends = sends || step.Get("do").Str() == "send"
	}
	var outbox *algoviz.Grid
	if sends {
		outbox = t.Table("sent messages", []string{}, []string{"step"})
	}
	copiedTotal, fullTotal := runSteps(w, input.Get("steps"), cost, outbox, t)
	t.Set("entries copied in all", copiedTotal)
	t.Set("full copies would be", fullTotal)
	var files []fileVersion
	w.files(w.current, "", &files)
	var changed []string
	for _, file := range files {
		if file.version > 1 {
			changed = append(changed, file.path+" v"+strconv.Itoa(file.version))
		}
	}
	versions := slices.Clone(w.snapshots)
	if !holds(versions, w.current) {
		versions = append(versions, w.current)
	}
	held := 0
	for _, root := range versions {
		held += w.count(root)
	}
	ending := "every file as it began"
	if len(changed) > 0 {
		ending = strings.Join(changed, ", ")
	}
	t.Note("The workspace ends with " + ending + ". The " + strconv.Itoa(len(versions)) +
		" versions still kept (the snapshots and the workspace as it is now) are held in " + strconv.Itoa(len(w.all)) +
		" entries; as separate copies they would take " + strconv.Itoa(held))
}
