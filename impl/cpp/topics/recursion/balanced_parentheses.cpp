// Generating balanced parentheses: every string of n pairs, by backtracking on two counts.
//
// Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
// With `prune` false the second rule becomes "while fewer than n have been closed", and every
// complete string has to be checked at the end instead.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class Generator {
 public:
  Generator(int n, bool prune, TracedText& prefix, TracedNodes& tree, Tracer& t)
      : n_(n), prune_(prune), prefix_(prefix), tree_(tree), t_(t) {}

  void generate(TracedNode* node, int opened, int closed) {
    t_.enter("generate", {{"open", opened}, {"close", closed}});
    if (opened + closed == 2 * n_) {
      if (prune_ || balanced()) {
        node->mark("done");
        found_.push_back(prefix_.str());
        t_.set("found", static_cast<int>(found_.size()));
      } else {
        node->mark("rejected");
      }
      t_.exit();
      return;
    }
    if (opened < n_) {
      extend(node, '(', opened + 1, closed);
    }
    const int limit = prune_ ? opened : n_;
    if (closed < limit) {
      extend(node, ')', opened, closed + 1);
    }
    t_.exit();
  }

  const std::vector<std::string>& found() const { return found_; }

 private:
  // Append the bracket, explore everything that follows it, then take it off again.
  void extend(TracedNode* node, char bracket, int opened, int closed) {
    TracedNode* child = tree_.create(0, std::string(1, bracket));
    if (bracket == '(') {
      node->set_left(child);
    } else {
      node->set_right(child);
    }
    prefix_.append(std::string(1, bracket));
    generate(child, opened, closed);
    prefix_.remove(prefix_.size() - 1);  // backtrack
  }

  // Read the string left to right: is no ")" ever without an earlier "(" to match?
  bool balanced() {
    int depth = 0;
    for (int i = 0; i < prefix_.size(); i++) {
      depth += prefix_.get(i) == '(' ? 1 : -1;
      if (depth < 0) return false;
    }
    return true;
  }

  int n_;
  bool prune_;
  TracedText& prefix_;  // the string built so far, edited in place
  TracedNodes& tree_;   // one node per prefix tried: "(" to the left, ")" to the right
  Tracer& t_;
  std::vector<std::string> found_;
};

// Every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")").
std::vector<std::string> balanced_parentheses(int n, bool prune, Tracer& t) {
  TracedText prefix = t.text("prefix", "");
  TracedNodes tree = t.nodes("choices", "tree");
  Generator generator(n, prune, prefix, tree, t);
  generator.generate(tree.create(0, "*"), 0, 0);
  return generator.found();
}

void run(const Json& input, Tracer& t) {
  const bool prune = input.contains("prune") ? input["prune"].as_bool() : true;
  balanced_parentheses(static_cast<int>(input["n"].as_int()), prune, t);
}

ALGOVIZ_TOPIC("recursion/balanced-parentheses", run)

}  // namespace
