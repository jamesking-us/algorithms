// Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
// it and the text to put in its place. The edit is applied only if the search text occurs exactly
// once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
// which one was meant.
//
// No language model runs here: the edits are scripted, where a real agent's model would write them.
package searchreplaceedit

import (
	"strconv"

	"algoviz"
)

type edit struct {
	search  string
	replace string
}

// findMatches is where the search text occurs in the file. Stops at the second match: two is already too many.
func findMatches(file, search *algoviz.Text) []int {
	n := file.Len()
	m := search.Len()
	var matches []int
	for start := 0; start+m <= n; start++ {
		search.Align(file, start)
		matched := 0
		for matched < m && file.Equal(start+matched, search, matched) {
			matched++
		}
		if matched == m {
			matches = append(matches, start)
			if len(matches) == 2 {
				break
			}
		}
	}
	return matches
}

// applyEdit replaces the one occurrence of the search text. Return where it matched (at most two places
// are reported); the file changes only if that is exactly one place.
func applyEdit(file, search *algoviz.Text, replacement string) []int {
	matches := findMatches(file, search)
	if len(matches) == 1 {
		at := matches[0]
		search.Align(file, at)
		file.Splice(at, search.Len(), replacement)
		for i := at; i < at+len(replacement); i++ {
			file.Mark(i, "done")
		}
	}
	return matches
}

// applyAll applies the edits one after another, each to the file the earlier ones left. Return the number
// of matches each edit found (2 stands for two or more).
func applyAll(file *algoviz.Text, edits []edit, t *algoviz.Tracer) []int {
	search := t.Text("search", "")
	replace := t.Text("replace", "")
	var counts []int
	applied := 0
	for k := 0; k < len(edits); k++ {
		e := edits[k]
		if len(counts) > 0 && counts[len(counts)-1] == 2 {
			file.Range("first match", 0, -1) // the refused edit's two matches are no longer shown
			file.Range("second match", 0, -1)
		}
		search.Splice(0, search.Len(), e.search)
		replace.Splice(0, replace.Len(), e.replace)
		matches := applyEdit(file, search, e.replace)
		name := "edit " + strconv.Itoa(k+1)
		if len(matches) == 1 {
			applied++
			t.Set(name, "applied at position "+strconv.Itoa(matches[0]))
		} else if len(matches) == 0 {
			t.Set(name, "refused, no match")
			t.Note("Edit " + strconv.Itoa(k+1) + ": the search text is nowhere in the file. The file is not what the edit " +
				"was written against, so the edit is refused and nothing changes")
		} else {
			file.Range("first match", matches[0], matches[0]+search.Len()-1)
			file.Range("second match", matches[1], matches[1]+search.Len()-1)
			t.Set(name, "refused, more than one match")
			t.Note("Edit " + strconv.Itoa(k+1) + ": the search text matches at position " + strconv.Itoa(matches[0]) +
				" and again at " + strconv.Itoa(matches[1]) + ", and nothing says which was meant. The edit is refused and nothing changes")
		}
		counts = append(counts, len(matches))
		t.Set("edits applied", strconv.Itoa(applied)+" of "+strconv.Itoa(k+1))
	}
	return counts
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Replaced")
	file := t.Text("file", input.Get("file").Str())
	var edits []edit
	for _, item := range input.Get("edits").Items() {
		edits = append(edits, edit{item.Get("search").Str(), item.Get("replace").Str()})
	}
	applyAll(file, edits, t)
}
