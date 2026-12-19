// Git object store: every object is kept under the hash of its own content. A blob is the content of
// one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
// parent commits and a message. Writing content that is already there finds the same hash and stores
// nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest.
package gitobjectstore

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

// link: one object names another: the object, the object it names, and under which name.
type link struct {
	source int
	target int
	name   string
}

// file is a file of a snapshot: its name and its content.
type file struct {
	name    string
	content string
}

// step is one step of the history: a commit to make.
type step struct {
	name    string
	branch  string
	parents []string
	files   []file
}

// store is the objects, each found by the hash of its content. With a picture, every write is shown on
// it.
type store struct {
	hashes   []int
	contents []string
	links    []link
	touched  []int // what the commit being made has written or found
	found    int   // how many writes found their object already stored
	picture  *algoviz.Graph
	t        *algoviz.Tracer
}

func (s *store) size() int {
	return len(s.hashes)
}

// put stores this content under its hash, unless an object with that hash is already there. Return the
// object's number.
func (s *store) put(content string) int {
	h := fold16(fnv1a(content))
	s.t.Set("content", content)
	s.t.Set("hash", hex4(h))
	for k := 0; k < len(s.hashes); k++ {
		if s.hashes[k] == h {
			s.found++
			s.show(k, "path")
			return k
		}
	}
	s.hashes = append(s.hashes, h)
	s.contents = append(s.contents, content)
	s.show(len(s.hashes)-1, "done")
	return len(s.hashes) - 1
}

// link records that object `source` names object `target`. This is already said by the content of
// `source`; the list is kept for the picture.
func (s *store) link(source, target int, name string) {
	s.links = append(s.links, link{source, target, name})
	if s.picture != nil {
		s.picture.MarkEdge(source, target, "visited")
		s.picture.LabelEdge(source, target, name)
	}
}

func (s *store) show(k int, state string) {
	s.touched = append(s.touched, k)
	if s.picture != nil {
		s.picture.MarkNode(k, state)
	}
}

// settle: the commit is made: what it wrote or found is now simply in the store.
func (s *store) settle() {
	if s.picture != nil {
		for _, k := range s.touched {
			s.picture.MarkNode(k, "visited")
		}
	}
	s.touched = nil
}

// byName is the files in order of name (an insertion sort), so that one directory always gives one
// listing.
func byName(files []file) []file {
	ordered := slices.Clone(files)
	for i := 1; i < len(ordered); i++ {
		j := i
		for j > 0 && ordered[j].name < ordered[j-1].name {
			ordered[j], ordered[j-1] = ordered[j-1], ordered[j]
			j--
		}
	}
	return ordered
}

// commit writes a snapshot: a blob for each file, a tree that lists them, and a commit that names the
// tree and the parent commits. Return the commit object's number.
func commit(s *store, message string, files []file, parents []int) int {
	var listing strings.Builder
	listing.WriteString("tree")
	names := []string{} // for each different blob in the tree, the file names it is listed under
	blobs := []int{}
	for _, f := range byName(files) {
		blob := s.put("blob " + f.content)
		listing.WriteString(" " + f.name + "=" + hex4(s.hashes[blob]))
		seen := slices.Index(blobs, blob)
		if seen >= 0 {
			names[seen] = names[seen] + ", " + f.name // two files with the same content are one blob
		} else {
			blobs = append(blobs, blob)
			names = append(names, f.name)
		}
	}
	stored := s.size()
	tree := s.put(listing.String())
	if tree == stored { // a new tree
		for k := 0; k < len(blobs); k++ {
			s.link(tree, blobs[k], names[k])
		}
	}
	text := "commit " + message + " tree=" + hex4(s.hashes[tree])
	for _, parent := range parents {
		text += " parent=" + hex4(s.hashes[parent])
	}
	stored = s.size()
	made := s.put(text)
	if made == stored {
		s.link(made, tree, "tree")
		for _, parent := range parents {
			s.link(made, parent, "parent")
		}
	}
	return made
}

// play makes every commit of the history, in order. Return the object number of each commit.
func play(history []step, s *store, t *algoviz.Tracer) []int {
	made := []int{}
	names := []string{}
	for _, st := range history {
		names = append(names, st.name)
	}
	for _, st := range history {
		parents := []int{}
		for _, parent := range st.parents {
			parents = append(parents, made[slices.Index(names, parent)])
		}
		before := s.size()
		found := s.found
		t.Set("commit", st.name)
		made = append(made, commit(s, st.name, st.files, parents))
		t.Set("objects stored", s.size())
		wrote := s.size() - before
		if s.found > found {
			plural := ""
			if wrote != 1 {
				plural = "s"
			}
			t.Note(st.name + " wrote " + strconv.Itoa(wrote) + " new object" + plural + " and found " +
				strconv.Itoa(s.found-found) + " already stored")
		} else {
			t.Note(st.name + " wrote " + strconv.Itoa(wrote) + " new objects: nothing it needed was stored yet")
		}
		s.settle()
	}
	return made
}

func number(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

// drawing is where each object goes in the picture: commits in a row at the top, the tree of each under
// its first commit, blobs along the bottom.
func drawing(history []step, plan *store, commits []int) algoviz.JSON {
	count := plan.size()
	x := make([]float64, count)
	y := make([]float64, count)
	isCommit := make([]bool, count)
	isTree := make([]bool, count)
	for i := 0; i < len(commits); i++ {
		isCommit[commits[i]] = true
		x[commits[i]] = (2.0*float64(i) + 1) / (2.0 * float64(len(commits)))
		if history[i].branch == "main" {
			y[commits[i]] = 0.08
		} else {
			y[commits[i]] = 0.3
		}
	}
	trees := 0
	for _, l := range plan.links {
		if l.name == "tree" && !isTree[l.target] {
			isTree[l.target] = true
			trees++
			x[l.target] = x[l.source]
			y[l.target] = 0.62
		}
	}
	blobs := count - len(commits) - trees
	seen := 0
	nodes := []string{}
	for k := 0; k < count; k++ {
		if !isCommit[k] && !isTree[k] {
			x[k] = (2.0*float64(seen) + 1) / (2.0 * float64(blobs))
			y[k] = 0.94
			seen++
		}
		nodes = append(nodes, "{\"label\": \""+hex4(plan.hashes[k])+"\", \"x\": "+number(x[k])+", \"y\": "+number(y[k])+"}")
	}
	edges := []string{}
	for _, l := range plan.links {
		edges = append(edges, "["+strconv.Itoa(l.source)+", "+strconv.Itoa(l.target)+"]")
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") + "], \"edges\": [" +
		strings.Join(edges, ", ") + "]}")
}

func read(input algoviz.JSON) []step {
	history := []step{}
	for _, entry := range input.Get("commits").Items() {
		parents := entry.Get("parents").Strs()
		files := []file{}
		for _, f := range entry.Get("files").Items() {
			files = append(files, file{f.At(0).Str(), f.At(1).Str()})
		}
		history = append(history, step{entry.Get("name").Str(), entry.Get("branch").Str(), parents, files})
	}
	return history
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Not written yet")
	t.Legend("done", "Written by this commit")
	t.Legend("path", "Already stored: found by its hash, not written again")
	t.Legend("visited", "In the store")
	history := read(input)
	// A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
	plan := &store{t: algoviz.Silent()}
	commits := play(history, plan, algoviz.Silent())
	picture := t.Graph("objects", drawing(history, plan, commits))
	for k := 0; k < picture.Size(); k++ {
		picture.MarkNode(k, "rejected")
	}
	s := &store{picture: picture, t: t}
	play(history, s, t)
	whole := 0
	for _, st := range history {
		whole += 2 + len(st.files)
	}
	plural := ""
	if len(history) != 1 {
		plural = "s"
	}
	t.Note(strconv.Itoa(len(history)) + " snapshot" + plural + " stored whole would be " + strconv.Itoa(whole) +
		" objects. Stored by content they are " + strconv.Itoa(s.size()))
}
