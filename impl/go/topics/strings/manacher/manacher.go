// Manacher: the longest palindromic substring in linear time, by reusing the palindromes already
// found.
package manacher

import "algoviz"

// separator: any character will do; separators are only ever compared with separators.
const separator = '#'

// characters is one column label per character.
func characters(s string) []string {
	var labels []string
	for k := 0; k < len(s); k++ {
		labels = append(labels, s[k:k+1])
	}
	return labels
}

// longestPalindrome is the longest substring of the text that reads the same in both directions;
// the first, if several.
//
// The work is done on the text with a separator before, between and after its characters: ABBA
// becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a letter or on a
// separator, and its radius is the length of the palindrome in the text.
func longestPalindrome(text string, t *algoviz.Tracer) string {
	padded := []byte{separator}
	for k := 0; k < len(text); k++ {
		padded = append(padded, text[k], separator)
	}
	s := t.Text("text", string(padded))
	n := s.Len()
	radius := t.Table("radius", []string{"radius"}, characters(s.String()))
	centre := 0 // of the palindromes found so far, the one that reaches furthest right
	right := 0  // is s[2 * centre - right .. right]
	best := 0   // the centre with the largest radius
	for i := 0; i < n; i++ {
		s.Pointer("i", i)
		r := 0
		if i < right {
			// Inside that palindrome, i is the mirror image of 2 * centre - i.
			mirrored := radius.Get(0, 2*centre-i)
			if mirrored < right-i {
				radius.Set(0, i, mirrored) // the mirrored palindrome fits inside: nothing to compare
				continue
			}
			r = right - i // it reaches the edge: at least this much, maybe more
		}
		for i-r-1 >= 0 && i+r+1 < n && s.Equal(i-r-1, s, i+r+1) {
			r++
		}
		radius.Set(0, i, r)
		if i+r > right {
			centre = i
			right = i + r
			s.Range("palindrome", centre-r, right)
			s.Pointer("centre", centre)
		}
		if r > radius.Value(0, best) {
			best = i
		}
	}
	length := radius.Value(0, best)
	for k := best - length + 1; k < best+length; k += 2 { // the letters between the separators
		s.Mark(k, "path")
	}
	start := (best - length) / 2 // back from positions with separators to positions in the text
	answer := text[start : start+length]
	t.Set("longest palindrome", answer)
	return answer
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	longestPalindrome(input.Get("text").Str(), t)
}
