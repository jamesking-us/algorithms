// Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
// suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
// `width` states go on to the next level. A greedy chain is the same search with a width of one. The
// proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
// letters already in place, with optional noise.
package treeofthoughts

import (
	"slices"
	"strconv"

	"algoviz"
)

// thought is a partial solution: the word reached, how it was scored, and the thought it came from.
type thought struct {
	word   int
	score  int
	parent *thought
	view   *algoviz.Node
}

func oneLetterApart(a, b string) bool {
	if len(a) != len(b) {
		return false
	}
	different := 0
	for k := 0; k < len(a); k++ {
		if a[k] != b[k] {
			different++
		}
	}
	return different == 1
}

// propose is a stand-in for asking a model for next steps: the first `branch` words of the dictionary that
// are one letter away from this word and not in the tree yet.
func propose(words []string, word int, used []bool, branch int) []int {
	var found []int
	for other := 0; other < len(words); other++ {
		if len(found) < branch && !used[other] && oneLetterApart(words[word], words[other]) {
			found = append(found, other)
		}
	}
	return found
}

// evaluate is a stand-in for asking a model how promising a partial solution is: 10 points for every letter
// already in its final place, moved up or down by as much as `noise`.
func evaluate(word, target string, noise int, prng *algoviz.Prng) int {
	score := 0
	for k := 0; k < len(word); k++ {
		if k < len(target) && word[k] == target[k] {
			score += 10
		}
	}
	if noise > 0 {
		score += prng.NextInt(2*noise+1) - noise
	}
	return score
}

// search grows the tree level by level for at most `depth` levels, keeping the `width` best-scored thoughts
// of each level. Return the words from start to target (none if the search fails) and the number of
// model calls made: one for each state expanded and one for each proposal scored.
func search(tree *algoviz.Nodes, t *algoviz.Tracer, words []string, start, target, width,
	branch, depth, noise int, prng *algoviz.Prng) ([]int, int) {
	used := make([]bool, len(words))
	used[start] = true
	root := &thought{start, 0, nil, tree.Create(0, words[start])}
	root.view.Mark("active")
	beam := []*thought{root}
	calls := 0
	for level := 1; level <= depth; level++ {
		t.Set("level", level)
		var candidates []*thought
		for _, th := range beam {
			calls++
			proposals := propose(words, th.word, used, branch)
			th.view.Mark("visited")
			for _, word := range proposals {
				used[word] = true
				calls++
				score := evaluate(words[word], words[target], noise, prng)
				child := &thought{word, score, th, tree.Create(score, words[word])}
				children := th.view.Children()
				children = append(children, child.view)
				th.view.SetChildren(children)
				child.view.Note(strconv.Itoa(score))
				child.view.Mark("frontier")
				candidates = append(candidates, child)
				if word == target { // a finished ladder can be checked for certain, whatever its score
					t.Set("model calls", calls)
					return solution(child), calls
				}
			}
		}
		t.Set("model calls", calls)
		if len(candidates) == 0 {
			t.Note("Dead end at level " + strconv.Itoa(level) + ": no state in the beam has a next step")
			return nil, calls
		}
		// Keep the best `width`: a stable insertion sort, highest score first.
		for i := 1; i < len(candidates); i++ {
			moving := candidates[i]
			j := i
			for j > 0 && candidates[j-1].score < moving.score {
				candidates[j] = candidates[j-1]
				j--
			}
			candidates[j] = moving
		}
		beam = nil
		for rank := 0; rank < len(candidates); rank++ {
			th := candidates[rank]
			if rank < width {
				beam = append(beam, th)
				th.view.Mark("active")
			} else {
				th.view.Mark("rejected")
			}
		}
	}
	t.Note("No solution within " + strconv.Itoa(depth) + " levels")
	return nil, calls
}

// solution walks back from the target to the start, marking the chain of thoughts that solved the puzzle.
func solution(last *thought) []int {
	var path []int
	for th := last; th != nil; th = th.parent {
		th.view.Mark("path")
		path = append(path, th.word)
	}
	slices.Reverse(path)
	return path
}

func outcome(path []int, calls int) string {
	if len(path) == 0 {
		return "fails after " + strconv.Itoa(calls) + " model calls"
	}
	return "solves it in " + strconv.Itoa(len(path)-1) + " steps with " + strconv.Itoa(calls) + " model calls"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Proposed and scored")
	t.Legend("active", "Kept")
	t.Legend("visited", "Expanded")
	t.Legend("rejected", "Pruned")
	t.Legend("path", "Solution")
	words := input.Get("words").Strs()
	start := slices.Index(words, input.Get("start").Str())
	target := slices.Index(words, input.Get("target").Str())
	width := input.Get("width").Int()
	branch := input.Get("branch").Int()
	depth := input.Get("depth").Int()
	noise := input.Get("noise").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	t.Set("target", input.Get("target").Str())
	greedyPath, greedyCalls := search(t.Nodes("greedy chain", "tree"), t, words, start, target, 1, branch, depth, noise, prng)
	t.Note("The greedy chain " + outcome(greedyPath, greedyCalls) + ". Now the same puzzle keeping " +
		strconv.Itoa(width) + " states a level")
	widePath, wideCalls := search(t.Nodes("tree of thoughts", "tree"), t, words, start, target, width, branch, depth, noise,
		prng)
	t.Note("Width 1 " + outcome(greedyPath, greedyCalls) + "; width " + strconv.Itoa(width) + " " + outcome(widePath, wideCalls))
}
