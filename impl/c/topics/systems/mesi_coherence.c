// MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
// copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
// copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
// wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
// bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
// any moment a line has either one writer or any number of readers.
#include "algoviz/topic.h"

typedef enum { READ, READ_EXCLUSIVE, INVALIDATE, WRITE_BACK } Message;  // bus messages, as counted
static const char *const messages[] = {"read", "read-excl", "invalidate", "write-back"};

static const char *mark_of(char state) {
  switch (state) {
    case 'M': return "path";
    case 'E': return "done";
    case 'S': return "tree";
    default: return "rejected";
  }
}

static const char *line_name(int line) { return av_format("%c", (char)('A' + line)); }

static const char *words_of(const int *data, int words) {
  const char *text = "";
  for (int k = 0; k < words; k++) text = av_format("%s%s%d", text, k > 0 ? "," : "", data[k]);
  return text;
}

// One line of a core's cache: which memory line it holds, in what state, and the words.
typedef struct {
  int line;  // the memory line held, -1 if none
  char state;
  int *data;
} Line;

// The memory, the cores' caches and the bus that joins them.
typedef struct {
  AvTracer *t;
  int cores;
  int slots;
  int words;
  int **memory;
  Line **caches;
  AvGrid *table;
  AvGrid *messages;
  int count[4];
  AvStrs explained;
} Bus;

static void show_memory(Bus *bus, int line) {
  av_grid_set_text(bus->table, bus->cores, line, words_of(bus->memory[line], bus->words));
}

static Bus *new_bus(int cores, int slots, int lines, int words, AvTracer *t) {
  Bus *bus = AV_NEW(Bus, 1);
  bus->t = t;
  bus->cores = cores;
  bus->slots = slots;
  bus->words = words;
  bus->memory = AV_NEW(int *, lines);
  for (int line = 0; line < lines; line++) bus->memory[line] = AV_NEW(int, words);
  bus->caches = AV_NEW(Line *, cores);
  for (int c = 0; c < cores; c++) {
    bus->caches[c] = AV_NEW(Line, slots);
    for (int s = 0; s < slots; s++) bus->caches[c][s] = (Line){-1, 'I', AV_NEW(int, words)};
  }
  const char **rows = AV_NEW(const char *, cores + 1);
  for (int c = 0; c < cores; c++) rows[c] = av_format("core %d", c);
  rows[cores] = "memory";
  const char **columns = AV_NEW(const char *, lines > 0 ? lines : 1);
  for (int line = 0; line < lines; line++) columns[line] = line_name(line);
  bus->table = av_table(t, "caches", rows, cores + 1, columns, lines);
  const char *sent[] = {"sent"};
  bus->messages = av_table(t, "bus messages", messages, 4, sent, 1);
  for (int message = 0; message < 4; message++) av_grid_set(bus->messages, message, 0, 0);
  for (int line = 0; line < lines; line++) show_memory(bus, line);
  return bus;
}

static Line *slot(Bus *bus, int core, int line) { return &bus->caches[core][line % bus->slots]; }

// A note the first time each situation arises.
static void explain(Bus *bus, const char *key, const char *text) {
  if (!av_strs_contains(&bus->explained, key)) {
    av_push(&bus->explained, key);
    av_note(bus->t, text);
  }
}

static void send_message(Bus *bus, Message message) {
  bus->count[message]++;
  av_grid_set(bus->messages, message, 0, bus->count[message]);
}

// Draw a core's copy of a line: its state, and its words if they can be used.
static void show(Bus *bus, int core, const Line *entry) {
  const char *text = entry->state == 'I' ? "I" : av_format("%c %s", entry->state, words_of(entry->data, bus->words));
  av_grid_set_text(bus->table, core, entry->line, text);
  av_grid_mark(bus->table, core, entry->line, mark_of(entry->state));
}

static void set_state(Bus *bus, int core, Line *entry, char state) {
  entry->state = state;
  show(bus, core, entry);
}

// A modified copy goes back to memory, which is up to date again.
static void write_back(Bus *bus, const Line *entry) {
  send_message(bus, WRITE_BACK);
  memcpy(bus->memory[entry->line], entry->data, sizeof(int) * (size_t)bus->words);
  show_memory(bus, entry->line);
}

// The slot of `core`'s cache where `line` goes, emptied if it holds another line.
static Line *make_room(Bus *bus, int core, int line) {
  Line *entry = slot(bus, core, line);
  if (entry->line != line && entry->line >= 0) {
    const char *name = line_name(entry->line);
    if (entry->state == 'M') {
      explain(bus, "evict",
              av_format("Core %d needs the slot that holds line %s, which it has modified: it writes %s back to "
                        "memory before dropping it",
                        core, name, name));
      write_back(bus, entry);
    }
    av_grid_clear(bus->table, core, entry->line);
    av_grid_mark(bus->table, core, entry->line, "idle");
    entry->line = -1;
    entry->state = 'I';
  }
  return entry;
}

// Every other cache sees `core`'s message about `line`: a modified copy is written back; for a read the
// copies become shared, for a read-exclusive or an invalidate they become invalid. Returns whether any
// other cache held a copy.
static bool snoop(Bus *bus, int core, int line, bool exclusive) {
  const char *name = line_name(line);
  bool shared = false;
  for (int other = 0; other < bus->cores; other++) {
    Line *entry = slot(bus, other, line);
    if (other == core || entry->line != line || entry->state == 'I') continue;
    shared = true;
    if (entry->state == 'M') {
      explain(bus, "flush",
              av_format("Core %d holds %s modified, so memory is stale: it writes the line back as it answers core %d",
                        other, name, core));
      write_back(bus, entry);
    }
    if (exclusive) {
      set_state(bus, other, entry, 'I');
    } else if (entry->state != 'S') {
      set_state(bus, other, entry, 'S');
    }
  }
  return shared;
}

static void read_line(Bus *bus, int core, int address, int words) {
  const int line = address / words;
  const char *name = line_name(line);
  Line *entry = slot(bus, core, line);
  if (entry->line == line && entry->state != 'I') {
    av_set(bus->t, "bus", av_str(av_format("nothing: core %d has %s (%c)", core, name, entry->state)));
    return;
  }
  entry = make_room(bus, core, line);
  av_set(bus->t, "bus", av_str(av_format("core %d: read %s", core, name)));
  send_message(bus, READ);
  const bool shared = snoop(bus, core, line, false);
  entry->line = line;
  memcpy(entry->data, bus->memory[line], sizeof(int) * (size_t)bus->words);
  set_state(bus, core, entry, shared ? 'S' : 'E');
  if (!shared) {
    explain(bus, "exclusive",
            av_format("No other cache has %s: core %d gets it Exclusive, and may later write it without asking anyone",
                      name, core));
  } else {
    explain(bus, "shared",
            av_format("Another cache has %s too: both copies are Shared, and either core must ask before writing", name));
  }
}

static void write_line(Bus *bus, int core, int address, int words, int value) {
  const int line = address / words;
  const int word = address % words;
  const char *name = line_name(line);
  Line *entry = slot(bus, core, line);
  if (entry->line == line && (entry->state == 'M' || entry->state == 'E')) {
    if (entry->state == 'E') {
      explain(bus, "silent",
              av_format("Core %d holds %s Exclusive: it writes without a bus message, and the line becomes Modified",
                        core, name));
    }
    av_set(bus->t, "bus", av_str(av_format("nothing: core %d owns %s", core, name)));
  } else if (entry->line == line && entry->state == 'S') {
    av_set(bus->t, "bus", av_str(av_format("core %d: invalidate %s", core, name)));
    send_message(bus, INVALIDATE);
    snoop(bus, core, line, true);
    explain(bus, "invalidate",
            av_format("Core %d has %s Shared: before writing it tells the other caches to drop their copies", core,
                      name));
  } else {
    entry = make_room(bus, core, line);
    av_set(bus->t, "bus", av_str(av_format("core %d: read-exclusive %s", core, name)));
    send_message(bus, READ_EXCLUSIVE);
    snoop(bus, core, line, true);
    entry->line = line;
    memcpy(entry->data, bus->memory[line], sizeof(int) * (size_t)bus->words);
    explain(bus, "rfo",
            av_format("Core %d does not have %s: it reads it for ownership, which invalidates every other copy in the "
                      "same message",
                      core, name));
  }
  entry->data[word] = value;
  set_state(bus, core, entry, 'M');
}

// An operation as it is shown in the program queue, such as "c1 write A0=5".
static const char *describe(const AvJson *op, int words) {
  const int address = (int)av_at_int(op, 2);
  const char *where = av_format("%s%d", line_name(address / words), address % words);
  if (strcmp(av_at_str(op, 1), "read") == 0) return av_format("c%lld read %s", av_at_int(op, 0), where);
  return av_format("c%lld write %s=%lld", av_at_int(op, 0), where, av_at_int(op, 3));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Modified");
  av_legend(t, "done", "Exclusive");
  av_legend(t, "tree", "Shared");
  av_legend(t, "rejected", "Invalid");
  const int words = (int)av_get_int(input, "words");
  Bus *bus = new_bus((int)av_get_int(input, "cores"), (int)av_get_int(input, "slots"), (int)av_get_int(input, "lines"),
                     words, t);
  AvSymbolQueue *program = av_symbol_queue(t, "program");
  const AvJson *ops = av_get(input, "ops");
  for (int k = 0; k < av_len(ops); k++) av_symbol_queue_push(program, describe(av_at(ops, k), words));
  for (int k = 0; k < av_len(ops); k++) {
    const AvJson *op = av_at(ops, k);
    av_symbol_queue_pop(program);
    const int core = (int)av_at_int(op, 0);
    const int address = (int)av_at_int(op, 2);
    if (strcmp(av_at_str(op, 1), "read") == 0) {
      read_line(bus, core, address, words);
    } else {
      write_line(bus, core, address, words, (int)av_at_int(op, 3));
    }
  }
  av_set(t, "bus", av_null());
  const int *count = bus->count;
  const int total = count[0] + count[1] + count[2] + count[3];
  av_notef(t, "Bus messages: %d for %d operations, %d of them write-backs to memory", total, av_len(ops),
           count[WRITE_BACK]);
}

ALGOVIZ_TOPIC("systems/mesi-coherence", run);
