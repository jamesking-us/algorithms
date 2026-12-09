// Move-to-front coding: replace each character by its place in a list of symbols, then move it to the front.
#include <algorithm>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A linked list of the symbols in the given order. Returns its head.
TracedNode* symbol_list(const std::string& alphabet, TracedNodes& symbols) {
  TracedNode* head = symbols.create(alphabet[0], std::string(1, alphabet[0]));
  TracedNode* last = head;
  for (std::size_t k = 1; k < alphabet.size(); k++) {
    TracedNode* node = symbols.create(alphabet[k], std::string(1, alphabet[k]));
    last->set_next(node);
    last = node;
  }
  symbols.pointer("head", head);
  return head;
}

// Unlink `node`, which follows `before`, and link it in at the front. Returns the new head.
TracedNode* to_front(TracedNodes& symbols, TracedNode* head, TracedNode* before, TracedNode* node) {
  if (before == nullptr) return head;  // it is the head already
  before->set_next(node->next());
  node->set_next(head);
  symbols.pointer("head", node);
  return node;
}

// Write the place of each character in the list, which changes as it goes. Returns the list's final head.
//
// The places are written as digits, so the list may hold at most ten symbols.
TracedNode* encode(TracedText& source, TracedNodes& symbols, TracedNode* head, TracedText& output) {
  for (int i = 0; i < source.size(); i++) {
    char ch = source.get(i);
    TracedNode* before = nullptr;
    TracedNode* node = head;
    int index = 0;
    symbols.pointer("cur", node);
    while (node->value() != ch) {  // walk down the list until the character is found
      before = node;
      node = node->next();
      index++;
      symbols.pointer("cur", node);
    }
    output.append(std::to_string(index));
    head = to_front(symbols, head, before, node);
    source.mark(i, "done");
  }
  symbols.drop("cur");
  return head;
}

// Undo the coding with a list that starts the same way and makes exactly the same moves.
std::string decode(TracedText& output, TracedNodes& symbols, TracedNode* head, TracedText& decoded) {
  for (int k = 0; k < output.size(); k++) {
    int index = output.get(k) - '0';
    TracedNode* before = nullptr;
    TracedNode* node = head;
    symbols.pointer("cur", node);
    for (int step = 0; step < index; step++) {
      before = node;
      node = node->next();
      symbols.pointer("cur", node);
    }
    decoded.append(std::string(1, static_cast<char>(node->value())));
    head = to_front(symbols, head, before, node);
  }
  symbols.drop("cur");
  return decoded.str();
}

// Free every node of the list.
void release(TracedNodes& symbols, TracedNode* head) {
  symbols.drop("head");
  TracedNode* node = head;
  while (node != nullptr) {
    TracedNode* after = node->next();
    symbols.free(node);
    node = after;
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Encoded");
  TracedText source = t.text("input", input["text"].as_string());
  TracedText output = t.text("output", "");
  output.align(source, 0);
  std::string alphabet = source.str();  // a real coder starts with all 256 byte values
  std::sort(alphabet.begin(), alphabet.end());
  alphabet.erase(std::unique(alphabet.begin(), alphabet.end()), alphabet.end());
  TracedNodes symbols = t.nodes("symbols", "list");
  TracedNode* head = encode(source, symbols, symbol_list(alphabet, symbols), output);
  int zeros = static_cast<int>(std::count(output.str().begin(), output.str().end(), '0'));
  t.note("Zeros, each the same character as the one before: " + std::to_string(zeros) + " of " +
         std::to_string(output.size()));
  release(symbols, head);
  t.note("The decoder starts from the same list as the encoder did");
  TracedText decoded = t.text("decoded", "");
  decode(output, symbols, symbol_list(alphabet, symbols), decoded);
  t.note("Making the same moves, the decoder got back " + decoded.str());
}

ALGOVIZ_TOPIC("strings/move-to-front", run)

}  // namespace
