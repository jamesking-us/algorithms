// Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
// it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
// its runs are merged into the level below, keeping only the newest version of each key. A lookup
// searches the memtable, then the runs from newest to oldest, and stops at the first match.
package lsmtree

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	files  = 5 // slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
	levels = 3 // level 2 is the bottom
)

// entry is a key and its value; an entry without a value is a tombstone, which records that the
// key was deleted.
type entry struct {
	key      int
	value    int
	hasValue bool
}

type lsmTree struct {
	t        *algoviz.Tracer
	capacity int // entries the memtable holds before it is flushed
	l0Runs   int // runs level 0 may hold before it is merged into level 1
	l1Size   int // entries level 1 may hold before it is merged into level 2
	tables   *algoviz.Buckets
	entries  [][]entry // what each table holds, in the order shown
	levels   [][]int   // the tables of each level, newest first
	unused   []int
}

func newLsmTree(t *algoviz.Tracer, capacity, l0Runs, l1Size int) *lsmTree {
	tree := &lsmTree{t: t, capacity: capacity, l0Runs: l0Runs, l1Size: l1Size}
	names := []string{"mem"}
	for k := 1; k <= files; k++ {
		names = append(names, "sst "+strconv.Itoa(k))
		tree.unused = append(tree.unused, k)
	}
	tree.tables = t.Buckets("tables", 1+files, names...)
	tree.entries = make([][]entry, 1+files)
	tree.levels = make([][]int, levels)
	return tree
}

// write puts a key, or without a value deletes it, by writing to the memtable.
func (tree *lsmTree) write(key, value int, hasValue bool) {
	for i := 0; i < len(tree.entries[0]); i++ {
		if tree.tables.Key(0, i) == key {
			if hasValue && tree.entries[0][i].hasValue {
				tree.tables.SetValue(0, i, value)
				tree.entries[0][i] = entry{key, value, true}
				return
			}
			tree.tables.Remove(0, i) // a tombstone replaces a value, or a value a tombstone
			tree.entries[0] = slices.Delete(tree.entries[0], i, i+1)
			break
		}
	}
	tree.add(0, entry{key, value, hasValue})
	if len(tree.entries[0]) == tree.capacity {
		tree.flush()
	}
}

func (tree *lsmTree) add(table int, e entry) {
	if e.hasValue {
		tree.tables.PutValue(table, e.key, e.value)
	} else {
		tree.tables.PutLabelled(table, e.key, strconv.Itoa(e.key)+": del")
	}
	tree.entries[table] = append(tree.entries[table], e)
}

func (tree *lsmTree) take(table, i int) entry {
	tree.tables.Remove(table, i)
	e := tree.entries[table][i]
	tree.entries[table] = slices.Delete(tree.entries[table], i, i+1)
	return e
}

// flush writes the full memtable out, in key order, as the newest run of level 0.
func (tree *lsmTree) flush() {
	tree.t.Note("The memtable is full: write it out in key order as a new run in level 0")
	if len(tree.levels[0]) == tree.l0Runs {
		tree.t.Note("Level 0 already holds " + strconv.Itoa(tree.l0Runs) + " runs: first merge them into level 1")
		tree.compact(0)
	}
	run := tree.unused[0]
	tree.unused = slices.Delete(tree.unused, 0, 1)
	for len(tree.entries[0]) > 0 {
		memtable := tree.entries[0]
		smallest := 0
		for i := 1; i < len(memtable); i++ {
			if memtable[i].key < memtable[smallest].key {
				smallest = i
			}
		}
		e := tree.take(0, smallest)
		tree.add(run, e)
	}
	tree.levels[0] = append([]int{run}, tree.levels[0]...)
	tree.showLevels()
}

// compact merges every run of level with the run of the level below into one new run there.
func (tree *lsmTree) compact(level int) {
	inputs := slices.Clone(tree.levels[level]) // newest first
	inputs = append(inputs, tree.levels[level+1]...)
	bottom := true
	for deeper := level + 2; deeper < levels; deeper++ {
		bottom = bottom && len(tree.levels[deeper]) == 0
	}
	out := tree.unused[0]
	tree.unused = slices.Delete(tree.unused, 0, 1)
	tree.t.Enter("compact", "level", level)
	tree.merge(inputs, out, bottom)
	tree.t.Exit()
	tree.unused = append(tree.unused, inputs...)
	slices.Sort(tree.unused)
	tree.levels[level] = nil
	tree.levels[level+1] = []int{out}
	tree.showLevels()
	size := len(tree.entries[out])
	if level+1 == 1 && size > tree.l1Size {
		tree.t.Note("Level 1 holds " + strconv.Itoa(size) + " entries, more than " + strconv.Itoa(tree.l1Size) +
			": merge it into level 2")
		tree.compact(1)
	}
}

// merge is a k-way merge of sorted runs, newest first. For a key in several runs only the newest
// version is kept. At the bottom level nothing older remains, so tombstones go too.
func (tree *lsmTree) merge(inputs []int, out int, bottom bool) {
	for slices.ContainsFunc(inputs, func(run int) bool { return len(tree.entries[run]) > 0 }) {
		heads := make([]int, len(inputs))
		hasHead := make([]bool, len(inputs))
		best := -1
		for j, run := range inputs {
			if len(tree.entries[run]) == 0 {
				continue
			}
			key := tree.tables.Key(run, 0)
			heads[j] = key
			hasHead[j] = true
			if best < 0 || key < heads[best] {
				best = j // on a tie the earlier, newer run wins
			}
		}
		e := tree.take(inputs[best], 0)
		for j := best + 1; j < len(inputs); j++ {
			if hasHead[j] && heads[j] == e.key {
				tree.take(inputs[j], 0) // an older version of the same key: superseded
			}
		}
		if e.hasValue || !bottom {
			tree.add(out, e)
		} else {
			tree.t.Note("The tombstone for " + strconv.Itoa(e.key) + " has nothing older below it left to hide: drop it")
		}
	}
}

// get returns the newest value of a key, and false if it was deleted or never written.
func (tree *lsmTree) get(key int) (int, bool) {
	tree.t.Set("looking up", key)
	tree.t.Set("runs searched", 0)
	memtable := tree.entries[0]
	for i := range memtable {
		if tree.tables.Key(0, i) == key {
			return tree.answer(key, memtable[i], "memtable")
		}
	}
	searched := 0
	for level := 0; level < levels; level++ {
		for _, run := range tree.levels[level] {
			tree.tables.Probe(run)
			searched++
			tree.t.Set("runs searched", searched)
			lo := 0
			hi := len(tree.entries[run]) - 1
			for lo <= hi {
				mid := (lo + hi) / 2
				found := tree.tables.Key(run, mid)
				if found == key {
					return tree.answer(key, tree.entries[run][mid], "sst "+strconv.Itoa(run))
				}
				if found < key {
					lo = mid + 1
				} else {
					hi = mid - 1
				}
			}
		}
	}
	tree.t.Set("result", "not found")
	return 0, false
}

// answer reports the first match, which is the newest version, and searches no further.
func (tree *lsmTree) answer(key int, e entry, where string) (int, bool) {
	if !e.hasValue {
		tree.t.Set("result", "deleted, in "+where)
		tree.t.Note("A tombstone for " + strconv.Itoa(key) + " in " + where + ": the key is deleted, whatever older runs hold")
	} else {
		tree.t.Set("result", strconv.Itoa(e.value)+", in "+where)
	}
	return e.value, e.hasValue
}

// showLevels shows which tables make up each level, newest first: what a lookup reads to know
// where to search.
func (tree *lsmTree) showLevels() {
	var shown []string
	for level := 0; level < levels; level++ {
		var runs []string
		for _, run := range tree.levels[level] {
			runs = append(runs, "sst "+strconv.Itoa(run))
		}
		text := "-"
		if len(runs) > 0 {
			text = strings.Join(runs, ", ")
		}
		shown = append(shown, "L"+strconv.Itoa(level)+": "+text)
	}
	tree.t.Set("levels", strings.Join(shown, "  "))
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tree := newLsmTree(t, input.Get("memtable").Int(), input.Get("level0_runs").Int(), input.Get("level1_size").Int())
	tree.showLevels()
	for _, step := range input.Get("operations").Items() {
		kind := step.At(0).Str()
		key := step.At(1).Int()
		switch kind {
		case "put":
			tree.write(key, step.At(2).Int(), true)
		case "delete":
			tree.write(key, 0, false)
		case "get":
			tree.get(key)
		default:
			panic("unknown operation: " + kind)
		}
	}
}
