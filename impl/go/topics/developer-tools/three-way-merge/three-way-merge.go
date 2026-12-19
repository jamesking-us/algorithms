// Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
// both started from, the base, is still known. Line each copy up with the base, then walk the three
// together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
// if only one side changed it, take that side; if both made the same change, take it once; if they differ,
// it is a conflict that the merge cannot decide. Every letter here stands for one line of the file.
package threewaymerge

import (
	"strconv"

	"algoviz"
)

// align lines `side` up with `base` along a longest common subsequence. Return, for each line of the
// base, the line of `side` it is matched with, or -1 if the side changed or deleted it.
func align(base, side string) []int {
	n := len(base)
	m := len(side)
	longest := make([][]int, n+1) // longest[i][j]: the most lines base[i:] and side[j:] share
	for i := range longest {
		longest[i] = make([]int, m+1)
	}
	for i := n - 1; i >= 0; i-- {
		for j := m - 1; j >= 0; j-- {
			if base[i] == side[j] {
				longest[i][j] = longest[i+1][j+1] + 1
			} else {
				longest[i][j] = max(longest[i+1][j], longest[i][j+1])
			}
		}
	}
	match := make([]int, n)
	for k := range match {
		match[k] = -1
	}
	i := 0
	j := 0
	for i < n && j < m {
		if base[i] == side[j] {
			match[i] = j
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

// show is a region as it is named in a caption.
func show(lines string) string {
	if lines == "" {
		return "nothing"
	}
	return lines
}

// merge merges the changes of both sides into `merged`. Return the number of conflicts.
func merge(base, ours, theirs, merged *algoviz.Text, t *algoviz.Tracer) int {
	baseLines := base.String()
	ourLines := ours.String()
	theirLines := theirs.String()
	inOurs := align(baseLines, ourLines)
	inTheirs := align(baseLines, theirLines)
	n := len(baseLines)
	for i := 0; i < n; i++ { // a base line that both sides kept is stable: the walk synchronises on these
		if inOurs[i] >= 0 && inTheirs[i] >= 0 {
			base.Mark(i, "visited")
			ours.Mark(inOurs[i], "visited")
			theirs.Mark(inTheirs[i], "visited")
		}
	}
	conflicts := 0
	b := 0 // how far the walk has come in the base, in ours and in theirs
	o := 0
	th := 0
	for b < n || o < len(ourLines) || th < len(theirLines) {
		// The region runs up to the next stable line; if that line is next in all three, the region is
		// instead the run of stable lines that starts there.
		end := b
		for end < n && (inOurs[end] < 0 || inTheirs[end] < 0) {
			end++
		}
		ourEnd := len(ourLines)
		theirEnd := len(theirLines)
		if end < n {
			ourEnd = inOurs[end]
			theirEnd = inTheirs[end]
		}
		stable := end == b && ourEnd == o && theirEnd == th
		if stable {
			for end < n && inOurs[end] == ourEnd && inTheirs[end] == theirEnd {
				end++
				ourEnd++
				theirEnd++
			}
		}
		base.Range("region", b, end-1)
		ours.Range("region", o, ourEnd-1)
		theirs.Range("region", th, theirEnd-1)
		was := baseLines[b:end]
		mine := ourLines[o:ourEnd]
		yours := theirLines[th:theirEnd]
		taken := was // what goes into the merged file for this region
		state := ""
		switch {
		case stable:
			// nothing changed here
		case mine == yours:
			taken = mine
			state = "done"
			t.Note("Both sides turned " + show(was) + " into " + show(mine) + ": the same change, taken once")
		case mine == was:
			taken = yours
			state = "path"
			t.Note("Only theirs changed this region, " + show(was) + " into " + show(yours) + ": take theirs")
		case yours == was:
			taken = mine
			state = "frontier"
			t.Note("Only ours changed this region, " + show(was) + " into " + show(mine) + ": take ours")
		default:
			conflicts++
			taken = "<" + mine + "|" + yours + ">"
			state = "target"
			t.Set("conflicts", conflicts)
			t.Note("Conflict: the base had " + show(was) + ", ours has " + show(mine) + " and theirs has " +
				show(yours) + ". Both are written out between markers for someone to choose")
		}
		at := merged.Len()
		if taken != "" {
			merged.Append(taken)
		}
		if state != "" {
			for k := at; k < merged.Len(); k++ {
				merged.Mark(k, state)
			}
		}
		b = end
		o = ourEnd
		th = theirEnd
	}
	base.Range("region", 0, -1)
	ours.Range("region", 0, -1)
	theirs.Range("region", 0, -1)
	return conflicts
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Stable: the same line in all three")
	t.Legend("frontier", "Taken from ours")
	t.Legend("path", "Taken from theirs")
	t.Legend("done", "Same change on both sides")
	t.Legend("target", "Conflict")
	ours := t.Text("ours", input.Get("ours").Str())
	base := t.Text("base", input.Get("base").Str())
	theirs := t.Text("theirs", input.Get("theirs").Str())
	merged := t.Text("merged", "")
	t.Set("conflicts", 0)
	conflicts := merge(base, ours, theirs, merged, t)
	if conflicts == 0 {
		t.Note("A clean merge: " + merged.String() + " holds every change from both sides")
	} else {
		plural := ""
		if conflicts > 1 {
			plural = "s"
		}
		t.Note("The merge stops with " + strconv.Itoa(conflicts) + " conflict" + plural + " left to resolve by hand")
	}
}
