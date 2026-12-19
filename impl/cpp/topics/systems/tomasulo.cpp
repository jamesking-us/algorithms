// Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
// starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
// operand records which station will produce it (a tag) instead of a register name, and the register
// status table says which station will write each register: this renaming removes the false
// write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
// Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
// for that tag.
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum InstructionColumn { kIssue, kExecute, kWrite };  // columns of the instructions table
enum StationColumn { kOp, kVj, kVk, kQj, kQk, kLeft };  // columns of the stations table
enum RegisterRow { kValue, kWaiting };  // rows of the registers table
constexpr int kRegisters = 8;

// Cycles of execution.
int latency(const std::string& op) {
  if (op == "ADD" || op == "SUB") return 2;
  return op == "MUL" ? 4 : 8;
}

int compute(const std::string& op, int a, int b) {
  if (op == "ADD") return a + b;
  if (op == "SUB") return a - b;
  if (op == "MUL") return a * b;
  if (b == 0) return 0;  // this toy machine defines x / 0 as 0
  return a / b;          // division truncates toward zero
}

struct Instruction {
  std::string op;
  int dest, left, right;  // register numbers
};

// A reservation station: the instruction it holds, and for each operand a value or the tag of the station
// that will produce it.
struct Station {
  std::string name;
  bool adds;  // ADD and SUB go to add stations, MUL and DIV to multiply stations
  bool busy = false;
  int instruction = -1;
  std::string op;
  int source_j = 0, source_k = 0;  // the registers it reads, to explain renaming
  int vj = 0, vk = 0;
  std::string qj, qk;  // empty when the value is present
  int ready_at = 0;    // the cycle its last operand arrived; it may start the cycle after
  int started = 0;     // 0 until execution starts
  int left = 0;
  int finished = 0;  // the cycle execution finished, 0 until then
  int result = 0;

  Station(std::string station, bool add) : name(std::move(station)), adds(add) {}
};

class Machine {
 public:
  Machine(std::vector<Instruction> program, const std::vector<int>& values, int adders, int multipliers, Tracer& t)
      : t_(&t), program_(std::move(program)), instructions_(t.table("instructions", labels(), {"issue", "execute", "write"})),
        stations_(make_stations(adders, multipliers)),
        table_(t.table("stations", station_names(), {"op", "Vj", "Vk", "Qj", "Qk", "left"})),
        registers_(t.table("registers", {"value", "waiting for"}, register_names())),
        value_(values), status_(kRegisters) {
    for (int r = 0; r < kRegisters; r++) registers_.set(kValue, r, values[static_cast<std::size_t>(r)]);
  }

  const std::vector<int>& value() const { return value_; }

  // Cycle until every instruction has written its result. Returns the number of cycles.
  int run() {
    int cycle = 0;
    while (written_ < static_cast<int>(program_.size())) {
      cycle++;
      t_->set("cycle", cycle);
      write_result(cycle);
      execute(cycle);
      issue(cycle);
    }
    return cycle;
  }

 private:
  std::vector<std::string> labels() const {
    std::vector<std::string> names;
    for (std::size_t i = 0; i < program_.size(); i++) {
      const Instruction& in = program_[i];
      names.push_back(std::to_string(i + 1) + " " + in.op + " F" + std::to_string(in.dest) + ",F" + std::to_string(in.left) +
                      ",F" + std::to_string(in.right));
    }
    return names;
  }

  static std::vector<Station> make_stations(int adders, int multipliers) {
    std::vector<Station> stations;
    for (int k = 0; k < adders; k++) stations.emplace_back("Add" + std::to_string(k + 1), true);
    for (int k = 0; k < multipliers; k++) stations.emplace_back("Mult" + std::to_string(k + 1), false);
    return stations;
  }

  std::vector<std::string> station_names() const {
    std::vector<std::string> names;
    for (const Station& s : stations_) names.push_back(s.name);
    return names;
  }

  static std::vector<std::string> register_names() {
    std::vector<std::string> names;
    for (int r = 0; r < kRegisters; r++) names.push_back("F" + std::to_string(r));
    return names;
  }

  void explain(const std::string& key, const std::string& text) {
    if (explained_.insert(key).second) t_->note(text);
  }

  // The oldest finished instruction broadcasts its result on the common data bus.
  void write_result(int cycle) {
    int best = -1;
    for (int k = 0; k < static_cast<int>(stations_.size()); k++) {
      const Station& s = stations_[static_cast<std::size_t>(k)];
      if (s.busy && s.finished > 0 && s.finished < cycle &&
          (best < 0 || s.instruction < stations_[static_cast<std::size_t>(best)].instruction)) {
        best = k;
      }
    }
    if (best < 0) {
      if (broadcasting_) {
        broadcasting_ = false;
        t_->set("common data bus", Json());
      }
      return;
    }
    Station& done = stations_[static_cast<std::size_t>(best)];
    instructions_.set(done.instruction, kWrite, cycle);
    instructions_.mark(done.instruction, kWrite, "done");
    broadcasting_ = true;
    t_->set("common data bus", done.name + " = " + std::to_string(done.result));
    for (int k = 0; k < static_cast<int>(stations_.size()); k++) {
      Station& s = stations_[static_cast<std::size_t>(k)];
      if (s.busy && s.qj == done.name) {
        s.vj = done.result;
        s.qj.clear();
        s.ready_at = cycle;
        table_.clear(k, kQj);
        table_.set(k, kVj, done.result);
      }
      if (s.busy && s.qk == done.name) {
        s.vk = done.result;
        s.qk.clear();
        s.ready_at = cycle;
        table_.clear(k, kQk);
        table_.set(k, kVk, done.result);
      }
    }
    const int target = program_[static_cast<std::size_t>(done.instruction)].dest;
    const auto r = static_cast<std::size_t>(target);
    if (status_[r] == done.name) {
      status_[r].clear();
      value_[r] = done.result;
      registers_.set(kValue, target, done.result);
      registers_.clear(kWaiting, target);
    } else {
      const std::string f = "F" + std::to_string(target);
      explain("waw", "A later instruction has taken over " + f + " since " + done.name + " issued, so this result goes only "
                     "to the stations waiting for " + done.name + ", never into " + f + ": the write-after-write hazard is gone");
    }
    for (int column = 0; column < 6; column++) table_.clear(best, column);
    table_.mark(best, kOp, "idle");
    done.busy = false;
    written_++;
  }

  // Every station whose operands are all present counts down its latency.
  void execute(int cycle) {
    for (int k = 0; k < static_cast<int>(stations_.size()); k++) {
      Station& s = stations_[static_cast<std::size_t>(k)];
      if (!s.busy || s.finished > 0 || !s.qj.empty() || !s.qk.empty() || s.ready_at >= cycle) continue;
      if (s.started == 0) {
        s.started = cycle;
        s.left = latency(s.op);
        instructions_.set_text(s.instruction, kExecute, std::to_string(cycle) + "-");
        instructions_.mark(s.instruction, kExecute, "active");
        table_.mark(k, kOp, "active");
      }
      s.left--;
      table_.set(k, kLeft, s.left);
      if (s.left == 0) {
        s.finished = cycle;
        s.result = compute(s.op, s.vj, s.vk);
        instructions_.set_text(s.instruction, kExecute, std::to_string(s.started) + "-" + std::to_string(cycle));
        instructions_.mark(s.instruction, kExecute, "idle");
        table_.mark(k, kOp, "target");
      }
    }
  }

  // The next instruction in program order goes to a free station of its kind, if there is one.
  void issue(int cycle) {
    if (issued_ == static_cast<int>(program_.size())) return;
    const Instruction& in = program_[static_cast<std::size_t>(issued_)];
    const bool adds = in.op == "ADD" || in.op == "SUB";
    int free = -1;
    for (int k = 0; k < static_cast<int>(stations_.size()); k++) {
      const Station& s = stations_[static_cast<std::size_t>(k)];
      if (s.adds == adds && !s.busy) {
        free = k;
        break;
      }
    }
    const std::string number = std::to_string(issued_ + 1);
    if (free < 0) {
      explain("stall", std::string("No ") + (adds ? "add" : "multiply") + " station is free: instruction " + number +
                           " cannot issue, and the ones behind it wait too, since issue is in order");
      return;
    }
    const int d = in.dest;
    const std::string f = "F" + std::to_string(d);
    for (const Station& other : stations_) {  // does a waiting instruction still need the old value of dest?
      if (other.busy && other.started == 0 && (other.source_j == d || other.source_k == d)) {
        const std::string& tag = other.source_j == d ? other.qj : other.qk;
        const std::string held = tag.empty() ? "the value of " + f : "the tag " + tag;
        explain("war", other.name + " has not started and reads " + f + ", which instruction " + number +
                           " is about to overwrite. It already holds " + held +
                           ", so the overwrite may go ahead: the write-after-read hazard is gone");
      }
    }
    Station& s = stations_[static_cast<std::size_t>(free)];
    s.busy = true;
    s.instruction = issued_;
    s.op = in.op;
    s.source_j = in.left;
    s.source_k = in.right;
    s.started = 0;
    s.finished = 0;
    s.ready_at = cycle;
    instructions_.set(issued_, kIssue, cycle);
    table_.set_text(free, kOp, number + " " + in.op);
    table_.mark(free, kOp, "frontier");
    if (!status_[static_cast<std::size_t>(in.left)].empty()) {
      s.qj = status_[static_cast<std::size_t>(in.left)];
      table_.set_text(free, kQj, s.qj);
    } else {
      s.qj.clear();
      s.vj = registers_.get(kValue, in.left);
      table_.set(free, kVj, s.vj);
    }
    if (!status_[static_cast<std::size_t>(in.right)].empty()) {
      s.qk = status_[static_cast<std::size_t>(in.right)];
      table_.set_text(free, kQk, s.qk);
    } else {
      s.qk.clear();
      s.vk = registers_.get(kValue, in.right);
      table_.set(free, kVk, s.vk);
    }
    status_[static_cast<std::size_t>(d)] = s.name;
    registers_.set_text(kWaiting, d, s.name);
    issued_++;
  }

  Tracer* t_;
  std::vector<Instruction> program_;
  TracedGrid instructions_;
  std::vector<Station> stations_;
  TracedGrid table_;
  TracedGrid registers_;
  std::vector<int> value_;
  std::vector<std::string> status_;  // the tag of the station that will write each register
  int issued_ = 0;
  int written_ = 0;
  std::set<std::string> explained_;
  bool broadcasting_ = false;  // the common data bus variable is showing a result
};

int register_number(const Json& name) { return std::atoi(name.as_string().c_str() + 1); }

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Waiting for an operand");
  t.legend("active", "Executing");
  t.legend("target", "Result waiting for the bus");
  t.legend("done", "Result written");
  std::vector<Instruction> program;
  int serial = 0;
  for (const Json& op : input["program"].as_array()) {
    program.push_back({op[0].as_string(), register_number(op[1]), register_number(op[2]), register_number(op[3])});
    serial += latency(op[0].as_string()) + 2;
  }
  const int count = static_cast<int>(program.size());
  Machine machine(std::move(program), input["registers"].as_int_vector(), static_cast<int>(input["adders"].as_int()),
                  static_cast<int>(input["multipliers"].as_int()), t);
  const int cycles = machine.run();
  t.note(std::to_string(count) + " instructions in " + std::to_string(cycles) + " cycles; one at a time, issue, execute and "
         "write would take " + std::to_string(serial));
}

ALGOVIZ_TOPIC("systems/tomasulo", run)

}  // namespace
