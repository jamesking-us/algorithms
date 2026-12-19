//! Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
//! suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
//! `width` states go on to the next level. A greedy chain is the same search with a width of one. The
//! proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
//! letters already in place, with optional noise.

use algoviz::prelude::*;

/// A partial solution: the word reached, how it was scored, and the thought it came from.
struct Thought {
    word: usize,
    score: i64,
    parent: Option<usize>, // its position in the list of thoughts, none for the start
    view: Node,
}

struct Found {
    path: Vec<usize>, // the words from start to target, empty if the search failed
    calls: i64,
}

/// The puzzle and how the search is allowed to go about it.
struct Puzzle<'a> {
    words: &'a [String],
    start: usize,
    target: usize,
    branch: usize,
    depth: i64,
    noise: i64,
}

fn one_letter_apart(a: &str, b: &str) -> bool {
    if a.len() != b.len() {
        return false;
    }
    let different = a.bytes().zip(b.bytes()).filter(|(x, y)| x != y).count();
    different == 1
}

/// A stand-in for asking a model for next steps: the first `branch` words of the dictionary that are
/// one letter away from this word and not in the tree yet.
fn propose(words: &[String], word: usize, used: &[bool], branch: usize) -> Vec<usize> {
    let mut found = Vec::new();
    for other in 0..words.len() {
        if found.len() < branch && !used[other] && one_letter_apart(&words[word], &words[other]) {
            found.push(other);
        }
    }
    found
}

/// A stand-in for asking a model how promising a partial solution is: 10 points for every letter
/// already in its final place, moved up or down by as much as `noise`.
fn evaluate(word: &str, target: &str, noise: i64, prng: &mut Prng) -> i64 {
    let mut score = 0;
    let (word, target) = (word.as_bytes(), target.as_bytes());
    for k in 0..word.len() {
        if k < target.len() && word[k] == target[k] {
            score += 10;
        }
    }
    if noise > 0 {
        score += prng.next_int(2 * noise + 1) - noise;
    }
    score
}

/// Walk back from the target to the start, marking the chain of thoughts that solved the puzzle.
fn solution(tree: &TracedNodes, thoughts: &[Thought], last: usize) -> Vec<usize> {
    let mut path = Vec::new();
    let mut at = Some(last);
    while let Some(here) = at {
        let thought = &thoughts[here];
        tree.mark(thought.view, "path");
        path.push(thought.word);
        at = thought.parent;
    }
    path.reverse();
    path
}

/// Grow the tree level by level for at most `depth` levels, keeping the `width` best-scored thoughts of
/// each level. Return the words from start to target (none if the search fails) and the number of model
/// calls made: one for each state expanded and one for each proposal scored.
fn search(tree: &mut TracedNodes, t: &Tracer, puzzle: &Puzzle, width: usize, prng: &mut Prng) -> Found {
    let words = puzzle.words;
    let (start, target) = (puzzle.start, puzzle.target);
    let mut used = vec![false; words.len()];
    used[start] = true;
    let mut thoughts =
        vec![Thought { word: start, score: 0, parent: None, view: tree.create_labelled(0, &words[start]) }];
    tree.mark(thoughts[0].view, "active");
    let mut beam = vec![0];
    let mut calls = 0;
    for level in 1..=puzzle.depth {
        t.set("level", level);
        let mut candidates: Vec<usize> = Vec::new();
        for &at in &beam {
            calls += 1;
            let proposals = propose(words, thoughts[at].word, &used, puzzle.branch);
            let view = thoughts[at].view;
            tree.mark(view, "visited");
            for word in proposals {
                used[word] = true;
                calls += 1;
                let score = evaluate(&words[word], &words[target], puzzle.noise, prng);
                let child = thoughts.len();
                let child_view = tree.create_labelled(score, &words[word]);
                thoughts.push(Thought { word, score, parent: Some(at), view: child_view });
                let mut children = tree.children(view).to_vec();
                children.push(child_view);
                tree.set_children(view, children);
                tree.note(child_view, score.to_string());
                tree.mark(child_view, "frontier");
                candidates.push(child);
                if word == target {
                    // a finished ladder can be checked for certain, whatever its score
                    t.set("model calls", calls);
                    return Found { path: solution(tree, &thoughts, child), calls };
                }
            }
        }
        t.set("model calls", calls);
        if candidates.is_empty() {
            t.note(format!("Dead end at level {level}: no state in the beam has a next step"));
            return Found { path: Vec::new(), calls };
        }
        // Keep the best `width`: a stable insertion sort, highest score first.
        for i in 1..candidates.len() {
            let moving = candidates[i];
            let mut j = i;
            while j > 0 && thoughts[candidates[j - 1]].score < thoughts[moving].score {
                candidates[j] = candidates[j - 1];
                j -= 1;
            }
            candidates[j] = moving;
        }
        beam.clear();
        for (rank, &candidate) in candidates.iter().enumerate() {
            let view = thoughts[candidate].view;
            if rank < width {
                beam.push(candidate);
                tree.mark(view, "active");
            } else {
                tree.mark(view, "rejected");
            }
        }
    }
    t.note(format!("No solution within {} levels", puzzle.depth));
    Found { path: Vec::new(), calls }
}

fn outcome(found: &Found) -> String {
    if found.path.is_empty() {
        return format!("fails after {} model calls", found.calls);
    }
    format!("solves it in {} steps with {} model calls", found.path.len() - 1, found.calls)
}

fn index_of(words: &[String], word: &str) -> usize {
    words.iter().position(|w| w == word).expect("not in the dictionary")
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Proposed and scored");
    t.legend("active", "Kept");
    t.legend("visited", "Expanded");
    t.legend("rejected", "Pruned");
    t.legend("path", "Solution");
    let words = input["words"].as_string_vec();
    let puzzle = Puzzle {
        words: &words,
        start: index_of(&words, input["start"].as_str()),
        target: index_of(&words, input["target"].as_str()),
        branch: input["branch"].as_usize(),
        depth: input["depth"].as_i64(),
        noise: input["noise"].as_i64(),
    };
    let width = input["width"].as_usize();
    let mut prng = Prng::new(input["seed"].as_u64());
    t.set("target", input["target"].as_str());
    let mut chain = t.nodes("greedy chain", "tree");
    let greedy = search(&mut chain, t, &puzzle, 1, &mut prng);
    t.note(format!("The greedy chain {}. Now the same puzzle keeping {width} states a level", outcome(&greedy)));
    let mut tree = t.nodes("tree of thoughts", "tree");
    let wide = search(&mut tree, t, &puzzle, width, &mut prng);
    t.note(format!("Width 1 {}; width {width} {}", outcome(&greedy), outcome(&wide)));
}
