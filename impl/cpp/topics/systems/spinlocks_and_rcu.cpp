// Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
// scripted schedule.
//
// - Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
//   Whoever happens to try first after a release wins, so a thread can starve.
// - Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
//   first served.
// - MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
//   flag in its own node; the holder hands the lock on by clearing its successor's flag.
// - Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
//   it with one pointer store, and frees the old version only after every reader that might still be
//   using it has finished (the grace period).
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Column { kDoing, kAcquired, kSpins, kExtra };  // columns of the threads table
constexpr int kMaxSteps = 600;  // the scheduler stops here whatever happens

struct Thread {
  std::string phase = "start";
  int done = 0;  // acquisitions (or reads, or updates) finished
  int spins = 0;
  int left = 0;  // steps left in the critical section, or in the read
  int ticket = 0;
  TracedNode* node = nullptr;  // its MCS queue node, or the version a reader holds
  TracedNode* predecessor = nullptr;
  std::string shown;
};

// What every mechanism shares: the threads, their table, and the scheduler.
class Machine {
 public:
  Machine(const Json& input, std::vector<std::string> names, const std::vector<std::string>& columns, Tracer& t)
      : t_(&t), rounds_(static_cast<int>(input["rounds"].as_int())), critical_(static_cast<int>(input["critical"].as_int())),
        names_(std::move(names)), threads_(names_.size()), table_(t.table("threads", names_, columns)) {
    for (int i = 0; i < static_cast<int>(names_.size()); i++) {
      table_.set(i, kAcquired, 0);
      table_.set(i, kSpins, 0);
    }
  }
  virtual ~Machine() = default;

  // Run the scripted steps, then let the threads take turns until all are finished.
  void simulate(const std::string& schedule) {
    int turn = 0;
    const int count = static_cast<int>(threads_.size());
    while (now_ < kMaxSteps && !finished()) {
      int i;
      if (now_ < static_cast<int>(schedule.size())) {
        i = schedule[static_cast<std::size_t>(now_)] - '0';
      } else {
        i = turn % count;
        turn++;
      }
      now_++;
      if (i < count && thread(i).phase != "finished") step(i);
    }
  }

  // The last point of each thread's line in the chart, and the closing note.
  void conclude() {
    std::string spins;
    for (int i = 0; i < static_cast<int>(threads_.size()); i++) {
      if (chart_) chart_->add(names_[static_cast<std::size_t>(i)], now_, thread(i).done);
    }
    for (int i = 0; i < static_cast<int>(threads_.size()); i++) {
      if (i > 0) spins += ", ";
      spins += names_[static_cast<std::size_t>(i)] + " " + std::to_string(thread(i).spins);
    }
    t_->note("Finished after " + std::to_string(now_) + " steps. Steps spent spinning: " + spins);
  }

 protected:
  virtual void step(int i) = 0;

  Thread& thread(int i) { return threads_[static_cast<std::size_t>(i)]; }

  // Say what thread i is doing, if that has changed.
  void show(int i, const std::string& text, const std::string& state) {
    Thread& th = thread(i);
    if (th.shown != text) {
      th.shown = text;
      table_.set_text(i, kDoing, text);
      table_.mark(i, kDoing, state);
    }
  }

  void spin(int i) {
    Thread& th = thread(i);
    th.spins++;
    table_.set(i, kSpins, th.spins);
  }

  // Thread i is in its critical section.
  void enter(int i) {
    Thread& th = thread(i);
    th.phase = "critical";
    th.left = critical_;
    show(i, "holding", "path");
  }

  void finish_round(int i) {
    Thread& th = thread(i);
    th.done++;
    table_.set(i, kAcquired, th.done);
    if (chart_) chart_->add(names_[static_cast<std::size_t>(i)], now_, th.done);
    if (th.done == rounds_) {
      th.phase = "finished";
      show(i, "done", "done");
    } else {
      th.phase = "start";
      show(i, "outside", "idle");
    }
  }

  bool finished() const {
    return std::all_of(threads_.begin(), threads_.end(), [](const Thread& th) { return th.phase == "finished"; });
  }

  Tracer* t_;
  int rounds_;
  int critical_;
  std::vector<std::string> names_;
  std::vector<Thread> threads_;
  TracedGrid table_;
  int now_ = 0;  // steps taken
  std::optional<TracedPlot> chart_;
};

std::vector<std::string> thread_names(const Json& input) {
  std::vector<std::string> names;
  for (int i = 0; i < input["threads"].as_int(); i++) names.push_back("T" + std::to_string(i));
  return names;
}

std::vector<std::string> lock_columns(const std::string& kind) {
  std::vector<std::string> columns = {"doing", "acquired", "spins"};
  if (kind == "ticket") columns.push_back("ticket");
  return columns;
}

// A spinlock of one of three kinds, each thread taking it `rounds` times.
class Lock : public Machine {
 public:
  Lock(const Json& input, Tracer& t)
      : Machine(input, thread_names(input), lock_columns(input["mechanism"].as_string()), t),
        kind_(input["mechanism"].as_string()) {
    PlotOptions options;
    options.steps = names_;
    chart_.emplace(t.plot("times acquired", names_, "step", "acquisitions", options));
    for (const std::string& name : names_) chart_->add(name, 0, 0);
    if (kind_ == "tas") {
      t.set("lock", 0);
    } else if (kind_ == "ticket") {
      t.set("next ticket", 0);
      t.set("now serving", 0);
    } else {
      queue_ = std::make_unique<TracedNodes>(t.nodes("queue", "list"));
    }
  }

 protected:
  void step(int i) override {
    Thread& th = thread(i);
    if (th.phase == "critical") {
      th.left--;
      if (th.left == 0) th.phase = "release";
    } else if (th.phase == "release" || th.phase == "handing over") {
      release(i);
    } else if (kind_ == "tas") {
      test_and_set(i);
    } else if (kind_ == "ticket") {
      ticket(i);
    } else {
      mcs(i);
    }
  }

 private:
  // One atomic test-and-set: write 1 into the flag and look at what was there.
  void test_and_set(int i) {
    const int old = flag_;
    flag_ = 1;
    if (old == 0) {
      t_->set("lock", 1);
      enter(i);
    } else {
      spin(i);
      show(i, "waiting", "frontier");
    }
  }

  void ticket(int i) {
    Thread& th = thread(i);
    if (th.phase == "start") {  // one atomic fetch-and-add
      th.ticket = next_ticket_;
      next_ticket_++;
      t_->set("next ticket", next_ticket_);
      table_.set(i, kExtra, th.ticket);
      th.phase = "waiting";
      show(i, "waiting", "frontier");
    } else if (serving_ == th.ticket) {
      enter(i);
    } else {
      spin(i);
    }
  }

  void mcs(int i) {
    Thread& th = thread(i);
    if (th.phase == "start") {  // one atomic swap: the tail becomes this thread's node
      th.node = queue_->create(1, names_[static_cast<std::size_t>(i)]);
      th.predecessor = tail_;
      tail_ = th.node;
      queue_->pointer("tail", tail_);
      if (th.predecessor == nullptr) {
        th.node->set_value(0);
        th.node->mark("path");
        enter(i);
      } else {
        th.phase = "linking";
        show(i, "linking", "frontier");
      }
    } else if (th.phase == "linking") {
      th.predecessor->set_next(th.node);
      th.phase = "waiting";
      show(i, "waiting", "frontier");
    } else if (th.node->value() == 0) {  // a read of its own node only
      th.node->mark("path");
      enter(i);
    } else {
      spin(i);
    }
  }

  void release(int i) {
    Thread& th = thread(i);
    if (kind_ == "tas") {
      flag_ = 0;
      t_->set("lock", 0);
    } else if (kind_ == "ticket") {
      serving_++;
      t_->set("now serving", serving_);
    } else {
      TracedNode* node = th.node;
      if (node->next() == nullptr) {
        if (tail_ == node) {  // compare-and-swap the tail from this node to nil: nobody is waiting
          tail_ = nullptr;
          queue_->drop("tail");
          queue_->free(node);
        } else if (th.phase == "release") {  // someone has swapped the tail but not linked yet
          th.phase = "handing over";
          show(i, "handoff", "frontier");
          const std::string& name = names_[static_cast<std::size_t>(i)];
          t_->note(name + " finds no successor linked, but the tail is no longer its node: a thread is between its "
                   "swap and its link. " + name + " must wait for it");
          return;
        } else {
          spin(i);
          return;
        }
      } else {
        node->next()->set_value(0);  // hand the lock straight to the next thread in the queue
        queue_->free(node);
      }
      th.node = nullptr;
    }
    finish_round(i);
  }

  std::string kind_;
  int flag_ = 0;  // test-and-set: 1 while the lock is held
  int next_ticket_ = 0;
  int serving_ = 0;
  TracedNode* tail_ = nullptr;  // MCS: the last node in the queue
  std::unique_ptr<TracedNodes> queue_;
};

std::vector<std::string> rcu_names(const Json& input) {
  std::vector<std::string> names = {"writer"};
  for (int k = 1; k < input["threads"].as_int(); k++) names.push_back("reader " + std::to_string(k));
  return names;
}

// One writer (thread 0) and some readers sharing a pointer to the current version of the data.
class Rcu : public Machine {
 public:
  Rcu(const Json& input, Tracer& t)
      : Machine(input, rcu_names(input), {"doing", "finished", "spins", "sees"}, t), grace_(input["grace"].as_bool()),
        versions_(t.nodes("versions", "list")), reading_(names_.size(), false) {
    current_ = versions_.create(1, "v1");
    versions_.pointer("current", current_);
  }

 protected:
  void step(int i) override {
    if (i == 0) {
      write(i);
    } else {
      read(i);
    }
  }

 private:
  static std::string label(const TracedNode* node) { return "v" + std::to_string(node->id() + 1); }

  bool freed(const TracedNode* node) const {
    return std::find(freed_.begin(), freed_.end(), node->id()) != freed_.end();
  }

  void read(int i) {
    Thread& th = thread(i);
    const std::string& name = names_[static_cast<std::size_t>(i)];
    if (th.phase == "start") {  // enter a read-side section and load the pointer: no lock, no write
      reading_[static_cast<std::size_t>(i)] = true;
      th.node = current_;
      versions_.pointer(name, th.node);
      table_.set_text(i, kExtra, label(th.node));
      th.phase = "reading";
      th.left = critical_;
      show(i, "reading", "path");
    } else if (th.phase == "reading") {
      if (freed(th.node)) {
        if (th.shown != "unsafe") {
          t_->note("The writer has freed " + label(th.node) + ", which " + name +
                   " still holds: it reads memory that may already hold something else");
        }
        show(i, "unsafe", "rejected");
      } else {
        th.node->value();  // a read of the version it holds
      }
      th.left--;
      if (th.left == 0) th.phase = "leaving";
    } else {  // leave the read-side section
      reading_[static_cast<std::size_t>(i)] = false;
      const auto at = std::find(waiting_for_.begin(), waiting_for_.end(), i);
      if (at != waiting_for_.end()) {
        waiting_for_.erase(at);
        t_->set("grace period", waited());
      }
      versions_.drop(name);
      table_.clear(i, kExtra);
      finish_round(i);
    }
  }

  std::string waited() const {
    if (waiting_for_.empty()) return "over";
    std::string text = "waiting for ";
    for (std::size_t k = 0; k < waiting_for_.size(); k++) {
      if (k > 0) text += ", ";
      text += names_[static_cast<std::size_t>(waiting_for_[k])];
    }
    return text;
  }

  void write(int i) {
    Thread& th = thread(i);
    if (th.phase == "start") {  // copy the current version into new memory
      made_++;
      const int value = current_->value();
      copy_ = versions_.create(value, "v" + std::to_string(made_));
      show(i, "copying", "frontier");
      th.phase = "update";
    } else if (th.phase == "update") {  // change the private copy: no reader can see it yet
      copy_->set_value(copy_->peek() + 1);
      show(i, "editing", "frontier");
      th.phase = "publish";
    } else if (th.phase == "publish") {  // one pointer store makes the copy current
      old_ = current_;
      current_ = copy_;
      versions_.pointer("current", current_);
      waiting_for_.clear();
      for (int k = 1; k < static_cast<int>(threads_.size()); k++) {
        if (reading_[static_cast<std::size_t>(k)]) waiting_for_.push_back(k);
      }
      if (grace_) {
        if (!waiting_for_.empty() && !explained_) {
          t_->note(label(current_) + " is published: readers from now on see it. Readers already inside may hold " +
                   label(old_) + ", so it must stay until each of them has left");
        }
        t_->set("grace period", waited());
        th.phase = "waiting";
        show(i, "waiting", "frontier");
      } else {
        th.phase = "free";
        show(i, "freeing", "rejected");
      }
    } else if (th.phase == "waiting") {
      if (!waiting_for_.empty()) {
        spin(i);
      } else {
        if (!explained_) {
          explained_ = true;
          t_->note("Every reader that could have seen " + label(old_) + " has left: the grace period is over and nobody "
                   "can reach " + label(old_) + " any more");
        }
        th.phase = "free";
        show(i, "freeing", "frontier");
      }
    } else {  // free the old version
      if (!waiting_for_.empty()) {
        std::string readers;
        for (std::size_t k = 0; k < waiting_for_.size(); k++) {
          if (k > 0) readers += ", ";
          readers += names_[static_cast<std::size_t>(waiting_for_[k])];
        }
        t_->note("The writer frees " + label(old_) + " while " + readers + " may still be reading it");
      }
      freed_.push_back(old_->id());
      versions_.free(old_);
      old_ = nullptr;
      t_->set("grace period", Json());
      finish_round(i);
    }
  }

  bool grace_;
  TracedNodes versions_;
  int made_ = 1;
  TracedNode* current_ = nullptr;
  TracedNode* old_ = nullptr;
  TracedNode* copy_ = nullptr;
  std::vector<int> freed_;        // the versions freed, by node number
  std::vector<int> waiting_for_;  // readers that may still hold the old version
  std::vector<bool> reading_;
  bool explained_ = false;  // the grace period has been explained once
};

void run(const Json& input, Tracer& t) {
  std::unique_ptr<Machine> machine;
  if (input["mechanism"].as_string() == "rcu") {
    t.legend("path", "Reading");
    t.legend("frontier", "Writing");
    t.legend("rejected", "Unsafe");
    t.legend("done", "Finished");
    machine = std::make_unique<Rcu>(input, t);
  } else {
    t.legend("path", "Holds the lock");
    t.legend("frontier", "Waiting");
    t.legend("done", "Finished");
    machine = std::make_unique<Lock>(input, t);
  }
  machine->simulate(input["schedule"].as_string());
  machine->conclude();
}

ALGOVIZ_TOPIC("systems/spinlocks-and-rcu", run)

}  // namespace
