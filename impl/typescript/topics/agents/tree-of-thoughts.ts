// Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
// suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
// `width` states go on to the next level. A greedy chain is the same search with a width of one. The
// proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
// letters already in place, with optional noise.
import { Prng, type TracedNode, type TracedNodes, type Tracer } from '#algoviz';

/** A partial solution: the word reached, how it was scored, and the thought it came from. */
class Thought {
  readonly word: number;
  readonly score: number;
  readonly parent: Thought | null;
  readonly view: TracedNode;

  constructor(word: number, score: number, parent: Thought | null, view: TracedNode) {
    this.word = word;
    this.score = score;
    this.parent = parent;
    this.view = view;
  }
}

function oneLetterApart(a: string, b: string): boolean {
  if (a.length !== b.length) {
    return false;
  }
  let different = 0;
  for (let k = 0; k < a.length; k++) {
    if (a[k] !== b[k]) {
      different += 1;
    }
  }
  return different === 1;
}

/** A stand-in for asking a model for next steps: the first `branch` words of the dictionary that are
 * one letter away from this word and not in the tree yet. */
function propose(words: string[], word: number, used: boolean[], branch: number): number[] {
  const found: number[] = [];
  for (let other = 0; other < words.length; other++) {
    if (found.length < branch && !used[other] && oneLetterApart(words[word], words[other])) {
      found.push(other);
    }
  }
  return found;
}

/** A stand-in for asking a model how promising a partial solution is: 10 points for every letter
 * already in its final place, moved up or down by as much as `noise`. */
function evaluate(word: string, target: string, noise: number, prng: Prng): number {
  let score = 0;
  for (let k = 0; k < word.length; k++) {
    if (k < target.length && word[k] === target[k]) {
      score += 10;
    }
  }
  if (noise > 0) {
    score += prng.nextInt(2 * noise + 1) - noise;
  }
  return score;
}

/** Grow the tree level by level for at most `depth` levels, keeping the `width` best-scored thoughts
 * of each level. Return the words from start to target ([] if the search fails) and the number of
 * model calls made: one for each state expanded and one for each proposal scored. */
function search(
  tree: TracedNodes,
  t: Tracer,
  words: string[],
  start: number,
  target: number,
  width: number,
  branch: number,
  depth: number,
  noise: number,
  prng: Prng,
): [number[], number] {
  const used = new Array<boolean>(words.length).fill(false);
  used[start] = true;
  const root = new Thought(start, 0, null, tree.create(0, words[start]));
  root.view.mark('active');
  let beam = [root];
  let calls = 0;
  for (let level = 1; level <= depth; level++) {
    t.set('level', level);
    const candidates: Thought[] = [];
    for (const thought of beam) {
      calls += 1;
      const proposals = propose(words, thought.word, used, branch);
      thought.view.mark('visited');
      for (const word of proposals) {
        used[word] = true;
        calls += 1;
        const score = evaluate(words[word], words[target], noise, prng);
        const child = new Thought(word, score, thought, tree.create(score, words[word]));
        thought.view.setChildren([...thought.view.children(), child.view]);
        child.view.note(String(score));
        child.view.mark('frontier');
        candidates.push(child);
        if (word === target) {
          // a finished ladder can be checked for certain, whatever its score
          t.set('model calls', calls);
          return [solution(child), calls];
        }
      }
    }
    t.set('model calls', calls);
    if (candidates.length === 0) {
      t.note(`Dead end at level ${level}: no state in the beam has a next step`);
      return [[], calls];
    }
    // Keep the best `width`: a stable insertion sort, highest score first.
    for (let i = 1; i < candidates.length; i++) {
      const moving = candidates[i];
      let j = i;
      while (j > 0 && candidates[j - 1].score < moving.score) {
        candidates[j] = candidates[j - 1];
        j -= 1;
      }
      candidates[j] = moving;
    }
    beam = [];
    candidates.forEach((thought, rank) => {
      if (rank < width) {
        beam.push(thought);
        thought.view.mark('active');
      } else {
        thought.view.mark('rejected');
      }
    });
  }
  t.note(`No solution within ${depth} levels`);
  return [[], calls];
}

/** Walk back from the target to the start, marking the chain of thoughts that solved the puzzle. */
function solution(last: Thought): number[] {
  const path: number[] = [];
  let thought: Thought | null = last;
  while (thought !== null) {
    thought.view.mark('path');
    path.push(thought.word);
    thought = thought.parent;
  }
  path.reverse();
  return path;
}

function outcome(path: number[], calls: number): string {
  if (path.length === 0) {
    return `fails after ${calls} model calls`;
  }
  return `solves it in ${path.length - 1} steps with ${calls} model calls`;
}

interface Input {
  words: string[];
  start: string;
  target: string;
  width: number;
  seed: number;
  branch: number;
  depth: number;
  noise: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Proposed and scored');
  t.legend('active', 'Kept');
  t.legend('visited', 'Expanded');
  t.legend('rejected', 'Pruned');
  t.legend('path', 'Solution');
  const words = input.words;
  const start = words.indexOf(input.start);
  const target = words.indexOf(input.target);
  const width = input.width;
  const prng = new Prng(input.seed);
  t.set('target', input.target);
  const [greedyPath, greedyCalls] = search(
    t.nodes('greedy chain', 'tree'),
    t,
    words,
    start,
    target,
    1,
    input.branch,
    input.depth,
    input.noise,
    prng,
  );
  t.note(`The greedy chain ${outcome(greedyPath, greedyCalls)}. Now the same puzzle keeping ${width} states a level`);
  const [treePath, treeCalls] = search(
    t.nodes('tree of thoughts', 'tree'),
    t,
    words,
    start,
    target,
    width,
    input.branch,
    input.depth,
    input.noise,
    prng,
  );
  t.note(`Width 1 ${outcome(greedyPath, greedyCalls)}; width ${width} ${outcome(treePath, treeCalls)}`);
}
