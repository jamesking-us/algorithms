// Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
// and belongs to the server with the highest score. When a server leaves, only its own keys move,
// each to its runner-up; when one joins, it takes only the keys on which it now scores highest.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A 32-bit number computed from every letter of the text, then scrambled so that texts
// differing in one letter get unrelated numbers.
std::uint32_t hash_of(const std::string& text) {
  std::uint32_t h = 0;
  for (char letter : text) {
    h = h * 37 + static_cast<unsigned char>(letter);  // unsigned arithmetic keeps 32 bits
  }
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return h;
}

// The weight of a key on a server: a hash of the two names together, from 0 to 999.
int score(const std::string& key, const std::string& server) {
  return static_cast<int>(hash_of(key + "@" + server) % 1000);
}

class Rendezvous {
 public:
  Rendezvous(Tracer& t, std::vector<std::string> servers, std::vector<std::string> keys)
      : t_(&t),
        servers_(std::move(servers)),
        keys_(std::move(keys)),
        scores_(t.table("scores", keys_, servers_)),
        holders_(t.buckets("servers", static_cast<int>(servers_.size()), servers_)),
        up_(servers_.size(), false),
        left_(servers_.size(), false),
        owner_(keys_.size(), -1) {}

  // Score key k on every server that is up and give it to the highest. Ties go to the earlier server.
  int place(int k) {
    int best = -1;
    int best_score = -1;
    for (int s = 0; s < server_count(); s++) {
      if (up_[s]) {
        int value = score(keys_[k], servers_[s]);
        scores_.set(k, s, value);
        if (value > best_score) {
          best = s;
          best_score = value;
        }
      }
    }
    assign(k, best);
    return best;
  }

  // Take a server away. Each of its keys goes to the best of the servers still up, read from
  // the scores already known; no other key moves. Return how many keys moved.
  int leave(int s) {
    up_[s] = false;
    left_[s] = true;
    for (int k = 0; k < key_count(); k++) {
      scores_.mark(k, s, "rejected");
    }
    int moved = 0;
    for (int k = 0; k < key_count(); k++) {
      if (owner_[k] != s) {
        continue;
      }
      int best = -1;
      int best_score = -1;
      for (int other = 0; other < server_count(); other++) {
        if (up_[other]) {
          int value = scores_.get(k, other);
          if (value > best_score) {
            best = other;
            best_score = value;
          }
        }
      }
      assign(k, best);
      moved++;
    }
    return moved;
  }

  // Bring a server up. It scores every key, and takes a key only where it beats the key's
  // present owner. Return how many keys moved.
  int join(int s) {
    up_[s] = true;
    int moved = 0;
    for (int k = 0; k < key_count(); k++) {
      if (left_[s]) {
        scores_.mark(k, s, "idle");
      }
      int value = score(keys_[k], servers_[s]);
      scores_.set(k, s, value);
      int current = scores_.get(k, owner_[k]);
      if (value > current || (value == current && s < owner_[k])) {
        assign(k, s);
        moved++;
      }
    }
    left_[s] = false;
    return moved;
  }

  // Find a key's server as a client would: the highest score among the servers that are up.
  int lookup(int k) {
    int best = -1;
    int best_score = -1;
    for (int s = 0; s < server_count(); s++) {
      if (up_[s]) {
        int value = scores_.get(k, s);
        if (value > best_score) {
          best = s;
          best_score = value;
        }
      }
    }
    t_->note(keys_[k] + " scores " + std::to_string(best_score) + " on " + servers_[best] +
             ", higher than on any other server that is up");
    return best;
  }

  int count_up() const { return static_cast<int>(std::count(up_.begin(), up_.end(), true)); }

  // How many keys would change server under `hash mod servers` when the number of servers changes.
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

  void bring_up(int s) { up_[s] = true; }
  bool is_up(int s) const { return up_[s]; }
  int key_count() const { return static_cast<int>(keys_.size()); }
  int server_count() const { return static_cast<int>(servers_.size()); }

 private:
  // Move key k to server s: out of its old server's list, into the new one's.
  void assign(int k, int s) {
    int old = owner_[k];
    if (old >= 0) {
      if (up_[old]) {
        scores_.mark(k, old, "idle");  // a server that has gone keeps its column struck out
      }
      for (int i = 0; i < holders_.size(old); i++) {
        if (holders_.peek_key(old, i) == k) {
          holders_.remove(old, i);
          break;
        }
      }
    }
    owner_[k] = s;
    scores_.mark(k, s, "done");
    holders_.put(s, k, keys_[k]);
  }

  Tracer* t_;
  std::vector<std::string> servers_;  // every server that may ever be up: its number is its place here
  std::vector<std::string> keys_;
  TracedGrid scores_;
  TracedBuckets holders_;
  std::vector<bool> up_;
  std::vector<bool> left_;  // has left at some time, so its column is struck out
  std::vector<int> owner_;
};

int index_of(const std::vector<std::string>& names, const std::string& name) {
  return static_cast<int>(std::find(names.begin(), names.end(), name) - names.begin());
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Highest score: owner");
  t.legend("rejected", "Server gone");
  std::vector<std::string> servers;
  for (const Json& name : input["servers"].as_array()) {
    servers.push_back(name.as_string());
  }
  std::vector<std::string> keys;
  for (const Json& key : input["keys"].as_array()) {
    keys.push_back(key.as_string());
  }
  Rendezvous hrw(t, servers, keys);
  for (const Json& name : input["up"].as_array()) {
    hrw.bring_up(index_of(servers, name.as_string()));
  }
  for (int k = 0; k < hrw.key_count(); k++) {
    hrw.place(k);
  }
  std::string count = std::to_string(keys.size());
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& op = operation[0].as_string();
    const std::string& what = operation[1].as_string();
    int before = hrw.count_up();
    if (op == "leave" && hrw.is_up(index_of(servers, what)) && before > 1) {
      int moved = hrw.leave(index_of(servers, what));
      int modulo = hrw.moved_by_modulo(before, before - 1);
      t.note(std::to_string(moved) + " of " + count + " keys moved off " + what +
             ". Under hash mod servers, going from " + std::to_string(before) + " to " + std::to_string(before - 1) +
             " would move " + std::to_string(modulo));
    } else if (op == "join" && !hrw.is_up(index_of(servers, what))) {
      int moved = hrw.join(index_of(servers, what));
      int modulo = hrw.moved_by_modulo(before, before + 1);
      t.note(std::to_string(moved) + " of " + count + " keys moved to " + what +
             ". Under hash mod servers, going from " + std::to_string(before) + " to " + std::to_string(before + 1) +
             " would move " + std::to_string(modulo));
    } else if (op == "lookup") {
      hrw.lookup(index_of(keys, what));
    }
  }
}

ALGOVIZ_TOPIC("systems/rendezvous-hashing", run)

}  // namespace
