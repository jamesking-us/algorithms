// Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
// is, if there is still an order in which every process can be given the rest of its maximum claim,
// finish, and hand back everything it holds. The safety check searches for that order.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kAvailable = 0;  // rows of the "available" table
constexpr int kWork = 1;

std::vector<std::string> labels(const Json& names) {
  std::vector<std::string> out;
  for (const Json& name : names.as_array()) out.push_back(name.as_string());
  return out;
}

class Banker {
 public:
  Banker(Tracer& t, TracedGrid& allocation, TracedGrid& maximum, const std::vector<int>& available,
         std::vector<std::string> processes, const std::vector<std::string>& resources)
      : t_(&t),
        allocation_(&allocation),
        processes_(std::move(processes)),
        n_(allocation.rows()),
        m_(allocation.cols()),
        need_(t.table("need", processes_, resources)),
        available_(t.table("available", {"available", "work"}, resources)),
        sequence_(t.queue("safe sequence")),
        marked_(static_cast<std::size_t>(n_), std::vector<bool>(static_cast<std::size_t>(m_), false)) {
    for (int i = 0; i < n_; i++) {
      for (int r = 0; r < m_; r++) {
        int most = maximum.get(i, r);
        int held = allocation_->get(i, r);
        need_.set(i, r, most - held);  // what process i may still ask for
      }
    }
    for (int r = 0; r < m_; r++) available_.set(kAvailable, r, available[static_cast<std::size_t>(r)]);
  }

  int resources() const { return m_; }

  // Look for an order in which every process can finish. Work starts as what is available;
  // a process whose need fits in it can finish, and then its allocation joins the work.
  bool is_safe() {
    clear_marks();
    while (!sequence_.empty()) sequence_.pop();
    for (int r = 0; r < m_; r++) available_.set(kWork, r, available_.value(kAvailable, r));
    std::vector<bool> finished(static_cast<std::size_t>(n_), false);
    int count = 0;
    bool progress = true;
    while (progress) {
      progress = false;
      for (int i = 0; i < n_; i++) {
        if (finished[static_cast<std::size_t>(i)] || !fits(i)) continue;
        for (int r = 0; r < m_; r++) {
          int work = available_.value(kWork, r);
          int held = allocation_->get(i, r);
          available_.set(kWork, r, work + held);  // P_i finishes and releases everything
          mark(i, r, "done");
        }
        finished[static_cast<std::size_t>(i)] = true;
        sequence_.push(i);
        count++;
        progress = true;
      }
    }
    return count == n_;
  }

  // Process i asks for `amounts`. Grant it only if it stays within i's claim, is available
  // now, and leaves the system in a safe state.
  bool request(int i, const std::vector<int>& amounts) {
    const std::string& name = processes_[static_cast<std::size_t>(i)];
    for (int r = 0; r < m_; r++) {
      if (amounts[static_cast<std::size_t>(r)] > need_.value(i, r)) {
        t_->note(name + " asks for more than its maximum claim: an error, refused");
        return false;
      }
    }
    for (int r = 0; r < m_; r++) {
      if (amounts[static_cast<std::size_t>(r)] > available_.value(kAvailable, r)) {
        t_->note("Not enough is available now: " + name + " must wait");
        return false;
      }
    }
    move(i, amounts, 1);  // pretend to grant it
    if (is_safe()) {
      t_->note("Still safe: " + name + "'s request is granted");
      return true;
    }
    t_->note("No safe order would remain: " + name + " must wait, and the request is rolled back");
    move(i, amounts, -1);
    return false;
  }

 private:
  // Does process i's remaining need fit in the work vector?
  bool fits(int i) {
    for (int r = 0; r < m_; r++) {
      int need = need_.get(i, r);
      int work = available_.value(kWork, r);
      if (need > work) {
        mark(i, r, "frontier");  // short of this resource, for now
        return false;
      }
    }
    return true;
  }

  // Hand `amounts` to process i (sign 1) or take them back (sign -1).
  void move(int i, const std::vector<int>& amounts, int sign) {
    for (int r = 0; r < m_; r++) {
      int delta = sign * amounts[static_cast<std::size_t>(r)];
      if (delta == 0) continue;
      available_.set(kAvailable, r, available_.value(kAvailable, r) - delta);
      allocation_->set(i, r, allocation_->value(i, r) + delta);
      need_.set(i, r, need_.value(i, r) - delta);
    }
  }

  void mark(int i, int r, std::string_view state) {
    need_.mark(i, r, state);
    marked_[static_cast<std::size_t>(i)][static_cast<std::size_t>(r)] = true;
  }

  void clear_marks() {
    for (int i = 0; i < n_; i++) {
      for (int r = 0; r < m_; r++) {
        if (marked_[static_cast<std::size_t>(i)][static_cast<std::size_t>(r)]) {
          need_.mark(i, r, "idle");
          marked_[static_cast<std::size_t>(i)][static_cast<std::size_t>(r)] = false;
        }
      }
    }
  }

  Tracer* t_;
  TracedGrid* allocation_;
  std::vector<std::string> processes_;
  int n_;
  int m_;
  TracedGrid need_;
  TracedGrid available_;
  TracedQueue sequence_;
  std::vector<std::vector<bool>> marked_;  // need cells that carry a mark
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Can finish");
  t.legend("frontier", "Short");
  t.legend("target", "Granted");
  t.legend("rejected", "Refused");
  TracedGrid allocation = t.grid("allocation", input["allocation"]);
  TracedGrid maximum = t.grid("max", input["max"]);
  std::vector<std::string> processes = labels(input["allocation"]["row_labels"]);
  std::vector<std::string> resources = labels(input["allocation"]["col_labels"]);
  Banker banker(t, allocation, maximum, input["available"].as_int_vector(), processes, resources);
  const Json::Array& requests = input["requests"].as_array();
  std::vector<std::string> rows;
  for (const Json& request : requests) rows.push_back(processes[static_cast<std::size_t>(request[0].as_int())]);
  TracedGrid table = t.table("requests", rows, resources);
  for (int k = 0; k < static_cast<int>(requests.size()); k++) {
    std::vector<int> amounts = requests[static_cast<std::size_t>(k)][1].as_int_vector();
    for (int r = 0; r < banker.resources(); r++) table.set(k, r, amounts[static_cast<std::size_t>(r)]);
  }

  if (banker.is_safe()) {
    t.note("The starting state is safe");
  } else {
    t.note("The starting state is not safe: no order lets every process finish");
  }
  for (int k = 0; k < static_cast<int>(requests.size()); k++) {
    int process = static_cast<int>(requests[static_cast<std::size_t>(k)][0].as_int());
    std::vector<int> amounts = requests[static_cast<std::size_t>(k)][1].as_int_vector();
    for (int r = 0; r < banker.resources(); r++) table.mark(k, r, "active");
    bool granted = banker.request(process, amounts);
    for (int r = 0; r < banker.resources(); r++) table.mark(k, r, granted ? "target" : "rejected");
  }
}

ALGOVIZ_TOPIC("systems/bankers-algorithm", run)

}  // namespace
