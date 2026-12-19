// Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
// suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
// `width` states go on to the next level. A greedy chain is the same search with a width of one. The
// proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
// letters already in place, with optional noise.
#include "algoviz/topic.h"

// A partial solution: the word reached, how it was scored, and the thought it came from.
typedef struct {
  int word;
  int score;
  int parent;  // its position in the list of thoughts, -1 for the start
  AvNode *view;
} Thought;

typedef AV_VEC(Thought) Thoughts;

typedef struct {
  AvInts path;  // the words from start to target, empty if the search failed
  int calls;
} Found;

static bool one_letter_apart(const char *a, const char *b) {
  if (strlen(a) != strlen(b)) return false;
  int different = 0;
  for (size_t k = 0; a[k] != '\0'; k++) {
    if (a[k] != b[k]) different++;
  }
  return different == 1;
}

// A stand-in for asking a model for next steps: the first `branch` words of the dictionary that are
// one letter away from this word and not in the tree yet.
static AvInts propose(const char *const *words, int count, int word, const bool *used, int branch) {
  AvInts found = {0};
  for (int other = 0; other < count; other++) {
    if (found.len < branch && !used[other] && one_letter_apart(words[word], words[other])) av_push(&found, other);
  }
  return found;
}

// A stand-in for asking a model how promising a partial solution is: 10 points for every letter
// already in its final place, moved up or down by as much as `noise`.
static int evaluate(const char *word, const char *target, int noise, AvPrng *prng) {
  int score = 0;
  const size_t target_size = strlen(target);
  for (size_t k = 0; word[k] != '\0'; k++) {
    if (k < target_size && word[k] == target[k]) score += 10;
  }
  if (noise > 0) score += av_prng_next_int(prng, 2 * noise + 1) - noise;
  return score;
}

// Walk back from the target to the start, marking the chain of thoughts that solved the puzzle.
static AvInts solution(const Thoughts *thoughts, int last) {
  AvInts backwards = {0};
  for (int at = last; at != -1; at = thoughts->items[at].parent) {
    const Thought *thought = &thoughts->items[at];
    av_node_mark(thought->view, "path");
    av_push(&backwards, thought->word);
  }
  AvInts path = {0};
  for (int k = backwards.len - 1; k >= 0; k--) av_push(&path, backwards.items[k]);
  return path;
}

// Grow the tree level by level for at most `depth` levels, keeping the `width` best-scored thoughts of
// each level. Return the words from start to target (none if the search fails) and the number of model
// calls made: one for each state expanded and one for each proposal scored.
static Found search(AvNodes *tree, AvTracer *t, const char *const *words, int count, int start, int target, int width,
                    int branch, int depth, int noise, AvPrng *prng) {
  bool *used = AV_NEW(bool, count);
  used[start] = true;
  Thoughts thoughts = {0};
  AvNode *root = av_nodes_create_label(tree, 0, words[start]);
  av_push(&thoughts, (Thought){start, 0, -1, root});
  av_node_mark(thoughts.items[0].view, "active");
  AvInts beam = {0};
  av_push(&beam, 0);
  int calls = 0;
  for (int level = 1; level <= depth; level++) {
    av_set(t, "level", av_int(level));
    AvInts candidates = {0};
    for (int b = 0; b < beam.len; b++) {
      const int at = beam.items[b];
      calls++;
      const AvInts proposals = propose(words, count, thoughts.items[at].word, used, branch);
      AvNode *view = thoughts.items[at].view;
      av_node_mark(view, "visited");
      for (int p = 0; p < proposals.len; p++) {
        const int word = proposals.items[p];
        used[word] = true;
        calls++;
        const int score = evaluate(words[word], words[target], noise, prng);
        const int child = thoughts.len;
        AvNode *child_view = av_nodes_create_label(tree, score, words[word]);
        av_push(&thoughts, (Thought){word, score, at, child_view});
        const int child_count = av_node_child_count(view);
        AvNode **children = AV_NEW(AvNode *, child_count + 1);
        for (int c = 0; c < child_count; c++) children[c] = av_node_child_at(view, c);
        children[child_count] = child_view;
        av_node_set_children(view, children, child_count + 1);
        av_node_note(child_view, av_format("%d", score));
        av_node_mark(child_view, "frontier");
        av_push(&candidates, child);
        if (word == target) {  // a finished ladder can be checked for certain, whatever its score
          av_set(t, "model calls", av_int(calls));
          return (Found){solution(&thoughts, child), calls};
        }
      }
    }
    av_set(t, "model calls", av_int(calls));
    if (candidates.len == 0) {
      av_notef(t, "Dead end at level %d: no state in the beam has a next step", level);
      return (Found){{0}, calls};
    }
    // Keep the best `width`: a stable insertion sort, highest score first.
    for (int i = 1; i < candidates.len; i++) {
      const int moving = candidates.items[i];
      int j = i;
      while (j > 0 && thoughts.items[candidates.items[j - 1]].score < thoughts.items[moving].score) {
        candidates.items[j] = candidates.items[j - 1];
        j--;
      }
      candidates.items[j] = moving;
    }
    beam.len = 0;
    for (int rank = 0; rank < candidates.len; rank++) {
      AvNode *view = thoughts.items[candidates.items[rank]].view;
      if (rank < width) {
        av_push(&beam, candidates.items[rank]);
        av_node_mark(view, "active");
      } else {
        av_node_mark(view, "rejected");
      }
    }
  }
  av_notef(t, "No solution within %d levels", depth);
  return (Found){{0}, calls};
}

static const char *outcome(const Found *found) {
  if (found->path.len == 0) return av_format("fails after %d model calls", found->calls);
  return av_format("solves it in %d steps with %d model calls", found->path.len - 1, found->calls);
}

static int index_of(const AvStrs *words, const char *word) {
  const int at = av_strs_index(words, word);
  if (at < 0) av_fail("%s is not in the dictionary", word);
  return at;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Proposed and scored");
  av_legend(t, "active", "Kept");
  av_legend(t, "visited", "Expanded");
  av_legend(t, "rejected", "Pruned");
  av_legend(t, "path", "Solution");
  AvStrs words = {0};
  const AvJson *word_list = av_get(input, "words");
  for (int k = 0; k < av_len(word_list); k++) av_push(&words, av_at_str(word_list, k));
  const int start = index_of(&words, av_get_str(input, "start"));
  const int target = index_of(&words, av_get_str(input, "target"));
  const int width = (int)av_get_int(input, "width");
  const int branch = (int)av_get_int(input, "branch");
  const int depth = (int)av_get_int(input, "depth");
  const int noise = (int)av_get_int(input, "noise");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  av_set(t, "target", av_str(av_get_str(input, "target")));
  AvNodes *chain = av_nodes(t, "greedy chain", "tree");
  const Found greedy = search(chain, t, words.items, words.len, start, target, 1, branch, depth, noise, &prng);
  av_notef(t, "The greedy chain %s. Now the same puzzle keeping %d states a level", outcome(&greedy), width);
  AvNodes *tree = av_nodes(t, "tree of thoughts", "tree");
  const Found wide = search(tree, t, words.items, words.len, start, target, width, branch, depth, noise, &prng);
  av_notef(t, "Width 1 %s; width %d %s", outcome(&greedy), width, outcome(&wide));
}

ALGOVIZ_TOPIC("agents/tree-of-thoughts", run);
