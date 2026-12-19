// Dependency resolution: choose one version of every package that is needed so that each range
// written by a chosen version is met. Backtracking does it: take the next package something needs, try its
// versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
// write down which earlier choices caused it. Those choices can never appear together in a solution, so
// the search jumps straight back to one of them and never walks into the same dead end again.
package dependencyresolution

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// need is one need of a version: a package, and the lowest and highest version of it that is accepted.
type need struct {
	pkg     int
	lowest  int
	highest int
}

// choice is a package and the place of one of its versions.
type choice struct {
	pkg   int
	place int
}

// registry is what can be installed: packages, their versions (newest first), and for each version the
// packages it needs, each with the lowest and highest version it accepts.
type registry struct {
	names    []string
	versions [][]int
	needs    [][][]need // needs[p][i]: what version number i of package p needs
}

func newRegistry(packages algoviz.JSON) *registry {
	r := &registry{}
	for _, entry := range packages.Items() {
		r.names = append(r.names, entry.Get("name").Str())
	}
	for _, entry := range packages.Items() {
		listed := []int{}
		wanted := [][]need{}
		for _, release := range entry.Get("versions").Items() {
			wants := []need{}
			for _, n := range release.Get("needs").Items() {
				wants = append(wants, need{slices.Index(r.names, n.At(0).Str()), n.At(1).Int(), n.At(2).Int()})
			}
			version := release.Get("version").Int()
			at := 0 // keep the versions in falling order: an insertion sort
			for at < len(listed) && listed[at] > version {
				at++
			}
			listed = slices.Insert(listed, at, version)
			wanted = slices.Insert(wanted, at, wants)
		}
		r.versions = append(r.versions, listed)
		r.needs = append(r.needs, wanted)
	}
	return r
}

func (r *registry) size() int {
	return len(r.names)
}

// count is how many versions package p has.
func (r *registry) count(p int) int {
	return len(r.versions[p])
}

func (r *registry) version(p, i int) int {
	return r.versions[p][i]
}

func (r *registry) newest() int {
	best := 0
	for _, listed := range r.versions {
		best = max(best, listed[0])
	}
	return best
}

type resolver struct {
	registry  *registry
	learn     bool
	table     *algoviz.Grid
	learned   *algoviz.Grid // nil when nothing is learned
	t         *algoviz.Tracer
	chosen    []int      // for each package the place of its chosen version, or -1
	order     []int      // the packages in the order they were chosen
	conflicts [][]choice // learned: choices that cannot all be made together
	used      []int      // how often each learned conflict has ruled a version out
	attempts  int
}

func newResolver(r *registry, learn bool, table, learned *algoviz.Grid, t *algoviz.Tracer) *resolver {
	chosen := make([]int, r.size())
	for p := range chosen {
		chosen[p] = -1
	}
	return &resolver{registry: r, learn: learn, table: table, learned: learned, t: t, chosen: chosen}
}

// column is the column of the table that shows version number i of a package.
func (s *resolver) column(p, i int) int {
	return s.registry.newest() - s.registry.version(p, i)
}

func (s *resolver) version(p int) int {
	return s.registry.version(p, s.chosen[p])
}

// nextNeeded is the first package that a chosen version needs and that has no version chosen yet, and
// the package that needs it; (-1, -1) when every need is met. The first package of all is the root.
func (s *resolver) nextNeeded() (int, int) {
	if len(s.order) == 0 {
		return 0, -1
	}
	for _, q := range s.order {
		for _, n := range s.registry.needs[q][s.chosen[q]] {
			if s.chosen[n.pkg] < 0 {
				return n.pkg, q
			}
		}
	}
	return -1, -1
}

// clash is a chosen package whose range version i of package p breaks, or that breaks a range of that
// version; -1 if it fits with every choice made so far.
func (s *resolver) clash(p, i int) int {
	v := s.registry.version(p, i)
	for _, q := range s.order {
		for _, n := range s.registry.needs[q][s.chosen[q]] {
			if n.pkg == p && (v < n.lowest || v > n.highest) {
				return q
			}
		}
		for _, n := range s.registry.needs[p][i] {
			if n.pkg == q && (s.version(q) < n.lowest || s.version(q) > n.highest) {
				return q
			}
		}
	}
	return -1
}

// ruledOut is a learned conflict that choosing version i of package p would complete, or -1.
func (s *resolver) ruledOut(p, i int) int {
	for k := 0; k < len(s.conflicts); k++ {
		complete := true
		for _, c := range s.conflicts[k] {
			var made bool
			if c.pkg == p {
				made = c.place == i
			} else {
				made = s.chosen[c.pkg] == c.place
			}
			if !made {
				complete = false
			}
		}
		if complete {
			return k
		}
	}
	return -1
}

// learnConflict records that the choices blamed leave package p without a version.
func (s *resolver) learnConflict(blame []bool, p int) {
	conflict := []choice{}
	parts := []string{}
	for _, q := range s.order {
		if blame[q] {
			conflict = append(conflict, choice{q, s.chosen[q]})
			parts = append(parts, s.registry.names[q]+" "+strconv.Itoa(s.version(q)))
		}
	}
	s.conflicts = append(s.conflicts, conflict)
	s.used = append(s.used, 0)
	text := strings.Join(parts, " + ")
	if s.learned != nil {
		if text == "" {
			text = "whatever is chosen"
		}
		row := s.learned.AddRow(text + ": no " + s.registry.names[p])
		s.learned.Set(row, 0, 0)
	}
}

// solve chooses versions until nothing more is needed. Return nil on success. On failure return the
// packages whose present choices are to blame: with those choices there is no solution.
func (s *resolver) solve() []bool {
	p, by := s.nextNeeded()
	if p < 0 {
		return nil
	}
	blame := make([]bool, s.registry.size())
	if by >= 0 {
		blame[by] = true
	}
	for i := 0; i < s.registry.count(p); i++ {
		q := s.clash(p, i)
		if q >= 0 {
			blame[q] = true
			s.table.Mark(p, s.column(p, i), "target")
			continue
		}
		known := -1
		if s.learn {
			known = s.ruledOut(p, i)
		}
		if known >= 0 {
			for _, c := range s.conflicts[known] {
				if c.pkg != p {
					blame[c.pkg] = true
				}
			}
			s.table.Mark(p, s.column(p, i), "visited")
			s.used[known]++
			if s.learned != nil {
				s.learned.Set(known, 0, s.used[known])
			}
			continue
		}
		s.chosen[p] = i
		s.order = append(s.order, p)
		s.attempts++
		s.t.Set("versions tried", s.attempts)
		s.table.Mark(p, s.column(p, i), "done")
		below := s.solve()
		if below == nil {
			return nil
		}
		s.order = s.order[:len(s.order)-1]
		s.chosen[p] = -1
		s.table.Mark(p, s.column(p, i), "frontier")
		if s.learn && !below[p] {
			s.forget(p)
			return below // the dead end did not depend on p at all: no other version of p can help
		}
		for other := 0; other < len(blame); other++ {
			if below[other] && other != p {
				blame[other] = true
			}
		}
	}
	s.forget(p)
	if s.learn {
		s.learnConflict(blame, p)
	}
	return blame
}

// forget: going back past package p, what was found out about its versions held only for the choices
// made before it.
func (s *resolver) forget(p int) {
	for i := 0; i < s.registry.count(p); i++ {
		s.table.Mark(p, s.column(p, i), "idle")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Chosen")
	t.Legend("target", "Clashes with a choice already made")
	t.Legend("frontier", "Tried: led to a dead end")
	t.Legend("visited", "Skipped: a learned conflict rules it out")
	r := newRegistry(input.Get("packages"))
	learn := input.Get("learn").Bool()
	newest := r.newest()
	columns := []string{}
	for c := 0; c < newest; c++ {
		columns = append(columns, "v"+strconv.Itoa(newest-c))
	}
	table := t.Table("versions", r.names, columns)
	for p := 0; p < r.size(); p++ {
		for _, v := range r.versions[p] {
			table.Set(p, newest-v, v)
		}
	}
	var learned *algoviz.Grid
	if learn {
		learned = t.Table("learned conflicts", []string{}, []string{"times used"})
	}
	s := newResolver(r, learn, table, learned, t)
	t.Set("versions tried", 0)
	failed := s.solve()
	if failed == nil {
		picked := []string{}
		for _, p := range s.order {
			picked = append(picked, r.names[p]+" "+strconv.Itoa(s.version(p)))
		}
		t.Note("Solved after trying " + strconv.Itoa(s.attempts) + " versions: " + strings.Join(picked, ", "))
	} else if learn {
		t.Note("There is no solution, found after trying " + strconv.Itoa(s.attempts) +
			" versions. The learned conflicts, read from the top, are the explanation: each follows from" +
			" the ranges and the lines above it")
	} else {
		t.Note("There is no solution, found after trying " + strconv.Itoa(s.attempts) + " versions")
	}
}
