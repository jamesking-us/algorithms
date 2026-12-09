// Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
// text is never changed and typed text is only ever appended to the add buffer, so an edit changes
// the list of pieces and never moves the text.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kOriginal = 0;
constexpr int kAdd = 1;

// The document is the pieces read in order. A piece says which buffer, where in it, and how long.
//
// Each piece is a node in a linked list; its value is its length, and it shows the text it stands for.
class PieceTable {
 public:
  PieceTable(Tracer& t, const std::string& text)
      : original_(t.text("original", text)), added_(t.text("add buffer", "")), list_(t.nodes("pieces", "list")) {
    if (!text.empty()) {
      head_ = piece(kOriginal, 0, static_cast<int>(text.size()));
    }
    list_.pointer("head", head_);
  }

  // Insert text before character `position`: append it to the add buffer and link in one new piece.
  void insert(int position, const std::string& text) {
    auto [before, after] = split_at(position);
    int start = added_.size();
    added_.append(text);
    TracedNode* node = piece(kAdd, start, static_cast<int>(text.size()));
    node->set_next(after);
    link(before, node);
  }

  // Delete `count` characters from `position`: cut at both ends and unlink the pieces between.
  void remove(int position, int count) {
    TracedNode* last = split_at(position + count).second;
    auto [before, node] = split_at(position);
    link(before, last);
    while (node != last) {
      TracedNode* following = node->next();
      list_.free(node);
      node = following;
    }
  }

  // The document, untraced: the pieces' text in order.
  std::string to_string() const {
    std::string text;
    for (TracedNode* node = head_; node != nullptr; node = node->next()) {
      std::size_t id = static_cast<std::size_t>(node->id());
      text += buffer(buffer_of_[id]).str().substr(static_cast<std::size_t>(start_of_[id]),
                                                  static_cast<std::size_t>(node->peek()));
    }
    return text;
  }

 private:
  TracedText& buffer(int which) { return which == kOriginal ? original_ : added_; }
  const TracedText& buffer(int which) const { return which == kOriginal ? original_ : added_; }

  // A new piece: `length` characters of a buffer from `start`.
  TracedNode* piece(int which, int start, int length) {
    TracedNode* node = list_.create(length);  // drawn as its length: a span of text does not fit a node
    buffer_of_.push_back(which);
    start_of_.push_back(start);
    node->note((which == kOriginal ? "orig " : "add ") + std::to_string(start));
    return node;
  }

  // Highlight in its buffer the span a piece stands for, or no span if `node` is null.
  void show_span(TracedNode* node) {
    int which = node == nullptr ? -1 : buffer_of_[static_cast<std::size_t>(node->id())];
    if (shown_ != -1 && shown_ != which) {
      buffer(shown_).range("piece", 0, -1);
    }
    if (node != nullptr) {
      int start = start_of_[static_cast<std::size_t>(node->id())];
      buffer(which).range("piece", start, start + node->peek() - 1);
    }
    shown_ = which;
  }

  // Make a piece boundary at `position` and return the pieces either side of it.
  //
  // Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
  // piece by two: the characters before the position and those from it on.
  std::pair<TracedNode*, TracedNode*> split_at(int position) {
    TracedNode* before = nullptr;
    TracedNode* node = head_;
    while (node != nullptr) {
      list_.pointer("cur", node);
      show_span(node);
      int length = node->value();
      if (position < length) {
        break;
      }
      position -= length;  // the whole piece comes before the position
      before = node;
      node = node->next();
    }
    list_.drop("cur");
    show_span(nullptr);
    if (node == nullptr || position == 0) {
      return {before, node};
    }
    // The position is inside this piece: split it in two.
    int which = buffer_of_[static_cast<std::size_t>(node->id())];
    int start = start_of_[static_cast<std::size_t>(node->id())];
    TracedNode* left = piece(which, start, position);
    TracedNode* right = piece(which, start + position, node->peek() - position);
    left->set_next(right);
    right->set_next(node->next());
    link(before, left);
    list_.free(node);
    return {left, right};
  }

  // Make `node` follow `before`, or be the first piece if `before` is null.
  void link(TracedNode* before, TracedNode* node) {
    if (before == nullptr) {
      head_ = node;
      list_.pointer("head", node);
    } else {
      before->set_next(node);
    }
  }

  TracedText original_;  // never changed
  TracedText added_;     // only ever appended to
  TracedNodes list_;
  std::vector<int> buffer_of_;  // buffer_of_[node id]: which buffer the piece is a span of
  std::vector<int> start_of_;   // start_of_[node id]: where in that buffer it starts
  TracedNode* head_ = nullptr;
  int shown_ = -1;  // the buffer in which a piece's span is highlighted, or -1
};

void run(const Json& input, Tracer& t) {
  PieceTable table(t, input["text"].as_string());
  t.set("document", table.to_string());
  for (const Json& operation : input["operations"].as_array()) {
    int position = static_cast<int>(operation[1].as_int());
    if (operation[0].as_string() == "insert") {
      const std::string& text = operation[2].as_string();
      t.note("Insert \"" + text + "\" before character " + std::to_string(position));
      table.insert(position, text);
    } else {
      int count = static_cast<int>(operation[2].as_int());
      t.note("Delete " + std::to_string(count) + " characters from character " + std::to_string(position));
      table.remove(position, count);
    }
    t.set("document", table.to_string());
  }
}

ALGOVIZ_TOPIC("linear/piece-table", run)

}  // namespace
