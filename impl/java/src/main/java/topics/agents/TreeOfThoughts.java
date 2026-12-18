// Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
// suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
// `width` states go on to the next level. A greedy chain is the same search with a width of one. The
// proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
// letters already in place, with optional noise.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class TreeOfThoughts {
    private TreeOfThoughts() {}

    /** A partial solution: the word reached, how it was scored, and the thought it came from. */
    public static final class Thought {
        final int word;
        final int score;
        final Thought parent;
        final TracedNode view;

        Thought(int word, int score, Thought parent, TracedNode view) {
            this.word = word;
            this.score = score;
            this.parent = parent;
            this.view = view;
        }
    }

    /** What a search found: the words from start to target (none if it failed) and the model calls made. */
    public record Found(List<Integer> path, int calls) {}

    public static boolean oneLetterApart(String a, String b) {
        if (a.length() != b.length()) {
            return false;
        }
        int different = 0;
        for (int k = 0; k < a.length(); k++) {
            if (a.charAt(k) != b.charAt(k)) {
                different++;
            }
        }
        return different == 1;
    }

    /**
     * A stand-in for asking a model for next steps: the first `branch` words of the dictionary that are
     * one letter away from this word and not in the tree yet.
     */
    public static List<Integer> propose(List<String> words, int word, boolean[] used, int branch) {
        List<Integer> found = new ArrayList<>();
        for (int other = 0; other < words.size(); other++) {
            if (found.size() < branch && !used[other] && oneLetterApart(words.get(word), words.get(other))) {
                found.add(other);
            }
        }
        return found;
    }

    /**
     * A stand-in for asking a model how promising a partial solution is: 10 points for every letter
     * already in its final place, moved up or down by as much as `noise`.
     */
    public static int evaluate(String word, String target, int noise, Prng prng) {
        int score = 0;
        for (int k = 0; k < word.length(); k++) {
            if (k < target.length() && word.charAt(k) == target.charAt(k)) {
                score += 10;
            }
        }
        if (noise > 0) {
            score += prng.nextInt(2 * noise + 1) - noise;
        }
        return score;
    }

    /**
     * Grow the tree level by level for at most `depth` levels, keeping the `width` best-scored thoughts
     * of each level. Return the words from start to target (none if the search fails) and the number of
     * model calls made: one for each state expanded and one for each proposal scored.
     */
    public static Found search(TracedNodes tree, Tracer t, List<String> words, int start, int target, int width,
            int branch, int depth, int noise, Prng prng) {
        boolean[] used = new boolean[words.size()];
        used[start] = true;
        Thought root = new Thought(start, 0, null, tree.create(0, words.get(start)));
        root.view.mark("active");
        List<Thought> beam = new ArrayList<>(List.of(root));
        int calls = 0;
        for (int level = 1; level <= depth; level++) {
            t.set("level", level);
            List<Thought> candidates = new ArrayList<>();
            for (Thought thought : beam) {
                calls++;
                List<Integer> proposals = propose(words, thought.word, used, branch);
                thought.view.mark("visited");
                for (int word : proposals) {
                    used[word] = true;
                    calls++;
                    int score = evaluate(words.get(word), words.get(target), noise, prng);
                    Thought child = new Thought(word, score, thought, tree.create(score, words.get(word)));
                    List<TracedNode> children = new ArrayList<>(thought.view.children());
                    children.add(child.view);
                    thought.view.setChildren(children);
                    child.view.note(String.valueOf(score));
                    child.view.mark("frontier");
                    candidates.add(child);
                    if (word == target) { // a finished ladder can be checked for certain, whatever its score
                        t.set("model calls", calls);
                        return new Found(solution(child), calls);
                    }
                }
            }
            t.set("model calls", calls);
            if (candidates.isEmpty()) {
                t.note("Dead end at level " + level + ": no state in the beam has a next step");
                return new Found(List.of(), calls);
            }
            // Keep the best `width`: a stable insertion sort, highest score first.
            for (int i = 1; i < candidates.size(); i++) {
                Thought moving = candidates.get(i);
                int j = i;
                while (j > 0 && candidates.get(j - 1).score < moving.score) {
                    candidates.set(j, candidates.get(j - 1));
                    j--;
                }
                candidates.set(j, moving);
            }
            beam = new ArrayList<>();
            for (int rank = 0; rank < candidates.size(); rank++) {
                Thought thought = candidates.get(rank);
                if (rank < width) {
                    beam.add(thought);
                    thought.view.mark("active");
                } else {
                    thought.view.mark("rejected");
                }
            }
        }
        t.note("No solution within " + depth + " levels");
        return new Found(List.of(), calls);
    }

    /** Walk back from the target to the start, marking the chain of thoughts that solved the puzzle. */
    private static List<Integer> solution(Thought last) {
        List<Integer> path = new ArrayList<>();
        for (Thought thought = last; thought != null; thought = thought.parent) {
            thought.view.mark("path");
            path.add(thought.word);
        }
        Collections.reverse(path);
        return path;
    }

    private static String outcome(Found found) {
        if (found.path().isEmpty()) {
            return "fails after " + found.calls() + " model calls";
        }
        return "solves it in " + (found.path().size() - 1) + " steps with " + found.calls() + " model calls";
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Proposed and scored");
        t.legend("active", "Kept");
        t.legend("visited", "Expanded");
        t.legend("rejected", "Pruned");
        t.legend("path", "Solution");
        List<String> words = new ArrayList<>();
        for (Json word : input.get("words").asList()) {
            words.add(word.asString());
        }
        int start = words.indexOf(input.get("start").asString());
        int target = words.indexOf(input.get("target").asString());
        int width = input.get("width").asInt();
        int branch = input.get("branch").asInt();
        int depth = input.get("depth").asInt();
        int noise = input.get("noise").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        t.set("target", input.get("target").asString());
        Found greedy = search(t.nodes("greedy chain", "tree"), t, words, start, target, 1, branch, depth, noise, prng);
        t.note("The greedy chain " + outcome(greedy) + ". Now the same puzzle keeping " + width + " states a level");
        Found wide = search(t.nodes("tree of thoughts", "tree"), t, words, start, target, width, branch, depth, noise,
                prng);
        t.note("Width 1 " + outcome(greedy) + "; width " + width + " " + outcome(wide));
    }
}
