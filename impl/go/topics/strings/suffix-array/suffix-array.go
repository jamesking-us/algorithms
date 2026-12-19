// Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP
// array and a search.
package suffixarray

import (
	"cmp"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const rowRank, rowNext = 0, 1 // the rows of the table of keys: one column for each position of the text
const rowSA, rowLCP = 0, 1    // the rows of the table of sorted suffixes: one column for each place in the order

// suffixArray sorts the suffixes of a non-empty text by prefix doubling.
//
// It returns two tables. Row sa of the second lists the starting positions of the suffixes in
// sorted order; row rank of the first ends as its inverse, the place of every suffix in that order.
func suffixArray(text *algoviz.Text, t *algoviz.Tracer) (keys, order *algoviz.Grid) {
	n := text.Len()
	s := text.String()
	var characters []string
	var places []string
	for i := 0; i < n; i++ {
		characters = append(characters, s[i:i+1])
		places = append(places, strconv.Itoa(i))
	}
	keys = t.Table("keys", []string{"rank", "next"}, characters)
	order = t.Table("sorted", []string{"sa", "lcp"}, places)

	// To begin with, a suffix is ranked by its first character alone.
	t.Note("Rank every suffix by its first character")
	chars := []byte(s)
	slices.Sort(chars)
	letters := string(slices.Compact(chars))
	for i := 0; i < n; i++ {
		keys.Set(rowRank, i, strings.IndexByte(letters, s[i]))
	}

	settled := make([]bool, n) // by place in the order: is the suffix there in its final place?
	k := 1                     // the ranks say how the suffixes compare on their first k characters
	for {
		// The first 2k characters of a suffix are its first k, then the first k of the suffix
		// k places on. A suffix that ends before that gets -1, which sorts before every rank.
		t.Note("Sort by the first " + strconv.Itoa(2*k) + " characters: pair each rank with the rank " + strconv.Itoa(k) + " to its right")
		for i := 0; i < n; i++ {
			if i+k < n {
				keys.Set(rowNext, i, keys.Value(rowRank, i+k))
			} else {
				keys.Set(rowNext, i, -1)
			}
		}
		byPair := make([]int, n)
		for i := 0; i < n; i++ {
			byPair[i] = i
		}
		slices.SortStableFunc(byPair, func(a, b int) int {
			byKey := comparePairs(keys, a, b)
			if byKey != 0 {
				return byKey
			}
			return cmp.Compare(a, b)
		})
		for j := 0; j < n; j++ {
			order.Set(rowSA, j, byPair[j])
		}

		// Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
		ranks := make([]int, n) // by place in the order
		for j := 1; j < n; j++ {
			if comparePairs(keys, byPair[j], byPair[j-1]) == 0 {
				ranks[j] = ranks[j-1]
			} else {
				ranks[j] = ranks[j-1] + 1
			}
		}
		for j := 0; j < n; j++ {
			keys.Set(rowRank, byPair[j], ranks[j])
			alone := (j == 0 || ranks[j-1] != ranks[j]) && (j == n-1 || ranks[j+1] != ranks[j])
			if alone && !settled[j] {
				order.Mark(rowSA, j, "done") // no other suffix shares its rank: it will not move again
				settled[j] = true
			}
		}
		if ranks[n-1] == n-1 {
			break // every suffix has a rank of its own: the order is final
		}
		k *= 2
	}
	return keys, order
}

// comparePairs orders two suffixes by their pairs (rank, next).
func comparePairs(keys *algoviz.Grid, a, b int) int {
	if keys.Value(rowRank, a) != keys.Value(rowRank, b) {
		return cmp.Compare(keys.Value(rowRank, a), keys.Value(rowRank, b))
	}
	return cmp.Compare(keys.Value(rowNext, a), keys.Value(rowNext, b))
}

// lcpArray is Kasai's algorithm: it fills row lcp.
//
// Entry j is the number of leading characters that the suffix in place j shares with the suffix in
// place j - 1, its neighbour in sorted order.
func lcpArray(text *algoviz.Text, keys, order *algoviz.Grid) {
	n := text.Len()
	order.Set(rowLCP, 0, 0) // the first suffix has none before it
	shared := 0
	for i := 0; i < n; i++ { // the suffixes in the order of the text: each is the one before with a character removed
		j := keys.Get(rowRank, i)
		if j == 0 {
			shared = 0
			continue
		}
		neighbour := order.Get(rowSA, j-1)
		text.Range("suffix", i, n-1)
		text.Range("neighbour", neighbour, n-1)
		for i+shared < n && neighbour+shared < n && text.Equal(i+shared, text, neighbour+shared) {
			shared++
		}
		order.Set(rowLCP, j, shared)
		if shared > 0 {
			shared-- // the next suffix keeps all but the first of these characters
		}
	}
	text.Range("suffix", 0, -1)
	text.Range("neighbour", 0, -1)
}

// longestRepeat is the longest substring that occurs at least twice: the largest entry of row lcp.
func longestRepeat(text *algoviz.Text, order *algoviz.Grid, t *algoviz.Tracer) string {
	best := 0
	for j := 1; j < text.Len(); j++ {
		if order.Value(rowLCP, j) > order.Value(rowLCP, best) {
			best = j
		}
	}
	length := order.Value(rowLCP, best)
	if length == 0 {
		t.Note("Every entry of lcp is 0: no character occurs twice")
		return ""
	}
	start := order.Value(rowSA, best)
	order.Mark(rowLCP, best, "path")
	text.Range("repeat", start, start+length-1)
	repeat := text.String()[start : start+length]
	t.Note("The largest entry of lcp is " + strconv.Itoa(length) + ": \"" + repeat + "\" is the longest substring that occurs twice")
	return repeat
}

// compare compares the suffix that starts at start with the pattern.
//
// It returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern, and 1 if
// it sorts after it.
func compare(text *algoviz.Text, start int, pattern *algoviz.Text) int {
	pattern.Align(text, start)
	for c := 0; c < pattern.Len(); c++ {
		if start+c == text.Len() {
			return -1 // the suffix ran out first: a string sorts before any longer string it begins
		}
		if !text.Equal(start+c, pattern, c) {
			if text.Peek(start+c) < pattern.Peek(c) {
				return -1
			}
			return 1
		}
	}
	return 0
}

// findAll returns every position at which the non-empty pattern occurs in the text, in increasing
// order.
func findAll(text, pattern *algoviz.Text, order *algoviz.Grid, t *algoviz.Tracer) []int {
	n := text.Len()
	m := pattern.Len()
	// Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
	lo := 0
	hi := n
	begins := false // does the suffix in place hi begin with the pattern?
	t.Set("lo", lo)
	t.Set("hi", hi)
	for lo < hi {
		mid := (lo + hi) / 2
		start := order.Get(rowSA, mid)
		verdict := compare(text, start, pattern)
		if verdict < 0 {
			lo = mid + 1
			t.Set("lo", lo)
		} else {
			hi = mid
			begins = verdict == 0
			t.Set("hi", hi)
		}
	}

	// The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
	var found []int
	if begins {
		j := lo
		found = append(found, order.Value(rowSA, j))
		order.Mark(rowSA, j, "path")
		j++
		for j < n && order.Get(rowLCP, j) >= m {
			found = append(found, order.Value(rowSA, j))
			order.Mark(rowSA, j, "path")
			j++
		}
	}
	slices.Sort(found)
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	var pattern *algoviz.Text
	if input.Has("pattern") {
		pattern = t.Text("pattern", input.Get("pattern").Str())
	}
	keys, order := suffixArray(text, t)
	lcpArray(text, keys, order)
	if pattern != nil {
		found := findAll(text, pattern, order, t)
		if len(found) > 0 {
			var shown []string
			for _, position := range found {
				shown = append(shown, strconv.Itoa(position))
			}
			t.Set("matches", strings.Join(shown, ", "))
		} else {
			t.Note("The pattern does not occur in the text")
		}
	} else {
		longestRepeat(text, order, t)
	}
}
