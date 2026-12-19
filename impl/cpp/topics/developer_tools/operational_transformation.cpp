// Operational transformation: two clients edit copies of one text at the same time and a server
// puts their operations in one order. An operation says where it acts: insert a character at a position,
// or delete the character at a position. A position is only right for the text the operation was made on,
// so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
// against it: shifted right past an insertion before it, left past a deletion before it. Both sides
// transform, and all copies end with the same text.
#include <algorithm>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int SERVER = 0;  // the columns of the table: where an operation acts at the server,
const int OTHER = 1;  // and at the other client

struct Op {
  std::string kind;  // "insert", "delete", or "nothing" once there is nothing left to do
  int position;
  std::string letter;
  int site;  // the client that made it: 0 for A, 1 for B

  Op at(int place) const { return {kind, place, letter, site}; }

  std::string describe() const {
    if (kind == "insert") return "insert " + letter + " at " + std::to_string(position);
    return "delete at " + std::to_string(position);
  }
};

// Both operations were made on the same text. Return `op` as it has to be applied to a copy on which
// `against` has already been applied.
Op transform(const Op& op, const Op& against) {
  if (op.kind == "nothing" || against.kind == "nothing") return op;
  if (against.kind == "insert") {
    if (op.position < against.position) return op;
    if (op.kind == "insert" && op.position == against.position && op.site < against.site) {
      return op;  // two insertions at one place: the lower client goes first, on every copy
    }
    return op.at(op.position + 1);
  }
  if (op.position < against.position || (op.kind == "insert" && op.position == against.position)) return op;
  if (op.position > against.position) return op.at(op.position - 1);
  return {"nothing", op.position, "", op.site};  // both deleted the same character
}

// Carry out an operation on a copy of the text. A position past the end, which only an untransformed
// operation can have, is treated as the end.
void apply(TracedText& copy, const Op& op, const std::string& state) {
  if (op.kind == "insert") {
    const int position = std::min(op.position, copy.size());
    copy.insert(position, op.letter);
    copy.mark(position, state);
  } else if (op.kind == "delete" && op.position < copy.size()) {
    copy.remove(op.position);
  }
}

// Write into the table where an operation acted on another copy.
void show(TracedGrid& table, int row, int column, const Op& made, const Op& applied) {
  if (applied.kind == "nothing") {
    table.set_text(row, column, "none");
    table.mark(row, column, "frontier");
    return;
  }
  table.set(row, column, applied.position);
  if (applied.position != made.position) table.mark(row, column, "frontier");
}

// One round: A and B each make an operation on the same text without knowing of the other's. The server
// takes A's first.
void edit_together(const Op& a, const Op& b, TracedText& client_a, TracedText& server, TracedText& client_b,
                   TracedGrid& table, bool transforming, Tracer& t) {
  t.set("phase", "both clients edit");
  const int row_a = table.add_row("A: " + a.describe());
  apply(client_a, a, "done");
  const int row_b = table.add_row("B: " + b.describe());
  apply(client_b, b, "done");

  t.set("phase", "the server orders them");
  apply(server, a, "path");
  show(table, row_a, SERVER, a, a);
  const Op b_after_a = transforming ? transform(b, a) : b;  // B did not know of a when it made b
  apply(server, b_after_a, "path");
  show(table, row_b, SERVER, b, b_after_a);

  t.set("phase", "the clients catch up");
  apply(client_a, b_after_a, "path");  // A is where the server was when it applied b
  show(table, row_b, OTHER, b, b_after_a);
  const Op a_after_b = transforming ? transform(a, b) : a;  // B has applied its own b already
  apply(client_b, a_after_b, "path");
  show(table, row_a, OTHER, a, a_after_b);
}

Op read(const Json& step, int site) {
  const std::string kind = step["do"].as_string();
  return {kind, static_cast<int>(step["at"].as_int()), kind == "insert" ? step["char"].as_string() : "", site};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Typed on this copy");
  t.legend("path", "Arrived from elsewhere");
  t.legend("frontier", "Changed by transformation");
  TracedText client_a = t.text("client A", input["text"].as_string());
  TracedText server = t.text("server", input["text"].as_string());
  TracedText client_b = t.text("client B", input["text"].as_string());
  TracedGrid table = t.table("where each operation acts", {}, {"at the server", "at the other client"});
  const bool transforming = input["transform"].as_bool();
  for (const Json& step : input["rounds"].as_array()) {
    edit_together(read(step["A"], 0), read(step["B"], 1), client_a, server, client_b, table, transforming, t);
    if (client_a.str() != client_b.str()) break;
  }
  const std::string a = client_a.str();
  const std::string b = client_b.str();
  if (a != b || a != server.str()) {
    t.note("The copies have diverged: A reads " + a + ", the server reads " + server.str() + " and B reads " + b +
           ". A position made on one text was used on another");
  } else if (transforming) {
    t.note("All three copies read " + a + ". On each copy, an operation that arrived from elsewhere was first " +
           "adjusted for what that copy had already taken");
  } else {
    t.note("All three copies read " + a + ", with nothing transformed: this time the operations happened to give " +
           "the same text in either order");
  }
}

ALGOVIZ_TOPIC("developer-tools/operational-transformation", run)

}  // namespace
