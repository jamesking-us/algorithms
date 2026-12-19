// Trigram index for code search: to find a string in many files without reading them all, index every
// file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
// occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
// posting lists gives the only files that can match. They are candidates, not answers: each is then read
// to confirm, because the trigrams may all be there without being next to each other.
package trigramcodesearch

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// trigrams is the distinct three-character pieces of a text, in order of first appearance.
func trigrams(text string) []string {
	found := []string{}
	for i := 0; i+3 <= len(text); i++ {
		piece := text[i : i+3]
		if !slices.Contains(found, piece) {
			found = append(found, piece)
		}
	}
	return found
}

// buildIndex is the posting list of every trigram: the numbers of the files that contain it, ascending.
func buildIndex(contents []string) map[string][]int {
	index := map[string][]int{}
	for file := 0; file < len(contents); file++ {
		for _, piece := range trigrams(contents[file]) {
			index[piece] = append(index[piece], file)
		}
	}
	return index
}

// intersect is the numbers in both of two ascending lists, found by walking the two together.
func intersect(a, b []int) []int {
	both := []int{}
	i := 0
	j := 0
	for i < len(a) && j < len(b) {
		left := a[i]
		right := b[j]
		if left == right {
			both = append(both, left)
			i++
			j++
		} else if left < right {
			i++
		} else {
			j++
		}
	}
	return both
}

// search finds the files that contain the query. It returns the candidates the index gives and, of
// those, the files that really match.
func search(query string, contents []string, index map[string][]int, lists, files *algoviz.Grid,
	t *algoviz.Tracer) ([]int, []int) {
	candidates := []int{} // without a trigram to look up, every file is a candidate
	for file := 0; file < len(contents); file++ {
		candidates = append(candidates, file)
	}
	t.Set("candidates", len(candidates))
	for _, piece := range trigrams(query) {
		row := lists.AddRow("\"" + piece + "\"")
		posting := index[piece]
		for _, file := range posting {
			lists.SetText(row, file, "x")
		}
		candidates = intersect(candidates, posting)
		for _, file := range candidates {
			lists.Mark(row, file, "frontier")
		}
		t.Set("candidates", len(candidates))
		if len(candidates) == 0 {
			break // no file has every trigram so far: nothing can match
		}
	}
	matches := []int{}
	scanned := 0
	t.Set("files read", scanned)
	for _, file := range candidates { // confirm each candidate by reading it
		files.Mark(file, 0, "active")
		scanned++
		t.Set("files read", scanned)
		if strings.Contains(contents[file], query) {
			matches = append(matches, file)
			files.SetText(file, 0, "yes")
			files.Mark(file, 0, "done")
		} else {
			files.SetText(file, 0, "no")
			files.Mark(file, 0, "path")
		}
	}
	return candidates, matches
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Still a candidate")
	t.Legend("active", "Being read")
	t.Legend("done", "Contains the query")
	t.Legend("path", "Read for nothing")
	names := input.Get("names").Strs()
	contents := input.Get("contents").Strs()
	query := input.Get("query").Str()
	index := buildIndex(contents)
	t.Set("query", "\""+query+"\"")
	t.Set("trigrams in the index", len(index))
	rows := []string{}
	for f := 0; f < len(names); f++ {
		rows = append(rows, names[f]+": "+contents[f])
	}
	files := t.Table("files", rows, []string{"match"})
	lists := t.Table("posting lists", []string{}, names)
	if len(query) < 3 {
		t.Note("The query is shorter than three characters and so has no trigram: the index cannot rule out " +
			"any file, and every file must be read")
	}
	found, matched := search(query, contents, index, lists, files, t)
	candidates := len(found)
	matches := len(matched)
	if len(query) >= 3 && matches < candidates {
		t.Note(strconv.Itoa(candidates-matches) + " of the " + strconv.Itoa(candidates) +
			" candidates had every trigram of the query but not the query: the trigrams were there, just not side by side")
	}
	t.Note(strconv.Itoa(matches) + " of " + strconv.Itoa(len(names)) + " files match, found by reading " +
		strconv.Itoa(candidates) + " of them")
}
