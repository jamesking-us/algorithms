// Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
// by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
// should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
// the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
// then move the tail), so any thread that finds the tail lagging moves it forward itself.
//
// The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
// cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.
//
// The threads are interleaved one shared-memory step at a time by a scripted schedule.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kOp = 0;  // the first column of the threads table: what the thread is doing
enum QueueStep { kHead = 1, kTail, kNext, kCasNext, kCasTail, kCasHead };  // the queue's steps, and their columns
const std::vector<std::string> kQueueColumns = {"op", "head", "tail", "next", "CAS next", "CAS tail", "CAS head"};
enum StackStep { kTop = 1, kAfter, kCasTop, kVersion };  // the stack's steps, and their columns
const std::vector<std::string> kStackColumns = {"op", "top", "next", "CAS top", "version"};
constexpr int kMaxSteps = 400;  // the scheduler stops here whatever happens

struct Op {
  std::string kind;
  int value = 0;
};

// One thread: its list of operations, where it is in the current one, and its local variables.
struct Thread {
  std::vector<Op> ops;
  int at = 0;                   // the operation it is on
  int pc = -1;                  // the column of its next step; -1 between operations
  TracedNode* node = nullptr;   // the node it is adding
  TracedNode* first = nullptr;  // its snapshot of head (queue) or top (stack)
  TracedNode* tail = nullptr;
  TracedNode* next = nullptr;
  int version = 0;
  bool linked = false;     // an enqueue has linked its node and only has the tail left to move
  bool stale = false;      // a compare-and-swap failed: the snapshot is to be thrown away and read again
  int failed_at = -1;      // the column of that compare-and-swap
  std::vector<int> shown;  // the columns of its row that hold a snapshot or a result

  bool finished() const { return at == static_cast<int>(ops.size()); }
};

std::vector<Thread> read_threads(const Json& threads) {
  std::vector<Thread> result;
  for (const Json& ops : threads.as_array()) {
    Thread thread;
    for (const Json& op : ops.as_array()) {
      Op parsed;
      parsed.kind = op[0].as_string();
      if (op.size() > 1) parsed.value = static_cast<int>(op[1].as_int());
      thread.ops.push_back(parsed);
    }
    result.push_back(thread);
  }
  return result;
}

std::vector<std::string> thread_names(std::size_t count) {
  std::vector<std::string> names;
  for (std::size_t i = 0; i < count; i++) names.push_back("T" + std::to_string(i));
  return names;
}

std::string joined(const std::vector<int>& values) {
  std::string text;
  for (std::size_t k = 0; k < values.size(); k++) {
    if (k > 0) text += " ";
    text += std::to_string(values[k]);
  }
  return text;
}

// What the queue and the stack share: the threads, their table, and the scheduler.
class Machine {
 public:
  Machine(const std::vector<std::string>& columns, const Json& threads, Tracer& t)
      : t_(&t), threads_(read_threads(threads)), table_(t.table("threads", thread_names(threads_.size()), columns)) {}
  virtual ~Machine() = default;

  // Run the scripted steps, then let the threads take turns until every operation is done.
  void simulate(const std::string& schedule) {
    int steps = 0;
    int turn = 0;
    const int count = static_cast<int>(threads_.size());
    while (steps < kMaxSteps && !all_finished()) {
      int i;
      if (steps < static_cast<int>(schedule.size())) {
        i = schedule[static_cast<std::size_t>(steps)] - '0';
      } else {
        i = turn % count;
        turn++;
      }
      steps++;
      if (i >= count || thread(i).finished()) continue;
      if (i != running_) {
        running_ = i;
        t_->set("running", "T" + std::to_string(i));
      }
      if (thread(i).pc < 0) {
        wipe(i);
        begin(i);
      } else if (thread(i).stale) {
        wipe(i);
      }
      step(i);
    }
  }

  const std::vector<int>& results() const { return results_; }

 protected:
  virtual void begin(int i) = 0;
  virtual void step(int i) = 0;

  Thread& thread(int i) { return threads_[static_cast<std::size_t>(i)]; }

  std::string name(const TracedNode* node) const {
    return node == nullptr ? "nil" : label_[static_cast<std::size_t>(node->id())];
  }

  // Write a snapshot or a result into thread i's row.
  void show(int i, int column, const std::string& text) {
    table_.set_text(i, column, text);
    thread(i).shown.push_back(column);
  }

  // Move thread i to its next step. A failed compare-and-swap stays marked until the row is wiped.
  void go(int i, int column) {
    Thread& th = thread(i);
    if (th.pc >= 0) {
      table_.mark(i, th.pc, th.pc == th.failed_at ? "target" : "idle");
    }
    th.pc = column;
    if (column >= 0) {
      table_.mark(i, column, "active");
    }
  }

  // Forget thread i's snapshot: it is about to read everything again.
  void wipe(int i) {
    Thread& th = thread(i);
    for (int column : th.shown) {
      table_.clear(i, column);
    }
    if (th.failed_at >= 0) {
      table_.mark(i, th.failed_at, th.failed_at == th.pc ? "active" : "idle");
    }
    th.shown.clear();
    th.failed_at = -1;
    th.stale = false;
  }

  void fail(int i, int column, const std::string& why) {
    show(i, column, "fail");
    thread(i).failed_at = column;
    failed_++;
    t_->set("failed compare-and-swaps", failed_);
    t_->note("T" + std::to_string(i) + ": " + why);
  }

  // Send thread i back to its first step. Its row keeps the failed attempt until it runs again.
  void retry(int i, int column) {
    thread(i).stale = true;
    go(i, column);
  }

  void finish(int i) {
    Thread& th = thread(i);
    th.at++;
    go(i, -1);
    if (th.finished()) {
      table_.mark(i, kOp, "done");
    }
  }

  Tracer* t_;
  std::vector<Thread> threads_;
  TracedGrid table_;
  std::vector<std::string> label_;  // by node number
  std::vector<int> results_;
  int failed_ = 0;  // compare-and-swaps that failed
  int running_ = -1;

 private:
  bool all_finished() const {
    return std::all_of(threads_.begin(), threads_.end(), [](const Thread& th) { return th.finished(); });
  }
};

class MichaelScottQueue : public Machine {
 public:
  MichaelScottQueue(const std::vector<int>& initial, const Json& threads, Tracer& t)
      : Machine(kQueueColumns, threads, t), nodes_(t.nodes("queue", "list")), taken_(t.list("dequeued")) {
    head_ = create(0, "D");  // the dummy node: the first value is in the node after head
    head_->mark("visited");
    tail_ = head_;
    for (int value : initial) {
      TracedNode* node = create(value, std::to_string(value));
      tail_->set_next(node);
      tail_ = node;
    }
    nodes_.pointer("head", head_);
    nodes_.pointer("tail", tail_);
  }

  // The values in the queue, front first, untraced.
  std::vector<int> contents() const {
    std::vector<int> values;
    for (const TracedNode* node = head_->next(); node != nullptr; node = node->next()) {
      values.push_back(node->peek());
    }
    return values;
  }

 protected:
  void begin(int i) override {
    Thread& th = thread(i);
    const Op& op = th.ops[static_cast<std::size_t>(th.at)];
    table_.set_text(i, kOp, op.kind);
    th.linked = false;
    if (op.kind == "enq") {
      th.node = create(op.value, std::to_string(op.value));  // private until it is linked
      go(i, kTail);
    } else {
      go(i, kHead);
    }
  }

  // Thread i takes its next step: one read or one compare-and-swap of shared memory.
  void step(int i) override {
    Thread& th = thread(i);
    const bool enqueue = th.ops[static_cast<std::size_t>(th.at)].kind == "enq";
    const std::string who = "T" + std::to_string(i);
    if (th.pc == kHead) {
      th.first = head_;
      show(i, kHead, name(th.first));
      go(i, kTail);
    } else if (th.pc == kTail) {
      th.tail = tail_;
      show(i, kTail, name(th.tail));
      go(i, kNext);
    } else if (th.pc == kNext) {
      th.next = enqueue ? th.tail->next() : th.first->next();
      show(i, kNext, name(th.next));
      if (enqueue) {
        if (th.next == nullptr) {
          go(i, kCasNext);
        } else {
          t_->note(who + ": a node already follows the tail it read, so the tail is lagging. Help it forward first");
          go(i, kCasTail);
        }
      } else if (th.first != th.tail) {
        go(i, kCasHead);
      } else if (th.next == nullptr) {
        t_->note(who + ": head and tail are the same node and nothing follows it: the queue is empty");
        finish(i);
      } else {
        t_->note(who +
                 ": head and tail are the same node, yet a node follows it: the tail is lagging. Help it forward first");
        go(i, kCasTail);
      }
    } else if (th.pc == kCasNext) {  // link the new node after the tail this thread read, if nothing follows it yet
      if (th.tail->next() == nullptr) {
        th.tail->set_next(th.node);
        show(i, kCasNext, "ok");
        th.linked = true;
        go(i, kCasTail);
      } else {
        fail(i, kCasNext, name(th.tail) + ".next is no longer nil: another thread linked its node first. Read again");
        retry(i, kTail);
      }
    } else if (th.pc == kCasTail) {  // move the shared tail on, if it is still the node this thread read
      TracedNode* target = th.linked ? th.node : th.next;
      if (tail_ == th.tail) {
        tail_ = target;
        nodes_.pointer("tail", target);
        show(i, kCasTail, "ok");
      } else if (th.linked) {
        fail(i, kCasTail, "the tail has moved already: another thread helped. Nothing is left to do");
      } else {
        fail(i, kCasTail, "the tail has moved already. Read again");
      }
      if (th.linked) {
        finish(i);
      } else {
        retry(i, enqueue ? kTail : kHead);
      }
    } else {  // kCasHead: move the shared head on, if it is still the node this thread read
      if (head_ == th.first) {
        TracedNode* old = head_;
        head_ = th.next;
        nodes_.pointer("head", head_);
        const int value = head_->value();
        head_->mark("visited");  // the node whose value was taken is the new dummy
        nodes_.free(old);
        taken_.append(value);
        results_.push_back(value);
        show(i, kCasHead, "ok");
        finish(i);
      } else {
        fail(i, kCasHead, "the head has moved: another thread took that value. Read again");
        retry(i, kHead);
      }
    }
  }

 private:
  TracedNode* create(int value, const std::string& label) {
    TracedNode* node = nodes_.create(value, label);
    label_.push_back(label);
    return node;
  }

  TracedNodes nodes_;
  TracedList taken_;
  TracedNode* head_ = nullptr;
  TracedNode* tail_ = nullptr;
};

// A lock-free stack whose popped nodes go to a free list and are handed out again, oldest first.
class TreiberStack : public Machine {
 public:
  TreiberStack(const std::vector<int>& initial, const Json& threads, bool versioned, Tracer& t)
      : Machine(versioned ? kStackColumns
                          : std::vector<std::string>(kStackColumns.begin(), kStackColumns.begin() + 4),
                threads, t),
        versioned_(versioned),
        nodes_(t.nodes("stack", "list")),
        taken_(t.list("popped")) {
    TracedNode* below = nullptr;
    for (int value : initial) {  // the top of the stack comes first
      TracedNode* node = allocate(value);
      if (below == nullptr) {
        top_ = node;
      } else {
        below->set_next(node);
      }
      below = node;
    }
    nodes_.pointer("top", top_);
    if (versioned) t.set("version", 0);
  }

  // The values on the stack, top first, untraced. Follows at most as many links as there are nodes.
  std::vector<int> contents() const {
    std::vector<int> values;
    const TracedNode* node = top_;
    while (node != nullptr && values.size() < label_.size()) {
      values.push_back(value_[static_cast<std::size_t>(node->id())]);
      node = node->next();
    }
    return values;
  }

  // Is free memory linked into the stack?
  bool corrupt() const {
    const TracedNode* node = top_;
    for (std::size_t k = 0; k < label_.size() + 1; k++) {
      if (node == nullptr) return false;
      if (std::find(free_.begin(), free_.end(), node) != free_.end()) return true;
      node = node->next();
    }
    return true;  // more links than nodes: the stack goes round in a circle
  }

 protected:
  void begin(int i) override {
    Thread& th = thread(i);
    table_.set_text(i, kOp, th.ops[static_cast<std::size_t>(th.at)].kind);
    th.node = nullptr;
    go(i, kTop);
  }

  // Thread i takes its next step: one read or one compare-and-swap of shared memory.
  void step(int i) override {
    Thread& th = thread(i);
    const Op& op = th.ops[static_cast<std::size_t>(th.at)];
    const std::string who = "T" + std::to_string(i);
    if (th.pc == kTop) {
      if (op.kind == "push" && th.node == nullptr) {
        th.node = allocate(op.value);
      }
      th.first = top_;
      th.version = changes_;
      show(i, kTop, name(th.first));
      if (versioned_) {
        show(i, kVersion, std::to_string(th.version));
      }
      if (op.kind == "push") {
        th.node->set_next(th.first);  // its own node, not yet shared
        go(i, kCasTop);
      } else if (th.first == nullptr) {
        t_->note(who + ": top is nil: the stack is empty");
        finish(i);
      } else {
        go(i, kAfter);
      }
    } else if (th.pc == kAfter) {
      th.next = th.first->next();
      show(i, kAfter, name(th.next));
      go(i, kCasTop);
    } else {  // kCasTop: change the shared top, if it is still the node (and the version) this thread read
      const bool same_node = top_ == th.first;
      if (same_node && (th.version == changes_ || !versioned_)) {
        if (th.version != changes_) {
          t_->note(who + ": top is " + name(top_) + ", as it was when " + who +
                   " read it, so the compare-and-swap succeeds. But top changed " +
                   std::to_string(changes_ - th.version) + " times in between: this is not the " + name(top_) +
                   " that " + who + " saw");
        }
        if (op.kind == "push") {
          top_ = th.node;
        } else {
          top_ = th.next;
          const int value = value_[static_cast<std::size_t>(th.first->id())];
          taken_.append(value);
          results_.push_back(value);
          free_.push_back(th.first);
          th.first->mark("frontier");
        }
        changes_++;
        nodes_.pointer("top", top_);
        if (versioned_) {
          t_->set("version", changes_);
        }
        show(i, kCasTop, "ok");
        finish(i);
      } else {
        if (same_node) {
          fail(i, kCasTop,
               "top is " + name(top_) + " again, but the version is " + std::to_string(changes_) + ", not " +
                   std::to_string(th.version) + ": the stack changed in between. Read again");
        } else {
          fail(i, kCasTop, "top has changed. Read again");
        }
        retry(i, kTop);
      }
    }
  }

 private:
  // A node for the value: the one freed longest ago, or a new one if none is free.
  TracedNode* allocate(int value) {
    TracedNode* node;
    if (!free_.empty()) {
      node = free_.front();
      free_.erase(free_.begin());
      node->mark("idle");
      value_[static_cast<std::size_t>(node->id())] = value;
    } else {
      const std::string label(1, static_cast<char>('A' + static_cast<int>(label_.size())));
      node = nodes_.create(value, label);
      label_.push_back(label);
      value_.push_back(value);
    }
    node->note(std::to_string(value));
    return node;
  }

  bool versioned_;
  TracedNodes nodes_;
  TracedList taken_;
  std::vector<int> value_;  // by node number
  std::vector<TracedNode*> free_;
  TracedNode* top_ = nullptr;
  int changes_ = 0;  // successful compare-and-swaps of top: the version counter, when one is used
};

void run(const Json& input, Tracer& t) {
  t.legend("active", "Next step");
  t.legend("target", "Failed compare-and-swap");
  t.legend("done", "Thread finished");
  const std::vector<int> initial = input["initial"].as_int_vector();
  if (input["structure"].as_string() == "queue") {
    t.legend("visited", "Dummy node");
    MichaelScottQueue queue(initial, input["threads"], t);
    queue.simulate(input["schedule"].as_string());
    t.set("left in the queue", joined(queue.contents()));
  } else {
    t.legend("frontier", "Free memory");
    TreiberStack stack(initial, input["threads"], input["versioned"].as_bool(), t);
    stack.simulate(input["schedule"].as_string());
    t.set("left on the stack", joined(stack.contents()));
    if (stack.corrupt()) {
      t.note("The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time");
    }
  }
}

ALGOVIZ_TOPIC("systems/lock-free-queue", run)

}  // namespace
