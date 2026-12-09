// LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The phrases with their codes, kept as a trie: the path from the root to a node spells its phrase.
//
// The node of a phrase is labelled with the phrase and shows its code beside it. A phrase
// one character longer is a child of it, reached through a link named by that character.
class Dictionary {
 public:
  Dictionary(const std::string& alphabet, Tracer& t) : nodes(t.nodes("dictionary", "tree")) {
    root = nodes.create(-1, "·");
    for (char ch : alphabet) add(root, ch);
  }

  // Give the phrase of `parent` followed by `ch` the next free code.
  TracedNode* add(TracedNode* parent, char ch) {
    int code = size();
    std::string phrase = (parent == root ? std::string() : phrases[static_cast<std::size_t>(parent->peek())]) + ch;
    TracedNode* node = nodes.create(code, phrase);
    node->note(std::to_string(code));
    parent->set_child(std::string(1, ch), node);
    phrases.push_back(phrase);
    by_code.push_back(node);
    return node;
  }

  int size() const { return static_cast<int>(phrases.size()); }

  TracedNodes nodes;
  TracedNode* root;
  std::vector<std::string> phrases;  // by code
  std::vector<TracedNode*> by_code;
};

// Read the longest phrase already in the dictionary, send its code, and add that phrase plus the next character.
std::vector<int> compress(TracedText& source, Dictionary& dictionary, TracedList& output) {
  TracedNodes& nodes = dictionary.nodes;
  int n = source.size();
  int start = 0;  // where the current phrase begins
  char first = source.get(0);
  TracedNode* node = dictionary.root->child(std::string(1, first));
  nodes.pointer("phrase", node);
  source.range("phrase", 0, 0);
  for (int i = 1; i < n; i++) {
    char ch = source.get(i);
    TracedNode* longer = node->child(std::string(1, ch));
    if (longer != nullptr) {
      node = longer;  // the phrase so far, one character longer, is known: keep going
      nodes.pointer("phrase", node);
      source.range("phrase", start, i);
      continue;
    }
    output.append(node->value());  // the longest known phrase ends before i: send its code
    source.range("sent", 0, i - 1);
    dictionary.add(node, ch);
    start = i;
    node = dictionary.root->child(std::string(1, ch));
    nodes.pointer("phrase", node);
    source.range("phrase", i, i);
  }
  output.append(node->value());
  source.range("sent", 0, n - 1);
  source.range("phrase", 0, -1);
  nodes.drop("phrase");
  return output.to_vector();
}

// Rebuild the text and, one step behind the encoder, the same dictionary.
//
// The decoder starts knowing only the single characters, marked as learned. Each code
// teaches it one more phrase: the phrase before followed by the first character of this one.
std::string decompress(TracedList& codes, Dictionary& dictionary, int alphabet_size, TracedText& decoded, Tracer& t) {
  TracedNodes& nodes = dictionary.nodes;
  for (int code = 0; code < alphabet_size; code++) dictionary.by_code[static_cast<std::size_t>(code)]->mark("visited");
  int known = alphabet_size;
  std::string previous;
  for (int k = 0; k < codes.size(); k++) {
    int code = codes.get(k);
    t.set("code", code);
    std::string phrase;
    if (code < known) {
      phrase = dictionary.phrases[static_cast<std::size_t>(code)];
    } else {
      // The encoder added this code just before sending it: the phrase before, plus its own first character.
      t.note("Code " + std::to_string(code) + " is not known yet: it can only be " + previous +
             " plus its own first character, " + previous[0]);
      phrase = previous + previous[0];
    }
    nodes.pointer("code", dictionary.by_code[static_cast<std::size_t>(code)]);
    decoded.append(phrase);
    if (!previous.empty()) {
      // learned: the phrase before plus the first character of this one
      dictionary.by_code[static_cast<std::size_t>(known)]->mark("visited");
      known++;
    }
    previous = phrase;
  }
  nodes.drop("code");
  t.set("code", Json());
  t.note("The decoder rebuilt the text and learned the same " + std::to_string(dictionary.size()) + " phrases");
  return decoded.str();
}

void run(const Json& input, Tracer& t) {
  std::string text = input["text"].as_string();
  std::string alphabet = text;  // a real coder starts with all 256 byte values
  std::sort(alphabet.begin(), alphabet.end());
  alphabet.erase(std::unique(alphabet.begin(), alphabet.end()), alphabet.end());
  t.legend("visited", "Learned");
  TracedText source = t.text("input", text);
  Dictionary dictionary(alphabet, t);
  TracedList output = t.list("output");
  std::vector<int> codes = compress(source, dictionary, output);
  t.note(std::to_string(text.size()) + " characters became " + std::to_string(codes.size()) + " codes");
  TracedText decoded = t.text("decoded", "");
  decompress(output, dictionary, static_cast<int>(alphabet.size()), decoded, t);
}

ALGOVIZ_TOPIC("strings/lzw-compression", run)

}  // namespace
