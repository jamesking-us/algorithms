// Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
// suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
// `width` states go on to the next level. A greedy chain is the same search with a width of one. The
// proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
// letters already in place, with optional noise.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A partial solution: the word reached, how it was scored, and the thought it came from.
struct Thought {
  int word;
  int score;
  int parent;  // its position in the list of thoughts, -1 for the start
  TracedNode* view;
};

struct Found {
  std::vector<int> path;  // the words from start to target, empty if the search failed
  int calls;
};

bool one_letter_apart(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  int different = 0;
  for (std::size_t k = 0; k < a.size(); k++) {
    if (a[k] != b[k]) different++;
  }
  return different == 1;
}

// A stand-in for asking a model for next steps: the first `branch` words of the dictionary that are
// one letter away from this word and not in the tree yet.
std::vector<int> propose(const std::vector<std::string>& words, int word, const std::vector<bool>& used, int branch) {
  std::vector<int> found;
  for (std::size_t other = 0; other < words.size(); other++) {
    if (static_cast<int>(found.size()) < branch && !used[other] &&
        one_letter_apart(words[static_cast<std::size_t>(word)], words[other])) {
      found.push_back(static_cast<int>(other));
    }
  }
  return found;
}

// A stand-in for asking a model how promising a partial solution is: 10 points for every letter
// already in its final place, moved up or down by as much as `noise`.
int evaluate(const std::string& word, const std::string& target, int noise, Prng& prng) {
  int score = 0;
  for (std::size_t k = 0; k < word.size(); k++) {
    if (k < target.size() && word[k] == target[k]) score += 10;
  }
  if (noise > 0) score += prng.next_int(2 * noise + 1) - noise;
  return score;
}

// Walk back from the target to the start, marking the chain of thoughts that solved the puzzle.
std::vector<int> solution(const std::vector<Thought>& thoughts, int last) {
  std::vector<int> path;
  for (int at = last; at != -1; at = thoughts[static_cast<std::size_t>(at)].parent) {
    const Thought& thought = thoughts[static_cast<std::size_t>(at)];
    thought.view->mark("path");
    path.push_back(thought.word);
  }
  std::reverse(path.begin(), path.end());
  return path;
}

// Grow the tree level by level for at most `depth` levels, keeping the `width` best-scored thoughts of
// each level. Return the words from start to target (none if the search fails) and the number of model
// calls made: one for each state expanded and one for each proposal scored.
Found search(TracedNodes& tree, Tracer& t, const std::vector<std::string>& words, int start, int target, int width,
             int branch, int depth, int noise, Prng& prng) {
  std::vector<bool> used(words.size(), false);
  used[static_cast<std::size_t>(start)] = true;
  std::vector<Thought> thoughts;
  thoughts.push_back({start, 0, -1, tree.create(0, words[static_cast<std::size_t>(start)])});
  thoughts[0].view->mark("active");
  std::vector<int> beam = {0};
  int calls = 0;
  for (int level = 1; level <= depth; level++) {
    t.set("level", level);
    std::vector<int> candidates;
    for (int at : beam) {
      calls++;
      const std::vector<int> proposals = propose(words, thoughts[static_cast<std::size_t>(at)].word, used, branch);
      TracedNode* view = thoughts[static_cast<std::size_t>(at)].view;
      view->mark("visited");
      for (int word : proposals) {
        used[static_cast<std::size_t>(word)] = true;
        calls++;
        const int score =
            evaluate(words[static_cast<std::size_t>(word)], words[static_cast<std::size_t>(target)], noise, prng);
        const int child = static_cast<int>(thoughts.size());
        thoughts.push_back({word, score, at, tree.create(score, words[static_cast<std::size_t>(word)])});
        TracedNode* child_view = thoughts.back().view;
        std::vector<TracedNode*> children = view->children();
        children.push_back(child_view);
        view->set_children(children);
        child_view->note(std::to_string(score));
        child_view->mark("frontier");
        candidates.push_back(child);
        if (word == target) {  // a finished ladder can be checked for certain, whatever its score
          t.set("model calls", calls);
          return {solution(thoughts, child), calls};
        }
      }
    }
    t.set("model calls", calls);
    if (candidates.empty()) {
      t.note("Dead end at level " + std::to_string(level) + ": no state in the beam has a next step");
      return {{}, calls};
    }
    // Keep the best `width`: a stable insertion sort, highest score first.
    for (std::size_t i = 1; i < candidates.size(); i++) {
      const int moving = candidates[i];
      std::size_t j = i;
      while (j > 0 && thoughts[static_cast<std::size_t>(candidates[j - 1])].score <
                          thoughts[static_cast<std::size_t>(moving)].score) {
        candidates[j] = candidates[j - 1];
        j--;
      }
      candidates[j] = moving;
    }
    beam.clear();
    for (std::size_t rank = 0; rank < candidates.size(); rank++) {
      TracedNode* view = thoughts[static_cast<std::size_t>(candidates[rank])].view;
      if (static_cast<int>(rank) < width) {
        beam.push_back(candidates[rank]);
        view->mark("active");
      } else {
        view->mark("rejected");
      }
    }
  }
  t.note("No solution within " + std::to_string(depth) + " levels");
  return {{}, calls};
}

std::string outcome(const Found& found) {
  if (found.path.empty()) return "fails after " + std::to_string(found.calls) + " model calls";
  return "solves it in " + std::to_string(found.path.size() - 1) + " steps with " + std::to_string(found.calls) +
         " model calls";
}

int index_of(const std::vector<std::string>& words, const std::string& word) {
  return static_cast<int>(std::find(words.begin(), words.end(), word) - words.begin());
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Proposed and scored");
  t.legend("active", "Kept");
  t.legend("visited", "Expanded");
  t.legend("rejected", "Pruned");
  t.legend("path", "Solution");
  std::vector<std::string> words;
  for (const Json& word : input["words"].as_array()) words.push_back(word.as_string());
  const int start = index_of(words, input["start"].as_string());
  const int target = index_of(words, input["target"].as_string());
  const int width = static_cast<int>(input["width"].as_int());
  const int branch = static_cast<int>(input["branch"].as_int());
  const int depth = static_cast<int>(input["depth"].as_int());
  const int noise = static_cast<int>(input["noise"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  t.set("target", input["target"].as_string());
  TracedNodes chain = t.nodes("greedy chain", "tree");
  const Found greedy = search(chain, t, words, start, target, 1, branch, depth, noise, prng);
  t.note("The greedy chain " + outcome(greedy) + ". Now the same puzzle keeping " + std::to_string(width) +
         " states a level");
  TracedNodes tree = t.nodes("tree of thoughts", "tree");
  const Found wide = search(tree, t, words, start, target, width, branch, depth, noise, prng);
  t.note("Width 1 " + outcome(greedy) + "; width " + std::to_string(width) + " " + outcome(wide));
}

ALGOVIZ_TOPIC("agents/tree-of-thoughts", run)

}  // namespace
