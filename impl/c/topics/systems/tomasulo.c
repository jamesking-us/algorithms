// Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
// starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
// operand records which station will produce it (a tag) instead of a register name, and the register
// status table says which station will write each register: this renaming removes the false
// write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
// Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
// for that tag.
#include "algoviz/topic.h"

enum { ISSUE, EXECUTE, WRITE };  // columns of the instructions table
enum { OP, VJ, VK, QJ, QK, LEFT };  // columns of the stations table
enum { VALUE, WAITING };  // rows of the registers table
enum { REGISTERS = 8 };

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// Cycles of execution.
static int latency(const char *op) {
  if (is(op, "ADD") || is(op, "SUB")) return 2;
  return is(op, "MUL") ? 4 : 8;
}

static int compute(const char *op, int a, int b) {
  if (is(op, "ADD")) return a + b;
  if (is(op, "SUB")) return a - b;
  if (is(op, "MUL")) return (int)((long long)a * b);
  if (b == 0) return 0;  // this toy machine defines x / 0 as 0
  return a / b;          // division truncates toward zero
}

typedef struct {
  const char *op;
  int dest, left, right;  // register numbers
} Instruction;

// A reservation station: the instruction it holds, and for each operand a value or the tag of the station
// that will produce it.
typedef struct {
  const char *name;
  bool adds;  // ADD and SUB go to add stations, MUL and DIV to multiply stations
  bool busy;
  int instruction;
  const char *op;
  int source_j, source_k;  // the registers it reads, to explain renaming
  int vj, vk;
  const char *qj, *qk;  // empty when the value is present
  int ready_at;         // the cycle its last operand arrived; it may start the cycle after
  int started;          // 0 until execution starts
  int left;
  int finished;  // the cycle execution finished, 0 until then
  int result;
} Station;

typedef struct {
  AvTracer *t;
  const Instruction *program;
  int n;
  AvGrid *instructions;
  Station *stations;
  int nstations;
  AvGrid *table;
  AvGrid *registers;
  int value[REGISTERS];
  const char *status[REGISTERS];  // the tag of the station that will write each register
  int issued;
  int written;
  AvStrs explained;
  bool broadcasting;  // the common data bus variable is showing a result
} Machine;

static Machine *new_machine(const Instruction *program, int n, const int *values, int adders, int multipliers,
                            AvTracer *t) {
  Machine *m = AV_NEW(Machine, 1);
  m->t = t;
  m->program = program;
  m->n = n;
  const char **labels = AV_NEW(const char *, n > 0 ? n : 1);
  for (int i = 0; i < n; i++) {
    const Instruction *in = &program[i];
    labels[i] = av_format("%d %s F%d,F%d,F%d", i + 1, in->op, in->dest, in->left, in->right);
  }
  const char *instruction_columns[] = {"issue", "execute", "write"};
  m->instructions = av_table(t, "instructions", labels, n, instruction_columns, 3);
  m->nstations = adders + multipliers;
  m->stations = AV_NEW(Station, m->nstations > 0 ? m->nstations : 1);
  for (int k = 0; k < adders; k++) m->stations[k] = (Station){.name = av_format("Add%d", k + 1), .adds = true};
  for (int k = 0; k < multipliers; k++) {
    m->stations[adders + k] = (Station){.name = av_format("Mult%d", k + 1), .adds = false};
  }
  const char **station_names = AV_NEW(const char *, m->nstations > 0 ? m->nstations : 1);
  for (int k = 0; k < m->nstations; k++) {
    Station *s = &m->stations[k];
    s->instruction = -1;
    s->op = "";
    s->qj = "";
    s->qk = "";
    station_names[k] = s->name;
  }
  const char *station_columns[] = {"op", "Vj", "Vk", "Qj", "Qk", "left"};
  m->table = av_table(t, "stations", station_names, m->nstations, station_columns, 6);
  const char *register_rows[] = {"value", "waiting for"};
  const char *register_names[REGISTERS];
  for (int r = 0; r < REGISTERS; r++) register_names[r] = av_format("F%d", r);
  m->registers = av_table(t, "registers", register_rows, 2, register_names, REGISTERS);
  for (int r = 0; r < REGISTERS; r++) {
    m->value[r] = values[r];
    m->status[r] = "";
  }
  for (int r = 0; r < REGISTERS; r++) av_grid_set(m->registers, VALUE, r, values[r]);
  return m;
}

static void explain(Machine *m, const char *key, const char *text) {
  if (!av_strs_contains(&m->explained, key)) {
    av_push(&m->explained, key);
    av_note(m->t, text);
  }
}

// The oldest finished instruction broadcasts its result on the common data bus.
static void write_result(Machine *m, int cycle) {
  int best = -1;
  for (int k = 0; k < m->nstations; k++) {
    const Station *s = &m->stations[k];
    if (s->busy && s->finished > 0 && s->finished < cycle &&
        (best < 0 || s->instruction < m->stations[best].instruction)) {
      best = k;
    }
  }
  if (best < 0) {
    if (m->broadcasting) {
      m->broadcasting = false;
      av_set(m->t, "common data bus", av_null());
    }
    return;
  }
  Station *done = &m->stations[best];
  av_grid_set(m->instructions, done->instruction, WRITE, cycle);
  av_grid_mark(m->instructions, done->instruction, WRITE, "done");
  m->broadcasting = true;
  av_set(m->t, "common data bus", av_str(av_format("%s = %d", done->name, done->result)));
  for (int k = 0; k < m->nstations; k++) {
    Station *s = &m->stations[k];
    if (s->busy && is(s->qj, done->name)) {
      s->vj = done->result;
      s->qj = "";
      s->ready_at = cycle;
      av_grid_clear(m->table, k, QJ);
      av_grid_set(m->table, k, VJ, done->result);
    }
    if (s->busy && is(s->qk, done->name)) {
      s->vk = done->result;
      s->qk = "";
      s->ready_at = cycle;
      av_grid_clear(m->table, k, QK);
      av_grid_set(m->table, k, VK, done->result);
    }
  }
  const int target = m->program[done->instruction].dest;
  if (is(m->status[target], done->name)) {
    m->status[target] = "";
    m->value[target] = done->result;
    av_grid_set(m->registers, VALUE, target, done->result);
    av_grid_clear(m->registers, WAITING, target);
  } else {
    explain(m, "waw",
            av_format("A later instruction has taken over F%d since %s issued, so this result goes only to the "
                      "stations waiting for %s, never into F%d: the write-after-write hazard is gone",
                      target, done->name, done->name, target));
  }
  for (int column = 0; column < 6; column++) av_grid_clear(m->table, best, column);
  av_grid_mark(m->table, best, OP, "idle");
  done->busy = false;
  m->written++;
}

// Every station whose operands are all present counts down its latency.
static void execute(Machine *m, int cycle) {
  for (int k = 0; k < m->nstations; k++) {
    Station *s = &m->stations[k];
    if (!s->busy || s->finished > 0 || s->qj[0] != '\0' || s->qk[0] != '\0' || s->ready_at >= cycle) continue;
    if (s->started == 0) {
      s->started = cycle;
      s->left = latency(s->op);
      av_grid_set_text(m->instructions, s->instruction, EXECUTE, av_format("%d-", cycle));
      av_grid_mark(m->instructions, s->instruction, EXECUTE, "active");
      av_grid_mark(m->table, k, OP, "active");
    }
    s->left--;
    av_grid_set(m->table, k, LEFT, s->left);
    if (s->left == 0) {
      s->finished = cycle;
      s->result = compute(s->op, s->vj, s->vk);
      av_grid_set_text(m->instructions, s->instruction, EXECUTE, av_format("%d-%d", s->started, cycle));
      av_grid_mark(m->instructions, s->instruction, EXECUTE, "idle");
      av_grid_mark(m->table, k, OP, "target");
    }
  }
}

// The next instruction in program order goes to a free station of its kind, if there is one.
static void issue(Machine *m, int cycle) {
  if (m->issued == m->n) return;
  const Instruction *in = &m->program[m->issued];
  const bool adds = is(in->op, "ADD") || is(in->op, "SUB");
  int free_station = -1;
  for (int k = 0; k < m->nstations; k++) {
    const Station *s = &m->stations[k];
    if (s->adds == adds && !s->busy) {
      free_station = k;
      break;
    }
  }
  const int number = m->issued + 1;
  if (free_station < 0) {
    explain(m, "stall",
            av_format("No %s station is free: instruction %d cannot issue, and the ones behind it wait too, since issue "
                      "is in order",
                      adds ? "add" : "multiply", number));
    return;
  }
  const int d = in->dest;
  for (int k = 0; k < m->nstations; k++) {  // does a waiting instruction still need the old value of dest?
    const Station *other = &m->stations[k];
    if (other->busy && other->started == 0 && (other->source_j == d || other->source_k == d)) {
      const char *tag = other->source_j == d ? other->qj : other->qk;
      const char *held = tag[0] == '\0' ? av_format("the value of F%d", d) : av_format("the tag %s", tag);
      explain(m, "war",
              av_format("%s has not started and reads F%d, which instruction %d is about to overwrite. It already holds "
                        "%s, so the overwrite may go ahead: the write-after-read hazard is gone",
                        other->name, d, number, held));
    }
  }
  Station *s = &m->stations[free_station];
  s->busy = true;
  s->instruction = m->issued;
  s->op = in->op;
  s->source_j = in->left;
  s->source_k = in->right;
  s->started = 0;
  s->finished = 0;
  s->ready_at = cycle;
  av_grid_set(m->instructions, m->issued, ISSUE, cycle);
  av_grid_set_text(m->table, free_station, OP, av_format("%d %s", number, in->op));
  av_grid_mark(m->table, free_station, OP, "frontier");
  if (m->status[in->left][0] != '\0') {
    s->qj = m->status[in->left];
    av_grid_set_text(m->table, free_station, QJ, s->qj);
  } else {
    s->qj = "";
    s->vj = av_grid_get(m->registers, VALUE, in->left);
    av_grid_set(m->table, free_station, VJ, s->vj);
  }
  if (m->status[in->right][0] != '\0') {
    s->qk = m->status[in->right];
    av_grid_set_text(m->table, free_station, QK, s->qk);
  } else {
    s->qk = "";
    s->vk = av_grid_get(m->registers, VALUE, in->right);
    av_grid_set(m->table, free_station, VK, s->vk);
  }
  m->status[d] = s->name;
  av_grid_set_text(m->registers, WAITING, d, s->name);
  m->issued++;
}

// Cycle until every instruction has written its result. Returns the number of cycles.
static int run_machine(Machine *m) {
  int cycle = 0;
  while (m->written < m->n) {
    cycle++;
    av_set(m->t, "cycle", av_int(cycle));
    write_result(m, cycle);
    execute(m, cycle);
    issue(m, cycle);
  }
  return cycle;
}

static int register_number(const AvJson *name) { return atoi(av_as_str(name) + 1); }

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Waiting for an operand");
  av_legend(t, "active", "Executing");
  av_legend(t, "target", "Result waiting for the bus");
  av_legend(t, "done", "Result written");
  const AvJson *ops = av_get(input, "program");
  const int count = av_len(ops);
  Instruction *program = AV_NEW(Instruction, count > 0 ? count : 1);
  int serial = 0;
  for (int k = 0; k < count; k++) {
    const AvJson *op = av_at(ops, k);
    program[k] = (Instruction){av_at_str(op, 0), register_number(av_at(op, 1)), register_number(av_at(op, 2)),
                               register_number(av_at(op, 3))};
    serial += latency(av_at_str(op, 0)) + 2;
  }
  Machine *machine = new_machine(program, count, av_as_ints(av_get(input, "registers")), (int)av_get_int(input, "adders"),
                                 (int)av_get_int(input, "multipliers"), t);
  const int cycles = run_machine(machine);
  av_notef(t, "%d instructions in %d cycles; one at a time, issue, execute and write would take %d", count, cycles,
           serial);
}

ALGOVIZ_TOPIC("systems/tomasulo", run);
