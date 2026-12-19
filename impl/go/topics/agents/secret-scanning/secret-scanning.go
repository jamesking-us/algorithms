// Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or a
// password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
// and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
// English words and identifiers repeat a few letters; random keys do not.
package secretscanning

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const (
	ln2         = 0.6931471805599453
	separators  = " \t=:,;\"'()[]{}<>" // what ends a token
	lengthCol   = 0                    // the columns of the table
	distinctCol = 1
	entropyCol  = 2
	prefixCol   = 3
	flaggedCol  = 4
)

// entropy is Shannon entropy in bits per character: the sum over the distinct characters of -p * log2(p),
// where p is the share of the token's characters that are that one.
func entropy(token string) float64 {
	counts := make([]int, 128)
	for i := 0; i < len(token); i++ {
		counts[token[i]]++
	}
	bits := 0.0
	for code := 0; code < 128; code++ {
		if counts[code] > 0 {
			p := float64(counts[code]) / float64(len(token))
			bits -= p * (fmath.Log(p) / ln2)
		}
	}
	return bits
}

// distinct is how many different characters the token uses.
func distinct(token string) int {
	seen := make([]bool, 128)
	count := 0
	for i := 0; i < len(token); i++ {
		if !seen[token[i]] {
			seen[token[i]] = true
			count++
		}
	}
	return count
}

// tokens is the tokens of a line as {start, end} positions, end exclusive.
func tokens(line string) [][2]int {
	var found [][2]int
	start := -1
	for i := 0; i <= len(line); i++ {
		if i < len(line) && strings.IndexByte(separators, line[i]) < 0 {
			if start < 0 {
				start = i
			}
		} else if start >= 0 {
			found = append(found, [2]int{start, i})
			start = -1
		}
	}
	return found
}

type scanner struct {
	prefixes  []string
	minLength int     // shorter tokens are not looked at
	threshold float64 // bits per character at which a long token is flagged
	t         *algoviz.Tracer
	view      *algoviz.Text
	table     *algoviz.Grid
	flagged   []string
}

func newScanner(firstLine string, prefixes []string, minLength int, threshold float64, t *algoviz.Tracer) *scanner {
	s := &scanner{prefixes: prefixes, minLength: minLength, threshold: threshold, t: t}
	s.view = t.Text("line", firstLine)
	s.table = t.Table("candidates", []string{}, []string{"length", "distinct", "entropy", "prefix", "flagged"})
	return s
}

// scanLine shows the line, steps through its tokens, and judges each one long enough to be a secret.
func (s *scanner) scanLine(number int, line string) {
	s.t.Set("line number", number)
	if number > 1 {
		s.view.Splice(0, s.view.Len(), line)
	}
	for _, span := range tokens(line) {
		start := span[0]
		end := span[1]
		token := line[start:end]
		s.view.Range("token", start, end-1)
		if len(token) < s.minLength {
			continue
		}
		label := token
		if len(token) > 10 {
			label = token[:8] + ".."
		}
		row := s.table.AddRow(label)
		bits := entropy(token)
		s.table.Set(row, lengthCol, len(token))
		s.table.Set(row, distinctCol, distinct(token))
		s.table.SetReal(row, entropyCol, bits)
		reason := s.judge(token, bits)
		if reason == "prefix" {
			s.table.SetText(row, prefixCol, "yes")
		} else {
			s.table.SetText(row, prefixCol, "no")
		}
		if reason == "pass" {
			s.table.SetText(row, flaggedCol, "no")
			s.table.Mark(row, flaggedCol, "done")
		} else {
			s.table.SetText(row, flaggedCol, "yes")
			s.table.Mark(row, flaggedCol, "rejected")
			for i := start; i < end; i++ {
				s.view.Mark(i, "rejected")
			}
			s.flagged = append(s.flagged, token)
			s.t.Set("flagged", len(s.flagged))
		}
	}
	s.view.Range("token", 0, -1)
}

// judge says why the token is flagged ("prefix" or "entropy"), or "pass".
func (s *scanner) judge(token string, bits float64) string {
	for _, prefix := range s.prefixes {
		if strings.HasPrefix(token, prefix) {
			return "prefix"
		}
	}
	if bits >= s.threshold {
		return "entropy"
	}
	return "pass"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Flagged")
	t.Legend("done", "Passed")
	lines := input.Get("lines").Strs()
	prefixes := input.Get("prefixes").Strs()
	s := newScanner(lines[0], prefixes, input.Get("min_length").Int(), input.Get("threshold").Float(), t)
	t.Set("flagged", 0)
	for number := 0; number < len(lines); number++ {
		s.scanLine(number+1, lines[number])
	}
	count := len(s.flagged)
	switch count {
	case 0:
		t.Note("Nothing is flagged: the commit goes through")
	case 1:
		t.Note("1 token is flagged: the commit is stopped until someone looks at it")
	default:
		t.Note(strconv.Itoa(count) + " tokens are flagged: the commit is stopped until someone looks at them")
	}
}
