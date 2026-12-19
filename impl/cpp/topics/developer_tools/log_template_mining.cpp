// Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
// down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
// holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
// holds a short list of templates of that length. The line joins the most similar template if the share
// of positions where the two agree reaches a threshold, and every position where they differ becomes
// <*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
// differing, as in the original algorithm.
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string WILDCARD = "<*>";
constexpr int LINE = 0, TEMPLATE = 1;  // the rows of the comparison table

bool has_digit(const std::string& token) {
  return std::any_of(token.begin(), token.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
}

std::vector<std::string> split(const std::string& line) {
  std::vector<std::string> tokens;
  std::string token;
  for (char ch : line) {
    if (ch == ' ') {
      if (!token.empty()) tokens.push_back(token);
      token.clear();
    } else {
      token += ch;
    }
  }
  if (!token.empty()) tokens.push_back(token);
  return tokens;
}

std::string join(const std::vector<std::string>& tokens) {
  std::string text;
  for (std::size_t k = 0; k < tokens.size(); k++) text += (k > 0 ? " " : "") + tokens[k];
  return text;
}

// How many positions agree, and how many of the template's tokens are wildcards.
std::pair<int, int> similarity(const std::vector<std::string>& tmpl, const std::vector<std::string>& tokens) {
  int same = 0, wildcards = 0;
  for (std::size_t k = 0; k < tmpl.size() && k < tokens.size(); k++) {
    if (tmpl[k] == WILDCARD) {
      wildcards++;
    } else if (tmpl[k] == tokens[k]) {
      same++;
    }
  }
  return {same, wildcards};
}

std::vector<std::string> column_labels(int width) {
  std::vector<std::string> labels;
  for (int k = 0; k < width; k++) labels.push_back(std::to_string(k + 1));
  return labels;
}

class Miner {
 public:
  Miner(int depth, int threshold, int width, Tracer& t)
      : depth_(depth),
        threshold_(threshold),
        t_(t),
        tree_(t.empty_graph("parse tree", true, "layers-down")),
        root_(tree_.add_node("root")),
        compare_(t.table("compare", {"line", "template"}, column_labels(width))),
        shown_(2, std::vector<std::string>(static_cast<std::size_t>(width))),
        marks_(2, std::vector<std::string>(static_cast<std::size_t>(width), "idle")) {
    children_.emplace_back();
  }

  int templates() const { return static_cast<int>(templates_.size()); }
  const std::vector<std::string>& template_tokens(int k) const { return templates_[static_cast<std::size_t>(k)]; }
  int count(int k) const { return counts_[static_cast<std::size_t>(k)]; }

  // Parse one line and return the number of the template it joins.
  int add(const std::string& line) {
    for (int node : lit_) tree_.mark_node(node, "idle");
    lit_.clear();
    std::vector<std::string> tokens = split(line);
    int n = static_cast<int>(tokens.size());
    show_row(LINE, tokens);
    for (int k = 0; k < n; k++) mark_cell(LINE, k, k < depth_ ? "active" : "idle");
    int leaf = route(tokens);
    std::vector<int>& group = groups_[leaf];
    if (group.empty()) {
      show_row(TEMPLATE, {});
      show_template(-1);
      t_.set("similarity", "no template in this leaf yet");
    }
    int best = -1, best_same = -1, best_wildcards = -1;
    for (int number : group) {
      const std::vector<std::string>& tmpl = templates_[static_cast<std::size_t>(number)];
      show_row(TEMPLATE, tmpl);
      show_template(number);
      for (int k = 0; k < static_cast<int>(tmpl.size()); k++) {
        const std::string& word = tmpl[static_cast<std::size_t>(k)];
        if (word == WILDCARD) {
          mark_cell(TEMPLATE, k, "frontier");
        } else {
          mark_cell(TEMPLATE, k, word == tokens[static_cast<std::size_t>(k)] ? "done" : "rejected");
        }
      }
      auto [same, wildcards] = similarity(tmpl, tokens);
      t_.set("similarity", "T" + std::to_string(number + 1) + ": " + std::to_string(same) + "/" + std::to_string(n) +
                               " = " + std::to_string(same * 100 / n) + "%");
      if (same > best_same || (same == best_same && wildcards > best_wildcards)) {
        best = number;
        best_same = same;
        best_wildcards = wildcards;
      }
    }
    if (best >= 0 && best_same * 100 >= threshold_ * n) {
      std::size_t b = static_cast<std::size_t>(best);
      counts_[b]++;
      std::vector<std::string>& tmpl = templates_[b];
      bool changed = false;
      for (std::size_t k = 0; k < tmpl.size(); k++) {
        if (tmpl[k] != WILDCARD && tmpl[k] != tokens[k]) {
          tmpl[k] = WILDCARD;
          changed = true;
        }
      }
      if (changed) {
        show_row(TEMPLATE, tmpl);
        for (std::size_t k = 0; k < tmpl.size(); k++) {
          if (tmpl[k] == WILDCARD) mark_cell(TEMPLATE, static_cast<int>(k), "frontier");
        }
        t_.note("T" + std::to_string(best + 1) + " absorbs the line: the positions that differ become " + WILDCARD);
      }
    } else {
      if (best >= 0 && !split_noted_) {
        split_noted_ = true;
        t_.note("No template in this leaf reaches " + std::to_string(threshold_) + "%: the line starts a new one");
      }
      best = templates();
      templates_.push_back(tokens);
      counts_.push_back(1);
      group.push_back(best);
      int node = tree_.add_node("T" + std::to_string(best + 1));
      children_.emplace_back();
      tree_.add_edge(leaf, node);
      template_node_.push_back(node);
    }
    std::size_t b = static_cast<std::size_t>(best);
    show_template(best);
    tree_.set_value(template_node_[b], counts_[b]);
    light(template_node_[b]);
    return best;
  }

 private:
  // Put tokens in one row of the comparison table, changing only cells that differ.
  void show_row(int row, const std::vector<std::string>& tokens) {
    std::vector<std::string>& shown = shown_[static_cast<std::size_t>(row)];
    for (std::size_t k = 0; k < shown.size(); k++) {
      std::string text = k < tokens.size() ? tokens[k] : "";
      if (text != shown[k]) {
        if (text.empty()) {
          compare_.clear(row, static_cast<int>(k));
        } else {
          compare_.set_text(row, static_cast<int>(k), text);
        }
        shown[k] = text;
      }
      if (text.empty()) mark_cell(row, static_cast<int>(k), "idle");
    }
  }

  // Show template `number` (-1 for none) in the variables, if it changes.
  void show_template(int number) {
    std::string text = number < 0 ? "" : "T" + std::to_string(number + 1) + ": " + join(templates_[static_cast<std::size_t>(number)]);
    if (text == shown_template_) return;
    if (number < 0) {
      t_.set("template", Json());
    } else {
      t_.set("template", text);
    }
    shown_template_ = text;
  }

  void mark_cell(int row, int k, const std::string& state) {
    std::string& mark = marks_[static_cast<std::size_t>(row)][static_cast<std::size_t>(k)];
    if (mark != state) {
      compare_.mark(row, k, state);
      mark = state;
    }
  }

  void light(int node) {
    tree_.mark_node(node, "active");
    lit_.push_back(node);
  }

  // The child of a tree node under `key`, made if it is new.
  int child(int node, const std::string& key) {
    std::map<std::string, int>& below = children_[static_cast<std::size_t>(node)];
    auto found = below.find(key);
    if (found != below.end()) return found->second;
    int made = tree_.add_node(key);
    tree_.add_edge(node, made);
    children_.emplace_back();
    children_[static_cast<std::size_t>(node)][key] = made;
    return made;
  }

  // Walk from the root to the leaf for these tokens, making nodes as needed.
  int route(const std::vector<std::string>& tokens) {
    std::string key = "len " + std::to_string(tokens.size());
    if (children_[static_cast<std::size_t>(root_)].count(key) == 0 && !templates_.empty()) {
      t_.note("The first line with " + std::to_string(tokens.size()) +
              " tokens: it can only join a template of the same length");
    }
    int node = child(root_, key);
    light(node);
    for (int k = 0; k < depth_ && k < static_cast<int>(tokens.size()); k++) {
      const std::string& token = tokens[static_cast<std::size_t>(k)];
      node = child(node, has_digit(token) ? WILDCARD : token);
      light(node);
    }
    return node;
  }

  int depth_;      // how many leading tokens route a line
  int threshold_;  // in percent
  Tracer& t_;
  TracedGraph tree_;
  int root_;
  TracedGrid compare_;
  std::vector<std::map<std::string, int>> children_;  // tree node -> key -> child
  std::map<int, std::vector<int>> groups_;            // leaf node -> the templates in it
  std::vector<std::vector<std::string>> templates_;
  std::vector<int> counts_;
  std::vector<int> template_node_;  // the tree node drawn for each template
  std::vector<std::vector<std::string>> shown_;
  std::vector<std::vector<std::string>> marks_;
  std::vector<int> lit_;  // the tree nodes marked for the current line
  bool split_noted_ = false;
  std::string shown_template_;  // the template the variables show; "" for none
};

// Parse every line; return the template each line joined.
std::vector<int> mine(const std::vector<std::string>& lines, int depth, int threshold, Tracer& t) {
  int width = 0;
  for (const std::string& line : lines) width = std::max(width, static_cast<int>(split(line).size()));
  Miner miner(depth, threshold, width, t);
  t.set("threshold", std::to_string(threshold) + "%");
  std::vector<int> joined;
  int count = static_cast<int>(lines.size());
  for (int k = 0; k < count; k++) {
    t.set("line", std::to_string(k + 1) + " of " + std::to_string(count) + ": " + join(split(lines[static_cast<std::size_t>(k)])));
    joined.push_back(miner.add(lines[static_cast<std::size_t>(k)]));
  }
  TracedSymbolList listing = t.symbol_list("templates");
  for (int k = 0; k < miner.templates(); k++) {
    listing.append("T" + std::to_string(k + 1) + " (" + std::to_string(miner.count(k)) + "): " + join(miner.template_tokens(k)));
  }
  t.note(std::to_string(count) + " lines, " + std::to_string(miner.templates()) + " templates at a threshold of " +
         std::to_string(threshold) + "%");
  return joined;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Route");
  t.legend("done", "Agrees");
  t.legend("rejected", "Differs");
  t.legend("frontier", "Wildcard");
  std::vector<std::string> lines;
  for (const Json& line : input["lines"].as_array()) lines.push_back(line.as_string());
  mine(lines, static_cast<int>(input["depth"].as_int()), static_cast<int>(input["threshold"].as_int()), t);
}

ALGOVIZ_TOPIC("developer-tools/log-template-mining", run)

}  // namespace
