// LZ78 compression: send each new phrase as the number of the longest phrase already known and one more character.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kIndex = 0, kChar = 1;  // the rows of the output table: one column for each pair sent
const char* const kNone = "-";  // the character of a last pair that has none: the input ended inside a known phrase

// One pair sent: the number of a known phrase and the character after it ("" for none).
using Pair = std::pair<int, std::string>;

// The phrases with their numbers, kept as a trie: the path from the root to a node spells its phrase.
//
// Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child,
// reached through a link named by that character.
class Dictionary {
 public:
  explicit Dictionary(Tracer& t) : nodes(t.nodes("dictionary", "tree")) {
    root = nodes.create(0, "·");
    root->note("0");
    phrases.push_back("");
    by_index.push_back(root);
  }

  // Give the phrase of `parent` followed by `ch` the next number.
  TracedNode* add(TracedNode* parent, char ch) {
    int index = static_cast<int>(phrases.size());
    std::string phrase = phrases[static_cast<std::size_t>(parent->peek())] + ch;
    TracedNode* node = nodes.create(index, phrase);
    node->note(std::to_string(index));
    parent->set_child(std::string(1, ch), node);
    phrases.push_back(phrase);
    by_index.push_back(node);
    return node;
  }

  TracedNodes nodes;
  TracedNode* root;
  std::vector<std::string> phrases;  // by number
  std::vector<TracedNode*> by_index;
};

// Read the longest known phrase plus one character, send that as a pair, and add it to the dictionary.
std::vector<Pair> compress(TracedText& source, Dictionary& dictionary, TracedGrid& output) {
  TracedNodes& nodes = dictionary.nodes;
  std::vector<Pair> pairs;
  int n = source.size();
  int start = 0;  // where the current phrase begins
  TracedNode* node = dictionary.root;
  nodes.pointer("phrase", node);
  for (int i = 0; i < n; i++) {
    char ch = source.get(i);
    TracedNode* longer = node->child(std::string(1, ch));
    if (longer != nullptr) {
      node = longer;  // the phrase so far, one character longer, is known: keep going
      nodes.pointer("phrase", node);
      source.range("phrase", start, i);
      continue;
    }
    // The longest known phrase followed by ch is new: send it as a pair and learn it.
    int index = node->value();
    int column = static_cast<int>(pairs.size());
    output.set(kIndex, column, index);
    output.set_text(kChar, column, std::string(1, ch));
    pairs.emplace_back(index, std::string(1, ch));
    dictionary.add(node, ch);
    source.range("encoded part", 0, i);
    if (i > start) {
      source.range("phrase", 0, -1);
    }
    start = i + 1;
    node = dictionary.root;
    nodes.pointer("phrase", node);
  }
  if (node != dictionary.root) {
    // The input ended inside a phrase that is already known: send its number with no character.
    int index = node->value();
    int column = static_cast<int>(pairs.size());
    output.set(kIndex, column, index);
    output.set_text(kChar, column, kNone);
    pairs.emplace_back(index, "");
    source.range("encoded part", 0, n - 1);
    source.range("phrase", 0, -1);
  }
  nodes.drop("phrase");
  return pairs;
}

// Rebuild the text from the pairs alone. Pair k teaches the decoder phrase k: phrase `index` plus the character.
std::string decompress(TracedGrid& output, const std::vector<Pair>& pairs, Dictionary& dictionary, TracedText& decoded,
                       Tracer& t) {
  TracedNodes& nodes = dictionary.nodes;
  dictionary.root->mark("visited");
  for (int k = 0; k < static_cast<int>(pairs.size()); k++) {
    int index = output.get(kIndex, k);
    output.get(kChar, k);
    const std::string& ch = pairs[static_cast<std::size_t>(k)].second;  // the table shows the character; the pairs keep it
    nodes.pointer("pair", dictionary.by_index[static_cast<std::size_t>(index)]);
    decoded.append(dictionary.phrases[static_cast<std::size_t>(index)] + ch);
    if (!ch.empty()) {
      dictionary.by_index[static_cast<std::size_t>(k + 1)]->mark("visited");  // learned: phrase `index` followed by ch
    }
  }
  nodes.drop("pair");
  t.note("The decoder rebuilt the text and learned the same " + std::to_string(dictionary.phrases.size() - 1) +
         " phrases");
  return decoded.str();
}

void run(const Json& input, Tracer& t) {
  std::string text = input["text"].as_string();
  t.legend("visited", "Learned");
  TracedText source = t.text("input", text);
  Dictionary dictionary(t);
  // At most one pair per character, so the output has room for as many pairs as the input has characters.
  std::vector<std::string> columns;
  for (std::size_t k = 0; k < text.size(); k++) columns.push_back(std::to_string(k + 1));
  TracedGrid output = t.table("output", {"index", "char"}, columns);
  std::vector<Pair> pairs = compress(source, dictionary, output);
  t.note(std::to_string(text.size()) + " characters became " + std::to_string(pairs.size()) + " pairs");
  TracedText decoded = t.text("decoded", "");
  decompress(output, pairs, dictionary, decoded, t);
}

ALGOVIZ_TOPIC("strings/lz78-compression", run)

}  // namespace
