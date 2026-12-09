// Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
// the first server at or after it. When a server joins or leaves, only the keys next to it move.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kRing = 64;       // positions on the ring, numbered clockwise from the top
constexpr double kRadius = 0.8;  // of the ring as it is drawn

// A 32-bit number computed from every letter of the name, then scrambled.
//
// Without the scrambling, names that differ in one letter would land side by side.
std::uint32_t hash_of(const std::string& name) {
  std::uint32_t h = 0;
  for (char letter : name) {
    h = h * 37 + static_cast<unsigned char>(letter);  // unsigned arithmetic keeps 32 bits
  }
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return h;
}

// Where a name falls on the ring.
int position_of(const std::string& name) { return static_cast<int>(hash_of(name) % kRing); }

// Whether a ring position lies after `before` and at or before `upto`, going clockwise.
bool in_arc(int position, int before, int upto) {
  if (before < upto) {
    return before < position && position <= upto;
  }
  return position > before || position <= upto;  // the arc passes the top of the ring
}

// Servers on a ring, each at `replicas` points, and the keys each one holds.
//
// `points_` holds the ring positions of the server points in increasing order, and
// `owner_[i]` is the number of the server whose point is at `points_[i]`.
class HashRing {
 public:
  HashRing(Tracer& t, std::vector<std::string> names, int replicas)
      : t_(&t),
        names_(std::move(names)),
        replicas_(replicas),
        circle_(t.plane("circle", Json::parse(R"({"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1})"))),
        points_(t.array("points", std::vector<int>(static_cast<std::size_t>(replicas) * names_.size(), 0))),
        load_(t.table("load", {"keys"}, names_)),
        taken_(kRing, false),
        joined_(names_.size(), false),
        held_(names_.size()) {
    std::vector<std::pair<double, double>> ring;
    for (int position = 0; position < kRing; position++) {
      ring.push_back(at(position));
    }
    circle_.path("ring", ring, true);
    points_.extent(0, points_.size());
  }

  // The number of the server a key belongs to. There must be a server on the ring.
  int locate(const std::string& key) {
    int position = position_of(key);
    t_->set("hash", key + " -> " + std::to_string(position));
    return owner_[successor(position)];
  }

  // Store a key on the server it belongs to, and return that server's number.
  int put(const std::string& key) {
    if (std::find(keys_.begin(), keys_.end(), key) != keys_.end()) {
      return locate(key);  // stored already: it is where a lookup finds it
    }
    int position = position_of(key);
    t_->set("hash", key + " -> " + std::to_string(position));
    auto [x, y] = at(position);
    int dot = circle_.add(x, y, key);
    int i = successor(position);
    int server = owner_[i];
    circle_.pair(dot, dot_[i]);
    circle_.group(dot, server);
    keys_.push_back(key);
    key_position_.push_back(position);
    key_dot_.push_back(dot);
    held_[server].push_back(static_cast<int>(keys_.size()) - 1);
    load_.set(0, server, static_cast<int>(held_[server].size()));
    return server;
  }

  // Find the server a key belongs to, as a client would.
  int lookup(const std::string& key) {
    int server = locate(key);
    t_->note(key + " is at " + std::to_string(position_of(key)) +
             ": the first server point at or after it belongs to " + names_[server]);
    return server;
  }

  // Put a server on the ring. Returns how many keys moved to it.
  int join(int server) {
    if (joined_[server]) {
      return 0;
    }
    joined_[server] = true;
    servers_++;
    load_.set(0, server, 0);
    int moved = 0;
    for (int replica = 1; replica <= replicas_; replica++) {
      std::string point = names_[server] + "_" + std::to_string(replica);
      int position = position_of(point);
      while (taken_[position]) {
        position = (position + 1) % kRing;  // that position has a server point already: take the next
      }
      taken_[position] = true;
      t_->set("hash", point + " -> " + std::to_string(position));
      int i = insert(position, server);
      moved += take_over(i);
    }
    return moved;
  }

  // Take a server off the ring. Its keys go to whichever server now follows them. Returns how many.
  int leave(int server) {
    if (!joined_[server] || servers_ == 1) {
      return 0;
    }
    joined_[server] = false;
    servers_--;
    int i = 0;
    while (i < size_) {
      if (owner_[i] == server) {
        remove(i);
      } else {
        i++;
      }
    }
    std::vector<int> orphans = std::move(held_[server]);
    held_[server].clear();
    load_.set(0, server, 0);
    if (!orphans.empty()) {
      t_->note(names_[server] + " has left: each of its keys goes on round the ring to the next server point");
    }
    for (int k : orphans) {
      i = successor(key_position_[k]);
      int heir = owner_[i];
      circle_.pair(key_dot_[k], dot_[i]);
      circle_.group(key_dot_[k], heir);
      held_[heir].push_back(k);
      load_.set(0, heir, static_cast<int>(held_[heir].size()));
    }
    return static_cast<int>(orphans.size());
  }

  // How many of the keys would change server under `hash mod servers` when the number of servers changes.
  int moved_by_modulo(int before, int after) const {
    int moved = 0;
    for (const std::string& key : keys_) {
      std::uint32_t h = hash_of(key);
      if (h % static_cast<std::uint32_t>(before) != h % static_cast<std::uint32_t>(after)) {
        moved++;
      }
    }
    return moved;
  }

  // The number of servers on the ring, and of keys stored.
  int servers() const { return servers_; }
  int key_count() const { return static_cast<int>(keys_.size()); }

 private:
  // The place on the circle of a ring position: 0 at the top, going clockwise.
  static std::pair<double, double> at(int position) {
    double angle = 2.0 * fmath::PI * position / kRing;
    return {kRadius * fmath::sin(angle), kRadius * fmath::cos(angle)};
  }

  // Binary search for the first server point at or after a position, wrapping round to the first of all.
  int successor(int position) {
    int lo = 0;
    int hi = size_;
    while (lo < hi) {
      int mid = (lo + hi) / 2;
      if (points_.get(mid) < position) {
        lo = mid + 1;
      } else {
        hi = mid;
      }
    }
    if (lo == size_) {
      lo = 0;  // past the last point: carry on round to the first
    }
    points_.pointer("found", lo);
    return lo;
  }

  // Add a server point, keeping the points in order. Returns where it went.
  int insert(int position, int server) {
    int i = size_;
    while (i > 0 && points_.peek(i - 1) > position) {
      points_.set(i, points_.peek(i - 1));  // shift the later points up to make room
      i--;
    }
    points_.set(i, position);
    size_++;
    auto [x, y] = at(position);
    int dot = circle_.add(x, y, names_[server], "diamond");
    circle_.group(dot, server);
    owner_.insert(owner_.begin() + i, server);
    dot_.insert(dot_.begin() + i, dot);
    return i;
  }

  // Move to the new point at `points_[i]` the keys between the point before it and itself.
  int take_over(int i) {
    if (size_ == 1) {
      return 0;
    }
    int server = owner_[i];
    int after = owner_[(i + 1) % size_];  // until now these keys went on to the next point
    if (after == server) {
      return 0;
    }
    int before = points_.peek((i + size_ - 1) % size_);
    int position = points_.peek(i);
    std::vector<int> moving;
    std::vector<int> staying;
    for (int k : held_[after]) {
      if (in_arc(key_position_[k], before, position)) {
        moving.push_back(k);
      } else {
        staying.push_back(k);
      }
    }
    if (moving.empty()) {
      return 0;
    }
    circle_.path("arc", arc(before, position), false, "active");
    std::string listed;
    for (int k : moving) {
      listed += (listed.empty() ? "" : ", ") + keys_[k];
    }
    t_->note(names_[server] + " takes the keys after " + std::to_string(before) + " up to " +
             std::to_string(position) + " from " + names_[after] + ": " + listed);
    for (int k : moving) {
      circle_.group(key_dot_[k], server);
      held_[server].push_back(k);
    }
    held_[after] = staying;
    load_.set(0, after, static_cast<int>(held_[after].size()));
    load_.set(0, server, static_cast<int>(held_[server].size()));
    circle_.path("arc", {});
    return static_cast<int>(moving.size());
  }

  // The stretch of the ring from one position clockwise to another.
  static std::vector<std::pair<double, double>> arc(int before, int position) {
    std::vector<std::pair<double, double>> stretch = {at(before)};
    while (before != position) {
      before = (before + 1) % kRing;
      stretch.push_back(at(before));
    }
    return stretch;
  }

  // Take the server point at `points_[i]` off the ring and close the gap.
  void remove(int i) {
    taken_[points_.peek(i)] = false;
    circle_.remove(dot_[i]);
    for (int j = i; j < size_ - 1; j++) {
      points_.set(j, points_.peek(j + 1));
    }
    size_--;
    points_.extent(size_, points_.size());
    owner_.erase(owner_.begin() + i);
    dot_.erase(dot_.begin() + i);
  }

  Tracer* t_;
  std::vector<std::string> names_;  // every server that may ever join: its number is its place in this list
  int replicas_;
  TracedPlane circle_;
  TracedArray points_;
  TracedGrid load_;
  int size_ = 0;                 // server points on the ring
  std::vector<int> owner_;
  std::vector<int> dot_;         // dot_[i] is the mark on the circle for points_[i]
  std::vector<bool> taken_;      // ring positions that hold a server point
  std::vector<bool> joined_;
  int servers_ = 0;
  std::vector<std::string> keys_;  // every key stored, in order of arrival
  std::vector<int> key_position_;
  std::vector<int> key_dot_;
  std::vector<std::vector<int>> held_;  // held_[s]: the keys server s holds, as numbers into `keys_`
};

void run(const Json& input, Tracer& t) {
  std::vector<std::string> names;
  for (const Json& name : input["servers"].as_array()) {
    names.push_back(name.as_string());
  }
  HashRing ring(t, names, static_cast<int>(input["replicas"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& what = operation[1].as_string();
    if (name == "join") {
      int servers = ring.servers();
      int moved = ring.join(static_cast<int>(std::find(names.begin(), names.end(), what) - names.begin()));
      if (servers > 0 && ring.servers() > servers && ring.key_count() > 0) {
        int modulo = ring.moved_by_modulo(servers, servers + 1);
        t.note(std::to_string(moved) + " of " + std::to_string(ring.key_count()) + " keys moved to " + what +
               ". Under hash mod servers, going from " + std::to_string(servers) + " to " +
               std::to_string(servers + 1) + " would move " + std::to_string(modulo) + " of them");
      }
    } else if (name == "leave") {
      int servers = ring.servers();
      int moved = ring.leave(static_cast<int>(std::find(names.begin(), names.end(), what) - names.begin()));
      if (ring.servers() < servers && ring.key_count() > 0) {
        int modulo = ring.moved_by_modulo(servers, servers - 1);
        t.note(std::to_string(moved) + " of " + std::to_string(ring.key_count()) + " keys moved off " + what +
               ". Under hash mod servers, going from " + std::to_string(servers) + " to " +
               std::to_string(servers - 1) + " would move " + std::to_string(modulo) + " of them");
      }
    } else if (name == "put" && ring.servers() > 0) {
      ring.put(what);
    } else if (name == "lookup" && ring.servers() > 0) {
      ring.lookup(what);
    }
  }
}

ALGOVIZ_TOPIC("hashing/consistent-hashing", run)

}  // namespace
