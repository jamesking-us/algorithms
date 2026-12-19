// Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
// history backwards. At each commit, line the file up with its parent's version: a line that the parent
// already has is passed on to the parent, at whatever position it has there, and a line with no partner
// was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
// lines it changed are then passed on by position, so the blame falls on whoever wrote them before.
package blame

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// align lines `fresh` up with `old` along a longest common subsequence. Return, for each line of
// `fresh`, the line of `old` it is matched with, or -1 if it is not in `old`.
func align(old, fresh []string) []int {
	n := len(old)
	m := len(fresh)
	longest := make([][]int, n+1) // longest[i][j]: the most lines old[i..] and fresh[j..] share
	for i := range longest {
		longest[i] = make([]int, m+1)
	}
	for i := n - 1; i >= 0; i-- {
		for j := m - 1; j >= 0; j-- {
			if old[i] == fresh[j] {
				longest[i][j] = longest[i+1][j+1] + 1
			} else {
				longest[i][j] = max(longest[i+1][j], longest[i][j+1])
			}
		}
	}
	match := make([]int, m)
	for k := range match {
		match[k] = -1
	}
	i := 0
	j := 0
	for i < n && j < m {
		if old[i] == fresh[j] {
			match[j] = i
			i++
			j++
		} else if longest[i+1][j] >= longest[i][j+1] {
			i++
		} else {
			j++
		}
	}
	return match
}

// byPosition is for an ignored commit: where a run of lines replaced a run of the same length, pair them
// off in order, so that each changed line leads to the line it was before. Other runs stay unmatched.
func byPosition(match []int, oldCount int) []int {
	paired := slices.Clone(match)
	before := -1 // the last old line matched so far
	j := 0
	for j < len(match) {
		if match[j] >= 0 {
			before = match[j]
			j++
			continue
		}
		end := j
		for end < len(match) && match[end] < 0 {
			end++
		}
		after := oldCount
		if end < len(match) {
			after = match[end]
		}
		if after-before-1 == end-j {
			for k := j; k < end; k++ {
				paired[k] = before + 1 + (k - j)
			}
		}
		j = end
	}
	return paired
}

// blame returns, for each line of the last version, the number of the commit that introduced it.
func blame(versions [][]string, names []string, ignored []bool, table *algoviz.Grid, t *algoviz.Tracer) []int {
	last := len(versions) - 1
	lines := len(versions[last])
	at := make([]int, lines) // where each line is in the version being looked at, or -1 once it is settled
	for row := 0; row < lines; row++ {
		at[row] = row
	}
	owner := make([]int, lines)
	for row := range owner {
		owner[row] = -1
	}
	unsettled := lines
	for c := last; c >= 0; c-- {
		if unsettled == 0 {
			break
		}
		t.Set("commit", names[c])
		match := []int{} // for each line of this version, its line in the parent's version, or -1
		through := match // the same, after pairing off what an ignored commit changed
		if c > 0 {
			match = align(versions[c-1], versions[c])
			through = match
			if ignored[c] {
				through = byPosition(match, len(versions[c-1]))
			}
			same := 0
			for _, line := range match {
				if line >= 0 {
					same++
				}
			}
			suffix := ""
			if ignored[c] {
				suffix = ". This commit is ignored"
			}
			t.Note("The diff of " + names[c] + " against " + names[c-1] + ": " + strconv.Itoa(same) + " lines kept, " +
				strconv.Itoa(len(match)-same) + " added, " + strconv.Itoa(len(versions[c-1])-same) + " removed" + suffix)
		}
		for row := 0; row < lines; row++ {
			if at[row] < 0 {
				continue
			}
			table.Set(row, c, at[row]+1)
			if c > 0 && through[at[row]] >= 0 {
				if match[at[row]] >= 0 {
					table.Mark(row, c, "frontier")
				} else {
					table.Mark(row, c, "visited")
				}
				at[row] = through[at[row]] // the parent has this line: the question passes to the parent
			} else {
				table.Mark(row, c, "done") // no earlier version has it: this commit introduced the line
				owner[row] = c
				at[row] = -1
				unsettled--
			}
		}
		t.Set("lines not settled", unsettled)
	}
	return owner
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "The parent has this line too: look there")
	t.Legend("done", "Introduced here: this commit is blamed")
	t.Legend("visited", "Changed by an ignored commit: passed on by position")
	names := []string{}
	versions := [][]string{}
	for _, commit := range input.Get("commits").Items() {
		names = append(names, commit.Get("name").Str())
		versions = append(versions, commit.Get("lines").Strs())
	}
	ignored := make([]bool, len(names))
	anyIgnored := false
	for _, name := range input.Get("ignore").Items() {
		c := slices.Index(names, name.Str())
		if c >= 0 {
			ignored[c] = true
			anyIgnored = true
		}
	}
	table := t.Table("history of each line", versions[len(versions)-1], names)
	owner := blame(versions, names, ignored, table, t)
	counts := make([]int, len(names))
	for _, c := range owner {
		counts[c]++
	}
	tally := []string{}
	skipped := []string{}
	for c := 0; c < len(names); c++ {
		if counts[c] > 0 {
			tally = append(tally, names[c]+" "+strconv.Itoa(counts[c]))
		}
		if ignored[c] {
			skipped = append(skipped, names[c])
		}
	}
	if anyIgnored {
		t.Note("With " + strings.Join(skipped, ", ") +
			" ignored, the lines it only changed lead back to the commits that wrote them. Lines blamed: " +
			strings.Join(tally, ", "))
	} else {
		t.Note("Lines blamed: " + strings.Join(tally, ", ") +
			". Each line is blamed on the last commit that changed it, whatever the change was")
	}
}
