// Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
// anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
// keeping a state and a stack of the containers still open, so that after every fragment it can say which
// top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
// exactly where.
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int STATUS = 0, CHARS = 1;  // the columns of the fields table

enum class State {
  Start,
  FirstKey,
  Key,
  Colon,
  Value,
  FirstItem,
  AfterValue,
  String,
  Escape,
  Unicode,
  Literal,
  Minus,
  Zero,
  Integer,
  Point,
  Fraction,
  Exponent,
  ExponentSign,
  ExponentDigits,
  End,
};

bool one_of(char ch, std::string_view set) { return set.find(ch) != std::string_view::npos; }
bool is_digit(char ch) { return ch >= '0' && ch <= '9'; }
bool in_number(State state) { return state >= State::Minus && state <= State::ExponentDigits; }

// The states in which a number may stop.
bool ended_number(State state) {
  return state == State::Zero || state == State::Integer || state == State::Fraction || state == State::ExponentDigits;
}

// A JSON parser that can be fed one character at a time. Its whole memory is the state, the stack of
// open containers and a few counters, so it can stop after any character and go on with the next.
class StreamParser {
 public:
  StreamParser(TracedSymbolStack& stack, TracedGrid& fields, std::vector<std::string> names)
      : stack_(stack), fields_(fields), names_(std::move(names)), values_(names_.size()) {}

  State state() const { return state_; }
  const std::string& text() const { return text_; }                // everything received so far
  const std::string& error() const { return error_; }              // what was expected where the input went wrong
  const std::vector<std::string>& names() const { return names_; }  // the top-level fields: the rows of the table
  const std::vector<std::string>& values() const { return values_; }  // each complete value's text, "" until then
  int field() const { return field_; }  // the row of the field whose value is arriving, -1 between values
  int value_start() const { return value_start_; }
  int number_start() const { return number_start_; }

  // Consume one character. False if no JSON object can continue this way.
  bool feed(char ch) {
    const int pos = static_cast<int>(text_.size());
    text_ += ch;
    if (in_number(state_)) {
      if (number(ch)) return true;
      if (!ended_number(state_)) return fail("a digit");
      end_value(pos);  // the number ended before this character, which is still to be dealt with
    }
    const State state = state_;
    if (state == State::String) {
      if (ch == '"') {
        if (is_key_) {
          end_key(pos);
        } else {
          end_value(pos + 1);
        }
      } else if (ch == '\\') {
        state_ = State::Escape;
      } else if (static_cast<unsigned char>(ch) < ' ') {
        return fail("no control character inside a string");
      }
      return true;
    }
    if (state == State::Escape) {
      if (ch == 'u') {
        state_ = State::Unicode;
        hex_left_ = 4;
      } else if (one_of(ch, "\"\\/bfnrt")) {
        state_ = State::String;
      } else {
        return fail("one of \" \\ / b f n r t u after a backslash");
      }
      return true;
    }
    if (state == State::Unicode) {
      if (!one_of(ch, "0123456789abcdefABCDEF")) return fail("a hexadecimal digit");
      hex_left_--;
      if (hex_left_ == 0) state_ = State::String;
      return true;
    }
    if (state == State::Literal) {
      if (ch != literal_[0]) return fail("\"" + literal_.substr(0, 1) + "\"");
      literal_.erase(0, 1);
      if (literal_.empty()) end_value(pos + 1);
      return true;
    }
    if (one_of(ch, " \t\n\r")) return true;  // between tokens, white space means nothing
    if (state == State::Start) {
      if (ch != '{') return fail("{ to open the arguments");
      stack_.push("{");
      state_ = State::FirstKey;
    } else if (state == State::FirstKey || state == State::Key) {
      if (ch == '"') {
        is_key_ = true;
        key_start_ = pos + 1;
        state_ = State::String;
      } else if (ch == '}' && state == State::FirstKey) {
        close(pos);
      } else {
        return fail(std::string("a key in double quotes") + (state == State::FirstKey ? " or }" : ""));
      }
    } else if (state == State::Colon) {
      if (ch != ':') return fail(":");
      state_ = State::Value;
    } else if (state == State::Value || state == State::FirstItem) {
      if (ch == ']' && state == State::FirstItem) {
        close(pos);
      } else {
        return begin_value(ch, pos);
      }
    } else if (state == State::AfterValue) {
      const bool in_object = stack_.top() == "{";
      if (ch == ',') {
        state_ = in_object ? State::Key : State::Value;
      } else if ((ch == '}' && in_object) || (ch == ']' && !in_object)) {
        close(pos);
      } else {
        return fail(in_object ? ", or }" : ", or ]");
      }
    } else {  // State::End
      return fail("nothing after the closing }");
    }
    return true;
  }

 private:
  bool begin_value(char ch, int pos) {
    if (stack_.size() == 1) {  // directly inside the arguments object: a field's value starts here
      field_ = key_row_;
      value_start_ = pos;
      values_[static_cast<std::size_t>(field_)] = "";
      fields_.set_text(field_, STATUS, "part");
      fields_.mark(field_, STATUS, "active");
    }
    if (ch == '"') {
      is_key_ = false;
      state_ = State::String;
    } else if (ch == '{') {
      stack_.push("{");
      state_ = State::FirstKey;
    } else if (ch == '[') {
      stack_.push("[");
      state_ = State::FirstItem;
    } else if (ch == '-' || is_digit(ch)) {
      number_start_ = pos;
      state_ = ch == '-' ? State::Minus : ch == '0' ? State::Zero : State::Integer;
    } else if (ch == 't') {
      state_ = State::Literal;
      literal_ = "rue";
    } else if (ch == 'f') {
      state_ = State::Literal;
      literal_ = "alse";
    } else if (ch == 'n') {
      state_ = State::Literal;
      literal_ = "ull";
    } else {
      return fail("a value");
    }
    return true;
  }

  // Take the next character of a number if it can be one. A number is an optional minus, then 0 or
  // digits that do not start with 0, then optionally a point and digits, then optionally an exponent.
  bool number(char ch) {
    const State state = state_;
    const bool digit = is_digit(ch);
    if (state == State::Minus) {
      if (!digit) return false;
      state_ = ch == '0' ? State::Zero : State::Integer;
    } else if (state == State::Zero || state == State::Integer || state == State::Fraction) {
      if (digit && state != State::Zero) return true;
      if (ch == '.' && state != State::Fraction) {
        state_ = State::Point;
      } else if (ch == 'e' || ch == 'E') {
        state_ = State::Exponent;
      } else {
        return false;
      }
    } else if (state == State::Point) {
      if (!digit) return false;
      state_ = State::Fraction;
    } else if (state == State::Exponent && (ch == '+' || ch == '-')) {
      state_ = State::ExponentSign;
    } else {  // after the e, after its sign, or among the exponent's digits
      if (!digit) return false;
      state_ = State::ExponentDigits;
    }
    return true;
  }

  void end_key(int pos) {
    state_ = State::Colon;
    if (stack_.size() != 1) return;
    const std::string name = text_.substr(static_cast<std::size_t>(key_start_), static_cast<std::size_t>(pos - key_start_));
    key_row_ = -1;
    for (std::size_t row = 0; row < names_.size(); row++) {
      if (names_[row] == name) key_row_ = static_cast<int>(row);
    }
    if (key_row_ < 0) {  // a field nobody announced
      key_row_ = fields_.add_row(name);
      names_.push_back(name);
      values_.push_back("");
    }
  }

  // A value is complete; `end` is the position just after its last character.
  void end_value(int end) {
    state_ = State::AfterValue;
    if (stack_.size() == 1) {
      values_[static_cast<std::size_t>(field_)] =
          text_.substr(static_cast<std::size_t>(value_start_), static_cast<std::size_t>(end - value_start_));
      fields_.set_text(field_, STATUS, "done");
      fields_.mark(field_, STATUS, "done");
      fields_.set(field_, CHARS, end - value_start_);
      field_ = -1;
    }
  }

  void close(int pos) {
    stack_.pop();
    if (stack_.empty()) {
      state_ = State::End;
    } else {
      end_value(pos + 1);
    }
  }

  bool fail(const std::string& expected) {
    error_ = expected;
    return false;
  }

  TracedSymbolStack& stack_;  // "{" or "[" for every container still open, innermost on top
  TracedGrid& fields_;
  std::vector<std::string> names_;
  std::vector<std::string> values_;
  State state_ = State::Start;
  std::string text_;
  std::string error_;
  bool is_key_ = false;  // the string being read is a key, not a value
  int key_start_ = 0;
  std::string literal_;  // the rest of true, false or null still to come
  int hex_left_ = 0;     // hexadecimal digits of a unicode escape still to come
  int key_row_ = -1;     // the row of the top-level key read last
  int field_ = -1;
  int value_start_ = 0;
  int number_start_ = 0;
};

struct Parsed {
  std::string outcome;  // "complete", "cut off" or "malformed"
  std::vector<std::string> names;
  std::vector<std::string> values;  // "" for a field that is not complete
  int bad;                          // the position of the character that was rejected, -1 if none was
};

// Feed the fragments to a parser and report how it ended.
Parsed parse_stream(const std::vector<std::string>& fragments, const std::vector<std::string>& names, Tracer& t) {
  std::size_t width = 1;
  for (const std::string& fragment : fragments) width = std::max(width, fragment.size());
  std::vector<std::string> columns;
  for (std::size_t c = 0; c < width; c++) columns.push_back(std::to_string(c + 1));
  TracedGrid stream = t.table("stream", {}, columns);
  TracedSymbolStack stack = t.symbol_stack("open containers");
  TracedGrid fields = t.table("fields", names, {"status", "chars"});
  for (int row = 0; row < static_cast<int>(names.size()); row++) fields.set_text(row, STATUS, "-");
  StreamParser parser(stack, fields, names);
  bool warned = false;
  for (std::size_t k = 0; k < fragments.size(); k++) {
    const std::string& fragment = fragments[k];
    const int row = stream.add_row("fragment " + std::to_string(k + 1));
    for (int c = 0; c < static_cast<int>(fragment.size()); c++) {
      stream.set_text(row, c, std::string(1, fragment[static_cast<std::size_t>(c)]));
    }
    for (int c = 0; c < static_cast<int>(fragment.size()); c++) {
      const char ch = fragment[static_cast<std::size_t>(c)];
      if (!parser.feed(ch)) {
        stream.mark(row, c, "rejected");
        const int bad = static_cast<int>(parser.text().size()) - 1;
        if (parser.field() >= 0) {
          fields.set_text(parser.field(), STATUS, "bad");
          fields.mark(parser.field(), STATUS, "rejected");
        }
        t.note("Malformed at character " + std::to_string(bad + 1) + ": \"" + std::string(1, ch) +
               "\" where the parser expected " + parser.error() + ". The call is rejected");
        return {"malformed", parser.names(), parser.values(), bad};
      }
      stream.mark(row, c, "visited");
    }
    int complete = 0;
    for (const std::string& value : parser.values()) {
      if (!value.empty()) complete++;
    }
    t.set("complete fields", complete);
    if (parser.field() >= 0) {
      fields.set(parser.field(), CHARS, static_cast<int>(parser.text().size()) - parser.value_start());
    }
    if (ended_number(parser.state()) && k + 1 < fragments.size() && !warned) {
      warned = true;
      t.note("The fragment ends with the number " + parser.text().substr(static_cast<std::size_t>(parser.number_start())) +
             ", but more digits may follow: a number is complete only when the character after it arrives");
    }
  }
  if (parser.state() == State::End) {
    t.note("The closing } arrived: every field is complete and the call can run");
    return {"complete", parser.names(), parser.values(), -1};
  }
  if (parser.field() >= 0) {
    fields.set_text(parser.field(), STATUS, "cut");
    fields.mark(parser.field(), STATUS, "rejected");
  }
  std::string usable;
  for (std::size_t row = 0; row < parser.names().size(); row++) {
    if (parser.values()[row].empty()) continue;
    if (!usable.empty()) usable += ", ";
    usable += parser.names()[row];
  }
  const std::string cut = parser.field() >= 0 ? "\"" + parser.names()[static_cast<std::size_t>(parser.field())] +
                                                    "\" was cut short and must be discarded"
                                              : "it ends between fields";
  t.note("The stream stopped with " + std::to_string(stack.size()) + (stack.size() == 1 ? " container" : " containers") +
         " open: " + cut + ". Complete: " + (usable.empty() ? "nothing" : usable));
  return {"cut off", parser.names(), parser.values(), -1};
}

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Read");
  t.legend("active", "Arriving");
  t.legend("done", "Complete");
  t.legend("rejected", "Rejected");
  parse_stream(strings(input["fragments"]), strings(input["fields"]), t);
}

ALGOVIZ_TOPIC("agents/streaming-json-parser", run)

}  // namespace
