// Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
// fills the gap, deleting widens it, and moving the cursor carries characters across it.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Characters in slots[0..gap_start-1] come before the cursor, those in slots[gap_end..] after it.
//
// The slots between are the gap, free for typing. Each slot holds one character, stored as its
// character code and shown as the character.
class GapBuffer {
 public:
  GapBuffer(Tracer& t, int capacity, const std::string& text)
      : t_(&t), slots_(t.buckets("buffer", capacity)), gap_start_(static_cast<int>(text.size())), gap_end_(capacity) {
    for (int i = 0; i < gap_start_; i++) {
      char ch = text[static_cast<std::size_t>(i)];
      slots_.put(i, ch, std::string(1, ch));
    }
    for (int i = gap_start_; i < gap_end_; i++) {
      slots_.mark(i, "frontier");
    }
    show();
  }

  // Type one character at the cursor: it fills the first slot of the gap.
  void insert(char ch) {
    if (gap_start_ == gap_end_) {
      grow();
    }
    slots_.put(gap_start_, ch, std::string(1, ch));
    slots_.mark(gap_start_, "idle");
    gap_start_++;
  }

  // Delete the character before the cursor: its slot joins the gap. Nothing is moved.
  void backspace() {
    if (gap_start_ == 0) {
      return;
    }
    gap_start_--;
    slots_.remove(gap_start_, 0);
    slots_.mark(gap_start_, "frontier");
  }

  // Put the cursor before character `position`, carrying each character it passes across the gap.
  void move_to(int position) {
    while (gap_start_ > position) {
      // Left: the character before the gap moves to the far end of the gap.
      gap_start_--;
      gap_end_--;
      int code = slots_.peek_key(gap_start_, 0);
      slots_.remove(gap_start_, 0);
      slots_.put(gap_end_, code, std::string(1, static_cast<char>(code)));
      slots_.mark(gap_end_, "idle");
      slots_.mark(gap_start_, "frontier");
    }
    while (gap_start_ < position) {
      // Right: the character after the gap moves to its near end.
      int code = slots_.peek_key(gap_end_, 0);
      slots_.remove(gap_end_, 0);
      slots_.put(gap_start_, code, std::string(1, static_cast<char>(code)));
      slots_.mark(gap_start_, "idle");
      slots_.mark(gap_end_, "frontier");
      gap_start_++;
      gap_end_++;
    }
  }

  // The number of characters in the text.
  int length() const { return slots_.count() - (gap_end_ - gap_start_); }

  // The text, untraced.
  std::string to_string() const {
    std::string text;
    for (int i = 0; i < gap_start_; i++) {
      text += static_cast<char>(slots_.peek_key(i, 0));
    }
    for (int i = gap_end_; i < slots_.count(); i++) {
      text += static_cast<char>(slots_.peek_key(i, 0));
    }
    return text;
  }

  // Show the text with a bar at the cursor, and where the gap is.
  void show() {
    std::string text = to_string();
    std::size_t cursor = static_cast<std::size_t>(gap_start_);
    t_->set("text", text.substr(0, cursor) + "|" + text.substr(cursor));
    t_->set("gap", gap_start_ < gap_end_ ? std::to_string(gap_start_) + ".." + std::to_string(gap_end_ - 1) : "none");
  }

 private:
  // The gap is used up: move to an array twice the size, with the new gap at the cursor.
  void grow() {
    int capacity = slots_.count();
    std::vector<int> before;
    std::vector<int> after;
    for (int i = 0; i < gap_start_; i++) {
      before.push_back(slots_.peek_key(i, 0));
    }
    for (int i = gap_end_; i < capacity; i++) {
      after.push_back(slots_.peek_key(i, 0));
    }
    t_->note("The gap is used up: copy the text into " + std::to_string(2 * capacity) + " slots");
    capacity *= 2;
    slots_.resize(capacity);
    for (int i = 0; i < static_cast<int>(before.size()); i++) {
      int code = before[static_cast<std::size_t>(i)];
      slots_.put(i, code, std::string(1, static_cast<char>(code)));
    }
    gap_end_ = capacity - static_cast<int>(after.size());
    for (int i = 0; i < static_cast<int>(after.size()); i++) {
      int code = after[static_cast<std::size_t>(i)];
      slots_.put(gap_end_ + i, code, std::string(1, static_cast<char>(code)));
    }
    for (int i = gap_start_; i < gap_end_; i++) {
      slots_.mark(i, "frontier");
    }
  }

  Tracer* t_;
  TracedBuckets slots_;
  int gap_start_;  // the cursor: the first free slot
  int gap_end_;    // one past the last free slot
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Gap");
  GapBuffer buffer(t, static_cast<int>(input["capacity"].as_int()), input["text"].as_string());
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "insert") {
      for (char ch : operation[1].as_string()) {
        buffer.insert(ch);
      }
    } else if (name == "backspace") {
      int count = static_cast<int>(operation[1].as_int());
      for (int k = 0; k < count; k++) {
        buffer.backspace();
      }
    } else if (name == "move") {
      buffer.move_to(std::min(static_cast<int>(operation[1].as_int()), buffer.length()));
    }
    buffer.show();
  }
}

ALGOVIZ_TOPIC("linear/gap-buffer", run)

}  // namespace
