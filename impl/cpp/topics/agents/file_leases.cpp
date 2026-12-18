// File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
// and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
// file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
// cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
// carry the number of the grant it was made under: a write from an owner whose lease has since been given
// to another carries an old number and is rejected. The agents are a script of timed actions.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int OWNER = 0, EXPIRES = 1, FENCING = 2, CONTENT = 3;  // the columns of the files table

using Table = std::vector<std::vector<int>>;  // one row per agent, one entry per file

// The lease service and the file store behind it.
class Leases {
 public:
  // `rows[agent][file]` is that pair's row of the timeline. A lease lasts `ttl` without a heartbeat;
  // `fencing` says whether the store checks the fencing number of a write.
  Leases(TracedGrid& files, TracedGrid& timeline, Tracer& t, std::vector<std::string> agents,
         std::vector<std::string> names, std::vector<int> content, Table rows, int ttl, bool fencing)
      : files_(files),
        timeline_(timeline),
        t_(t),
        agents_(std::move(agents)),
        names_(std::move(names)),
        rows_(std::move(rows)),
        ttl_(ttl),
        fencing_(fencing),
        owner_(names_.size(), -1),
        expires_(names_.size(), 0),
        grants_(names_.size(), 0),
        content_(std::move(content)),
        waiting_(names_.size()),
        believes_(agents_.size(), std::vector<bool>(names_.size(), false)),
        token_(agents_.size(), std::vector<int>(names_.size(), 0)),
        copy_(agents_.size(), std::vector<int>(names_.size(), 0)) {}

  int lost_updates() const { return lost_updates_; }

  // Take back every lease whose time ran out at or before `now`, and pass each on at that time.
  void expire(int now) {
    for (int file = 0; file < static_cast<int>(names_.size()); file++) {
      const std::size_t f = static_cast<std::size_t>(file);
      while (owner_[f] >= 0 && expires_[f] <= now) {
        const int at = expires_[f];
        const int late = owner_[f];
        t_.set("time", at);
        show(late, file, at, "exp", "visited");
        pass_on(file, at);
        const std::string heir = owner_[f] >= 0
                                     ? "it passes to " + agents_[static_cast<std::size_t>(owner_[f])] + ", who was waiting"
                                     : "the file is free";
        t_.note("No heartbeat from " + agents_[static_cast<std::size_t>(late)] + ": its lease on " + names_[f] +
                " runs out at time " + std::to_string(at) + " and " + heir);
      }
    }
  }

  void claim(int agent, int file, int now) {
    const std::size_t f = static_cast<std::size_t>(file);
    if (owner_[f] < 0) {
      grant(agent, file, now);
    } else if (owner_[f] == agent) {
      renew(agent, file, now);
    } else {
      believes_[static_cast<std::size_t>(agent)][f] = false;  // it can see that someone else holds the lease
      if (std::find(waiting_[f].begin(), waiting_[f].end(), agent) == waiting_[f].end()) waiting_[f].push_back(agent);
      show(agent, file, now, "wait", "frontier");
    }
  }

  // A heartbeat: the owner says it is still alive, and the expiry moves back.
  void renew(int agent, int file, int now) {
    const std::size_t f = static_cast<std::size_t>(file);
    if (owner_[f] != agent) {
      believes_[static_cast<std::size_t>(agent)][f] = false;
      show(agent, file, now, "hb", "rejected");
      return;
    }
    expires_[f] = now + ttl_;
    files_.set(file, EXPIRES, expires_[f]);
    show(agent, file, now, "hb", "");
  }

  // The agent adds `add` to its copy of the file and writes the result. Return whether the store took
  // the write.
  bool write(int agent, int file, int now, int add) {
    const std::size_t a = static_cast<std::size_t>(agent);
    const std::size_t f = static_cast<std::size_t>(file);
    if (!believes_[a][f]) {  // an agent that knows it has no lease does not write
      show(agent, file, now, "skip", "");
      return false;
    }
    if (fencing_ && token_[a][f] < grants_[f]) {
      believes_[a][f] = false;
      show(agent, file, now, "wr", "rejected");
      t_.note(agents_[a] + " writes under grant " + std::to_string(token_[a][f]) + ", but " + names_[f] +
              " is at grant " + std::to_string(grants_[f]) + ": the store rejects the stale write");
      return false;
    }
    const int value = copy_[a][f] + add;
    const bool overwritten = content_[f] != copy_[a][f];  // someone wrote since this agent read
    content_[f] = value;
    copy_[a][f] = value;
    files_.set(file, CONTENT, value);
    show(agent, file, now, "wr", "done");
    if (overwritten) {
      lost_updates_++;
      files_.mark(file, CONTENT, "target");
      t_.note(agents_[a] + " still believes it holds the lease and writes over a newer version of " + names_[f] +
              ": the other agent's update is lost");
    }
    return true;
  }

  void release(int agent, int file, int now) {
    believes_[static_cast<std::size_t>(agent)][static_cast<std::size_t>(file)] = false;
    show(agent, file, now, "rel", "");
    if (owner_[static_cast<std::size_t>(file)] == agent) pass_on(file, now);
  }

 private:
  void show(int agent, int file, int time, const std::string& text, const std::string& state) {
    const int row = rows_[static_cast<std::size_t>(agent)][static_cast<std::size_t>(file)];
    timeline_.set_text(row, time, text);
    if (!state.empty()) timeline_.mark(row, time, state);
  }

  void grant(int agent, int file, int now) {
    const std::size_t a = static_cast<std::size_t>(agent);
    const std::size_t f = static_cast<std::size_t>(file);
    owner_[f] = agent;
    expires_[f] = now + ttl_;
    grants_[f]++;
    files_.set_text(file, OWNER, agents_[a]);
    files_.set(file, EXPIRES, expires_[f]);
    files_.set(file, FENCING, grants_[f]);
    believes_[a][f] = true;
    token_[a][f] = grants_[f];
    copy_[a][f] = content_[f];  // the new owner reads the file
    show(agent, file, now, "get", "done");
  }

  // The file is free: the first agent waiting for it, if any, gets the lease.
  void pass_on(int file, int now) {
    const std::size_t f = static_cast<std::size_t>(file);
    owner_[f] = -1;
    if (!waiting_[f].empty()) {
      const int next = waiting_[f].front();
      waiting_[f].erase(waiting_[f].begin());
      grant(next, file, now);
    } else {
      files_.set_text(file, OWNER, "-");
      files_.clear(file, EXPIRES);
    }
  }

  TracedGrid& files_;
  TracedGrid& timeline_;
  Tracer& t_;
  std::vector<std::string> agents_;
  std::vector<std::string> names_;
  Table rows_;
  int ttl_;
  bool fencing_;
  std::vector<int> owner_;
  std::vector<int> expires_;
  std::vector<int> grants_;  // the file's fencing number: how many times it has been granted
  std::vector<int> content_;
  std::vector<std::vector<int>> waiting_;
  // What each agent believes about each file: that it holds the lease, under which grant, and what the
  // file contained when it last read or wrote it.
  std::vector<std::vector<bool>> believes_;
  Table token_;
  Table copy_;
  int lost_updates_ = 0;
};

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Granted or accepted");
  t.legend("frontier", "Waiting");
  t.legend("visited", "Lease expired");
  t.legend("rejected", "Rejected");
  t.legend("target", "Lost update");
  const std::vector<std::string> agents = strings(input["agents"]);
  const std::vector<std::string> names = strings(input["files"]);
  const std::vector<int> content = input["content"].as_int_vector();
  const int until = static_cast<int>(input["until"].as_int());
  // One row of the timeline for every agent and file that meet in the script, in order of appearance.
  Table rows(agents.size(), std::vector<int>(names.size(), -1));
  std::vector<std::string> labels;
  for (const Json& event : input["events"].as_array()) {
    const std::size_t agent = static_cast<std::size_t>(event["agent"].as_int());
    const std::size_t file = static_cast<std::size_t>(event["file"].as_int());
    if (rows[agent][file] < 0) {
      rows[agent][file] = static_cast<int>(labels.size());
      labels.push_back(agents[agent] + ": " + names[file]);
    }
  }
  std::vector<std::string> times;
  for (int time = 0; time <= until; time++) times.push_back(std::to_string(time));
  TracedGrid files = t.table("files", names, {"owner", "expires", "fencing", "content"});
  TracedGrid timeline = t.table("timeline", labels, times);
  for (int file = 0; file < static_cast<int>(names.size()); file++) {
    files.set_text(file, OWNER, "-");
    files.set(file, FENCING, 0);
    files.set(file, CONTENT, content[static_cast<std::size_t>(file)]);
  }
  Leases leases(files, timeline, t, agents, names, content, rows, static_cast<int>(input["ttl"].as_int()),
                input["fencing"].as_bool());
  for (const Json& event : input["events"].as_array()) {
    const int now = static_cast<int>(event["time"].as_int());
    leases.expire(now);
    t.set("time", now);
    const int agent = static_cast<int>(event["agent"].as_int());
    const int file = static_cast<int>(event["file"].as_int());
    const std::string action = event["action"].as_string();
    if (action == "claim") {
      leases.claim(agent, file, now);
    } else if (action == "renew") {
      leases.renew(agent, file, now);
    } else if (action == "write") {
      leases.write(agent, file, now, static_cast<int>(event["add"].as_int()));
    } else {
      leases.release(agent, file, now);
    }
  }
  leases.expire(until);
  t.set("time", until);
  if (leases.lost_updates() > 0) {
    t.note("Without a fencing check " + std::to_string(leases.lost_updates()) +
           (leases.lost_updates() == 1 ? " update was" : " updates were") +
           " lost: an expired lease stopped nobody from writing");
  } else {
    t.note("No update was lost: every write that was taken built on the newest version of its file");
  }
}

ALGOVIZ_TOPIC("agents/file-leases", run)

}  // namespace
