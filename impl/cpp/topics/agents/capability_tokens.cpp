// Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
// caveats and one signature. The service signs the identifier with a root key only it knows, and each
// caveat added after that is signed with the previous signature as the key. Anyone holding a token can
// add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
// would need the signature from before it, which the token no longer carries. To check a request the
// service recomputes the chain from its root key, compares the result with the token's signature, and
// then requires every caveat to hold.
//
// The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
// message authentication code: the chaining is the real mechanism, the hash is not.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int CHAIN = 0, SERVICE = 1, CHECK = 2;  // the columns of the token table

std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (char ch : text) {
    h ^= static_cast<std::uint32_t>(static_cast<unsigned char>(ch));
    h *= 16777619u;
  }
  return h;
}

// The stand-in for HMAC(key, message).
std::uint32_t mac(std::uint32_t key, const std::string& message) {
  char hex[9];
  std::snprintf(hex, sizeof hex, "%08x", key);
  return fnv1a(std::string(hex) + ":" + message);
}

// A signature folded to four hex digits for display.
std::string short_form(std::uint32_t signature) {
  char hex[5];
  std::snprintf(hex, sizeof hex, "%04x", (signature >> 16) ^ (signature & 0xFFFFu));
  return hex;
}

struct Request {
  std::string op;
  std::string path;
  int time;
  int drop;  // the caveat the holder removes before presenting the token, or -1
};

// Does the request satisfy the caveat? A caveat the service does not understand fails.
bool holds(const std::string& caveat, const Request& request) {
  std::size_t space = caveat.find(' ');
  std::string kind = caveat.substr(0, space);
  std::string value = space == std::string::npos ? "" : caveat.substr(space + 1);
  if (kind == "path") return request.path.compare(0, value.size(), value) == 0;
  if (kind == "op") return request.op == value;
  if (kind == "expires") return request.time < std::stoi(value);
  return false;
}

class Token {
 public:
  // The service mints a token: the identifier, signed with the root key. Row 0 of the table is the
  // identifier and row k + 1 caveat k.
  Token(TracedGrid& table, std::uint32_t root_key, const std::string& identifier, Tracer& t)
      : table_(table), identifier_(identifier), signature_(mac(root_key, identifier)) {
    int row = table.add_row("id " + identifier);
    table.set_text(row, CHAIN, short_form(signature_));
    t.note("The service signs the identifier " + identifier + " with its root key");
  }

  // Add a caveat, signed with the current signature as the key. No root key is needed.
  void attenuate(const std::string& caveat) {
    signature_ = mac(signature_, caveat);
    caveats_.push_back(caveat);
    int row = table_.add_row(caveat);
    table_.set_text(row, CHAIN, short_form(signature_));
  }

  TracedGrid& table() { return table_; }
  const std::string& identifier() const { return identifier_; }
  const std::vector<std::string>& caveats() const { return caveats_; }
  std::uint32_t signature() const { return signature_; }

 private:
  TracedGrid& table_;
  std::string identifier_;
  std::vector<std::string> caveats_;
  std::uint32_t signature_;
};

// The service recomputes the chain over the caveats presented (all but the dropped one) and compares it
// with the signature, then checks each caveat against the request.
bool verify(Token& token, std::uint32_t root_key, const Request& request, Tracer& t) {
  TracedGrid& table = token.table();
  const std::vector<std::string>& caveats = token.caveats();
  int n = static_cast<int>(caveats.size());
  std::uint32_t expected = mac(root_key, token.identifier());
  table.set_text(0, SERVICE, short_form(expected));
  int last = 0;
  for (int k = 0; k < n; k++) {
    if (k == request.drop) {
      table.clear(k + 1, SERVICE);
      table.set_text(k + 1, CHECK, "removed");
      table.mark(k + 1, CHECK, "rejected");
      continue;
    }
    expected = mac(expected, caveats[static_cast<std::size_t>(k)]);
    table.set_text(k + 1, SERVICE, short_form(expected));
    last = k + 1;
  }
  if (expected != token.signature()) {
    table.mark(last, SERVICE, "rejected");
    for (int k = 0; k < n; k++) {
      if (k != request.drop) {  // no caveat is looked at
        table.clear(k + 1, CHECK);
        table.mark(k + 1, CHECK, "idle");
      }
    }
    t.note("The service's chain ends in " + short_form(expected) + " but the token carries " +
           short_form(token.signature()) + ": the caveats have been altered, so the request is denied");
    return false;
  }
  table.mark(last, SERVICE, "done");
  std::vector<std::string> failed;
  for (int k = 0; k < n; k++) {
    const std::string& caveat = caveats[static_cast<std::size_t>(k)];
    if (holds(caveat, request)) {
      table.set_text(k + 1, CHECK, "holds");
      table.mark(k + 1, CHECK, "done");
    } else {
      table.set_text(k + 1, CHECK, "fails");
      table.mark(k + 1, CHECK, "rejected");
      failed.push_back("'" + caveat + "'");
    }
  }
  if (failed.empty()) {
    t.note("The signature matches and every caveat holds: allowed");
  } else {
    std::string list;
    for (std::size_t i = 0; i < failed.size(); i++) list += (i == 0 ? "" : " and ") + failed[i];
    t.note("The signature matches, but " + list + (failed.size() == 1 ? " fails" : " fail") + ": denied");
  }
  return failed.empty();
}

// Mint a token, attenuate it with the caveats in order, and check each request. A request may present
// the token with one caveat removed. Return whether each was allowed.
std::vector<bool> capability(std::uint32_t root_key, const std::string& identifier,
                             const std::vector<std::string>& caveats, const std::vector<std::string>& added_by,
                             const std::vector<Request>& requests, Tracer& t) {
  TracedGrid table = t.table("token", std::vector<std::string>{}, {"chain", "service", "check"});
  Token token(table, root_key, identifier, t);
  std::string holder = "service";
  for (std::size_t k = 0; k < caveats.size(); k++) {
    if (added_by[k] != holder) {
      holder = added_by[k];
      t.note("The token passes to the " + holder + ", which can add caveats with the signature alone");
    }
    token.attenuate(caveats[k]);
  }
  t.set("signature", short_form(token.signature()));
  std::vector<bool> results;
  for (const Request& request : requests) {
    t.set("request", request.op + " " + request.path + " at " + std::to_string(request.time));
    if (request.drop >= 0) {
      t.note("The holder deletes the caveat '" + caveats[static_cast<std::size_t>(request.drop)] +
             "' and presents the rest with the same signature");
    }
    results.push_back(verify(token, root_key, request, t));
  }
  return results;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Holds");
  t.legend("rejected", "Fails");
  std::vector<std::string> caveats;
  std::vector<std::string> added_by;
  for (const Json& c : input["caveats"].as_array()) {
    caveats.push_back(c["caveat"].as_string());
    added_by.push_back(c["by"].as_string());
  }
  std::vector<Request> requests;
  for (const Json& r : input["requests"].as_array()) {
    requests.push_back({r["op"].as_string(), r["path"].as_string(), static_cast<int>(r["time"].as_int()),
                        r.contains("drop") ? static_cast<int>(r["drop"].as_int()) : -1});
  }
  capability(static_cast<std::uint32_t>(input["root_key"].as_int()), input["id"].as_string(), caveats, added_by,
             requests, t);
}

ALGOVIZ_TOPIC("agents/capability-tokens", run)

}  // namespace
