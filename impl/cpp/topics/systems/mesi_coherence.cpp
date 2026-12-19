// MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
// copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
// copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
// wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
// bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
// any moment a line has either one writer or any number of readers.
#include <array>
#include <set>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Message { kRead, kReadExclusive, kInvalidate, kWriteBack };  // bus messages, as counted
const std::vector<std::string> kMessages = {"read", "read-excl", "invalidate", "write-back"};

std::string mark_of(char state) {
  switch (state) {
    case 'M': return "path";
    case 'E': return "done";
    case 'S': return "tree";
    default: return "rejected";
  }
}

std::string line_name(int line) { return std::string(1, static_cast<char>('A' + line)); }

std::string words_of(const std::vector<int>& data) {
  std::string text;
  for (std::size_t k = 0; k < data.size(); k++) {
    if (k > 0) text += ",";
    text += std::to_string(data[k]);
  }
  return text;
}

// One line of a core's cache: which memory line it holds, in what state, and the words.
struct Line {
  int line = -1;  // the memory line held, -1 if none
  char state = 'I';
  std::vector<int> data;
};

// The memory, the cores' caches and the bus that joins them.
class Bus {
 public:
  Bus(int cores, int slots, int lines, int words, Tracer& t)
      : t_(&t), slots_(slots), memory_(static_cast<std::size_t>(lines), std::vector<int>(static_cast<std::size_t>(words), 0)),
        caches_(static_cast<std::size_t>(cores), std::vector<Line>(static_cast<std::size_t>(slots))),
        table_(t.table("caches", row_names(cores), column_names(lines))),
        messages_(t.table("bus messages", kMessages, {"sent"})) {
    for (auto& cache : caches_) {
      for (Line& entry : cache) entry.data.assign(static_cast<std::size_t>(words), 0);
    }
    for (int message = 0; message < static_cast<int>(kMessages.size()); message++) messages_.set(message, 0, 0);
    for (int line = 0; line < lines; line++) show_memory(line);
  }

  const std::array<int, 4>& count() const { return count_; }

  void read(int core, int address, int words) {
    const int line = address / words;
    const std::string name = line_name(line);
    Line* entry = &slot(core, line);
    if (entry->line == line && entry->state != 'I') {
      t_->set("bus", "nothing: core " + std::to_string(core) + " has " + name + " (" + std::string(1, entry->state) + ")");
      return;
    }
    entry = &make_room(core, line);
    t_->set("bus", "core " + std::to_string(core) + ": read " + name);
    send(kRead);
    const bool shared = snoop(core, line, false);
    entry->line = line;
    entry->data = memory_[static_cast<std::size_t>(line)];
    set_state(core, *entry, shared ? 'S' : 'E');
    if (!shared) {
      explain("exclusive", "No other cache has " + name + ": core " + std::to_string(core) +
                               " gets it Exclusive, and may later write it without asking anyone");
    } else {
      explain("shared", "Another cache has " + name + " too: both copies are Shared, and either core must ask before writing");
    }
  }

  void write(int core, int address, int words, int value) {
    const int line = address / words;
    const int word = address % words;
    const std::string name = line_name(line);
    const std::string who = std::to_string(core);
    Line* entry = &slot(core, line);
    if (entry->line == line && (entry->state == 'M' || entry->state == 'E')) {
      if (entry->state == 'E') {
        explain("silent", "Core " + who + " holds " + name +
                              " Exclusive: it writes without a bus message, and the line becomes Modified");
      }
      t_->set("bus", "nothing: core " + who + " owns " + name);
    } else if (entry->line == line && entry->state == 'S') {
      t_->set("bus", "core " + who + ": invalidate " + name);
      send(kInvalidate);
      snoop(core, line, true);
      explain("invalidate", "Core " + who + " has " + name + " Shared: before writing it tells the other caches to drop their copies");
    } else {
      entry = &make_room(core, line);
      t_->set("bus", "core " + who + ": read-exclusive " + name);
      send(kReadExclusive);
      snoop(core, line, true);
      entry->line = line;
      entry->data = memory_[static_cast<std::size_t>(line)];
      explain("rfo", "Core " + who + " does not have " + name +
                         ": it reads it for ownership, which invalidates every other copy in the same message");
    }
    entry->data[static_cast<std::size_t>(word)] = value;
    set_state(core, *entry, 'M');
  }

 private:
  static std::vector<std::string> row_names(int cores) {
    std::vector<std::string> names;
    for (int c = 0; c < cores; c++) names.push_back("core " + std::to_string(c));
    names.push_back("memory");
    return names;
  }

  static std::vector<std::string> column_names(int lines) {
    std::vector<std::string> names;
    for (int line = 0; line < lines; line++) names.push_back(line_name(line));
    return names;
  }

  Line& slot(int core, int line) {
    return caches_[static_cast<std::size_t>(core)][static_cast<std::size_t>(line % slots_)];
  }

  // A note the first time each situation arises.
  void explain(const std::string& key, const std::string& text) {
    if (explained_.insert(key).second) t_->note(text);
  }

  void send(Message message) {
    count_[message]++;
    messages_.set(message, 0, count_[message]);
  }

  void show_memory(int line) {
    table_.set_text(static_cast<int>(caches_.size()), line, words_of(memory_[static_cast<std::size_t>(line)]));
  }

  // Draw a core's copy of a line: its state, and its words if they can be used.
  void show(int core, const Line& entry) {
    const std::string text = entry.state == 'I' ? "I" : std::string(1, entry.state) + " " + words_of(entry.data);
    table_.set_text(core, entry.line, text);
    table_.mark(core, entry.line, mark_of(entry.state));
  }

  void set_state(int core, Line& entry, char state) {
    entry.state = state;
    show(core, entry);
  }

  // A modified copy goes back to memory, which is up to date again.
  void write_back(const Line& entry) {
    send(kWriteBack);
    memory_[static_cast<std::size_t>(entry.line)] = entry.data;
    show_memory(entry.line);
  }

  // The slot of `core`'s cache where `line` goes, emptied if it holds another line.
  Line& make_room(int core, int line) {
    Line& entry = slot(core, line);
    if (entry.line != line && entry.line >= 0) {
      const std::string name = line_name(entry.line);
      if (entry.state == 'M') {
        explain("evict", "Core " + std::to_string(core) + " needs the slot that holds line " + name +
                             ", which it has modified: it writes " + name + " back to memory before dropping it");
        write_back(entry);
      }
      table_.clear(core, entry.line);
      table_.mark(core, entry.line, "idle");
      entry.line = -1;
      entry.state = 'I';
    }
    return entry;
  }

  // Every other cache sees `core`'s message about `line`: a modified copy is written back; for a read the
  // copies become shared, for a read-exclusive or an invalidate they become invalid. Returns whether any
  // other cache held a copy.
  bool snoop(int core, int line, bool exclusive) {
    const std::string name = line_name(line);
    bool shared = false;
    for (int other = 0; other < static_cast<int>(caches_.size()); other++) {
      Line& entry = slot(other, line);
      if (other == core || entry.line != line || entry.state == 'I') continue;
      shared = true;
      if (entry.state == 'M') {
        explain("flush", "Core " + std::to_string(other) + " holds " + name +
                             " modified, so memory is stale: it writes the line back as it answers core " + std::to_string(core));
        write_back(entry);
      }
      if (exclusive) {
        set_state(other, entry, 'I');
      } else if (entry.state != 'S') {
        set_state(other, entry, 'S');
      }
    }
    return shared;
  }

  Tracer* t_;
  int slots_;
  std::vector<std::vector<int>> memory_;
  std::vector<std::vector<Line>> caches_;
  TracedGrid table_;
  TracedGrid messages_;
  std::array<int, 4> count_ = {0, 0, 0, 0};
  std::set<std::string> explained_;
};

// An operation as it is shown in the program queue, such as "c1 write A0=5".
std::string describe(const Json& op, int words) {
  const int address = static_cast<int>(op[2].as_int());
  const std::string where = line_name(address / words) + std::to_string(address % words);
  const std::string core = "c" + std::to_string(op[0].as_int());
  if (op[1].as_string() == "read") return core + " read " + where;
  return core + " write " + where + "=" + std::to_string(op[3].as_int());
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Modified");
  t.legend("done", "Exclusive");
  t.legend("tree", "Shared");
  t.legend("rejected", "Invalid");
  const int words = static_cast<int>(input["words"].as_int());
  Bus bus(static_cast<int>(input["cores"].as_int()), static_cast<int>(input["slots"].as_int()),
          static_cast<int>(input["lines"].as_int()), words, t);
  TracedSymbolQueue program = t.symbol_queue("program");
  const Json::Array& ops = input["ops"].as_array();
  for (const Json& op : ops) program.push(describe(op, words));
  for (const Json& op : ops) {
    program.pop();
    const int core = static_cast<int>(op[0].as_int());
    const int address = static_cast<int>(op[2].as_int());
    if (op[1].as_string() == "read") {
      bus.read(core, address, words);
    } else {
      bus.write(core, address, words, static_cast<int>(op[3].as_int()));
    }
  }
  t.set("bus", Json());
  const std::array<int, 4>& count = bus.count();
  const int total = count[0] + count[1] + count[2] + count[3];
  t.note("Bus messages: " + std::to_string(total) + " for " + std::to_string(ops.size()) + " operations, " +
         std::to_string(count[kWriteBack]) + " of them write-backs to memory");
}

ALGOVIZ_TOPIC("systems/mesi-coherence", run)

}  // namespace
