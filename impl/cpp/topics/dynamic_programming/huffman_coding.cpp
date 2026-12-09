// Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left.
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Join the trees of a forest, two at a time, into one Huffman tree and return its root.
//
// Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
TracedNode* build_tree(const std::string& symbols, const std::vector<int>& frequencies, TracedNodes& forest,
                       Tracer& t) {
  std::vector<TracedNode*> made;  // every node by its number, which is the order of creation
  // Node numbers, lightest tree first; ties go to the older node.
  TracedPriorityQueue pending = t.priority_queue("pending");
  for (std::size_t k = 0; k < symbols.size(); k++) {
    TracedNode* leaf = forest.create(frequencies[k], std::string(1, symbols[k]));
    leaf->note(std::to_string(frequencies[k]));
    made.push_back(leaf);
    pending.push(leaf->id(), frequencies[k]);
  }

  while (pending.size() > 1) {
    TracedNode* first = made[static_cast<std::size_t>(pending.pop())];
    const int lighter = first->value();
    TracedNode* second = made[static_cast<std::size_t>(pending.pop())];
    const int heavier = second->value();
    TracedNode* parent = forest.create(lighter + heavier);  // the two lightest trees become one
    parent->set_left(first);
    parent->set_right(second);
    made.push_back(parent);
    pending.push(parent->id(), lighter + heavier);
  }
  TracedNode* root = made[static_cast<std::size_t>(pending.pop())];
  forest.pointer("root", root);
  return root;
}

// Read the codes off the tree: a step to the left is a 0, a step to the right is a 1.
void assign_codes(TracedNode* node, const std::string& code, std::map<char, std::string>& codes,
                  const std::string& symbols) {
  if (node->left() == nullptr) {  // a leaf: the path that led here is its symbol's code
    const std::string word = code.empty() ? "0" : code;  // a lone symbol still needs one bit
    codes[symbols[static_cast<std::size_t>(node->id())]] = word;
    node->note(word);
    node->mark("done");
    return;
  }
  assign_codes(node->left(), code + "0", codes, symbols);
  assign_codes(node->right(), code + "1", codes, symbols);
}

// Return the code of every symbol and the message written in those codes.
//
// The message may use only the given symbols.
std::pair<std::map<char, std::string>, std::string> huffman(const std::string& symbols,
                                                            const std::vector<int>& frequencies,
                                                            const std::string& message, Tracer& t) {
  TracedNodes forest = t.nodes("tree", "tree");
  TracedNode* root = build_tree(symbols, frequencies, forest, t);
  std::map<char, std::string> codes;
  assign_codes(root, "", codes, symbols);

  int total = 0;  // the bits needed for a text in which every symbol appears as often as its frequency says
  int fixed = 0;  // the same text with a code of equal length for every symbol
  int width = 1;
  while ((std::size_t{1} << width) < symbols.size()) {
    width++;
  }
  for (std::size_t k = 0; k < symbols.size(); k++) {
    total += frequencies[k] * static_cast<int>(codes[symbols[k]].size());
    fixed += frequencies[k] * width;
  }
  t.set("bits", total);
  t.set("fixed-length bits", fixed);

  TracedText text = t.text("text", message);
  TracedText code = t.text("code", "");
  for (int i = 0; i < text.size(); i++) {
    const char symbol = text.get(i);
    code.append(codes[symbol]);
  }
  return {codes, code.str()};
}

void run(const Json& input, Tracer& t) {
  huffman(input["symbols"].as_string(), input["frequencies"].as_int_vector(), input["message"].as_string(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/huffman-coding", run)

}  // namespace
