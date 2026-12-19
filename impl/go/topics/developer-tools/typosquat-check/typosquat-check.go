// Typosquat check: before installing a package, compare its name with the names in a registry of known
// packages. A name that is in the registry passes. A name that is not, but is only an edit or two away from
// one that is, is probably a typo, or a trap registered by someone who counts on that typo. A name that is
// near nothing may have been made up. The edit distance is the classic dynamic programme; two cheap lower
// bounds on it, from the lengths and from the letter counts, skip most of the registry without it.
package typosquatcheck

import (
	"strconv"

	"algoviz"
)

const lengthGapCol = 0 // the columns of the registry table
const letterGapCol = 1
const distanceCol = 2

// lengthGap is the difference in length. Every insertion or deletion changes the length by one, so the
// edit distance is at least this.
func lengthGap(a, b string) int {
	d := len(a) - len(b)
	if d < 0 {
		return -d
	}
	return d
}

// letterGap counts the letters that `a` has too many of and the letters it has too few of, compared with
// `b`. One edit can fix at most one of each, so the edit distance is at least the larger count.
func letterGap(a, b string) int {
	counts := make([]int, 128) // one counter per ASCII character
	for i := 0; i < len(a); i++ {
		counts[a[i]]++
	}
	for i := 0; i < len(b); i++ {
		counts[b[i]]--
	}
	tooMany := 0
	tooFew := 0
	for _, count := range counts {
		if count > 0 {
			tooMany += count
		} else {
			tooFew -= count
		}
	}
	return max(tooMany, tooFew)
}

// editDistance is the fewest single-letter insertions, deletions and substitutions that turn `a` into
// `b`. Cell (i, j) holds the distance between the first i letters of `a` and the first j of `b`.
func editDistance(a, b string, table *algoviz.Grid) int {
	for i := 0; i <= len(a); i++ {
		table.Set(i, 0, i)
	}
	for j := 1; j <= len(b); j++ {
		table.Set(0, j, j)
	}
	for i := 1; i <= len(a); i++ {
		for j := 1; j <= len(b); j++ {
			change := 1
			if a[i-1] == b[j-1] {
				change = 0
			}
			best := table.Value(i-1, j-1) + change  // keep or substitute a letter
			best = min(best, table.Value(i-1, j)+1) // delete a letter of a
			best = min(best, table.Value(i, j-1)+1) // insert a letter of b
			table.Set(i, j, best)
		}
	}
	return table.Value(len(a), len(b))
}

// letters is the row and column headings of a distance table: an empty one, then each letter.
func letters(name string) []string {
	labels := []string{""}
	for i := 0; i < len(name); i++ {
		labels = append(labels, name[i:i+1])
	}
	return labels
}

// check decides whether to trust a package name. It returns a verdict, "known", "near" or "unknown", the
// registry entry the name is or is nearest to (-1 if none is within the limit), and the distance.
func check(proposed string, registry []string, limit int, board *algoviz.Grid, t *algoviz.Tracer) (string, int, int) {
	nearest := -1
	best := limit + 1
	computed := 0 // how many edit distances had to be worked out in full
	for k := 0; k < len(registry); k++ {
		name := registry[k]
		if name == proposed {
			board.Set(k, distanceCol, 0)
			board.Mark(k, distanceCol, "done")
			return "known", k, 0
		}
		gap := lengthGap(proposed, name)
		board.Set(k, lengthGapCol, gap)
		if gap > limit {
			board.Mark(k, lengthGapCol, "rejected")
			continue
		}
		gap = letterGap(proposed, name)
		board.Set(k, letterGapCol, gap)
		if gap > limit {
			board.Mark(k, letterGapCol, "rejected")
			continue
		}
		table := t.Table("distance to "+name, letters(proposed), letters(name))
		distance := editDistance(proposed, name, table)
		computed++
		t.Set("edit distances computed", computed)
		board.Set(k, distanceCol, distance)
		if distance <= limit {
			table.Mark(len(proposed), len(name), "target")
			board.Mark(k, distanceCol, "target")
		} else {
			table.Mark(len(proposed), len(name), "visited")
			board.Mark(k, distanceCol, "visited")
		}
		if distance < best {
			best = distance
			nearest = k
		}
	}
	if nearest >= 0 {
		return "near", nearest, best
	}
	return "unknown", -1, best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "The same name")
	t.Legend("rejected", "Too far already: skipped")
	t.Legend("target", "Near: probably the name that was meant")
	t.Legend("visited", "Not near")
	proposed := input.Get("proposed").Str()
	registry := input.Get("registry").Strs()
	limit := input.Get("max_distance").Int()
	t.Set("proposed name", proposed)
	t.Set("edit distances computed", 0)
	board := t.Table("registry", registry, []string{"length gap", "letter gap", "distance"})
	kind, nearest, distance := check(proposed, registry, limit, board, t)
	switch kind {
	case "known":
		t.Set("verdict", "known")
		t.Note(proposed + " is in the registry: install it")
	case "near":
		t.Set("verdict", "likely typosquat")
		plural := ""
		if distance > 1 {
			plural = "s"
		}
		t.Note(proposed + " is not in the registry, but " + registry[nearest] + " is, " + strconv.Itoa(distance) +
			" edit" + plural +
			" away. Do not install it: this is what a typo, or a package planted to catch one, looks like")
	default:
		t.Set("verdict", "unknown name")
		t.Note(proposed + " is not in the registry and is not within " + strconv.Itoa(limit) +
			" edits of any name in it: it may have been made up. Do not install it without checking where the name came from")
	}
}
