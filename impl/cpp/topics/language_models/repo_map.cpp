// Repo map: choose which files of a repository to outline for the model. Files are nodes and an
// edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
// along the references that keeps restarting at the files in the conversation, then take outlines in
// rank order until the token budget is full.
//
// No language model runs here. The graph and the outlines are scripted, and a token is a word.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double kDamping = 0.85;      // the share of a file's rank that follows its references; the rest restarts
constexpr double kTolerance = 0.0001;  // stop when a round changes the ranks by less than this in total
constexpr int kMaxRounds = 100;
constexpr int kShownRounds = 2;      // rounds recorded in full before the trace skips ahead
constexpr double kChatWeight = 50.0;  // extra restart weight for a file in the conversation; every file has 1 to begin with

struct Conversation {
  std::string name;
  std::vector<int> files;
};

// Tokens of an outline, counting a token as a word.
int count_words(const std::string& text) {
  int words = 0;
  bool inside = false;
  for (char ch : text) {
    if (ch == ' ') {
      inside = false;
    } else if (!inside) {
      inside = true;
      words++;
    }
  }
  return words;
}

// Where the walk restarts: mostly at the conversation's files, evenly everywhere without any.
std::vector<double> restart_weights(int n, const std::vector<int>& conversation) {
  std::vector<double> weight(static_cast<std::size_t>(n), 1.0);
  for (int f : conversation) {
    weight[static_cast<std::size_t>(f)] += kChatWeight;
  }
  double total = 0.0;
  for (double w : weight) {
    total += w;
  }
  for (double& w : weight) {
    w = w / total;
  }
  return weight;
}

// Rank every file. The ranks are positive and add up to 1.
std::vector<double> personalised_pagerank(TracedGraph& g, const std::vector<double>& restart, Tracer& t) {
  int n = g.size();
  std::vector<std::vector<int>> links(static_cast<std::size_t>(n));  // the files each file refers to
  for (const Edge& edge : g.edges()) {
    links[static_cast<std::size_t>(edge.u)].push_back(edge.v);
  }
  std::vector<double> rank = restart;
  for (int u = 0; u < n; u++) {
    g.set_value(u, rank[static_cast<std::size_t>(u)]);
  }
  int rounds = 0;
  double change = 1.0;
  while (change >= kTolerance && rounds < kMaxRounds) {
    rounds++;
    if (rounds == kShownRounds + 1) {
      t.note("Each round moves less than the one before. The trace skips ahead to the round where the ranks settle");
      t.pause();
    }
    double stranded = 0.0;  // rank held by files that refer to nothing
    for (std::size_t u = 0; u < links.size(); u++) {
      if (links[u].empty()) {
        stranded += rank[u];
      }
    }
    std::vector<double> new_rank(static_cast<std::size_t>(n));
    for (std::size_t v = 0; v < new_rank.size(); v++) {
      new_rank[v] = (1.0 - kDamping) * restart[v] + kDamping * stranded * restart[v];
    }
    for (std::size_t u = 0; u < links.size(); u++) {
      if (!links[u].empty()) {
        double gift = kDamping * rank[u] / static_cast<double>(links[u].size());
        for (int v : links[u]) {
          new_rank[static_cast<std::size_t>(v)] += gift;
        }
      }
    }
    change = 0.0;
    for (int u = 0; u < n; u++) {
      std::size_t at = static_cast<std::size_t>(u);
      change += std::fabs(new_rank[at] - rank[at]);
      rank[at] = new_rank[at];
      g.set_value(u, rank[at]);
    }
  }
  t.resume();
  if (rounds > kShownRounds) {
    for (int u = 0; u < n; u++) {
      g.set_value(u, rank[static_cast<std::size_t>(u)]);
    }
  }
  return rank;
}

// The files from highest rank to lowest, earlier file first among equals.
std::vector<int> by_rank(const std::vector<double>& rank) {
  std::vector<int> order;
  for (int f = 0; f < static_cast<int>(rank.size()); f++) {
    std::size_t at = order.size();
    while (at > 0 && rank[static_cast<std::size_t>(order[at - 1])] < rank[static_cast<std::size_t>(f)]) {
      at--;
    }
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(at), f);
  }
  return order;
}

// For each conversation in turn, the files whose outlines go in the map, best first.
std::vector<std::vector<int>> build_maps(TracedGraph& g, const std::vector<std::string>& outlines, int budget,
                                         const std::vector<Conversation>& conversations, Tracer& t) {
  int n = g.size();
  std::vector<int> tokens;
  for (const std::string& outline : outlines) {
    tokens.push_back(count_words(outline));
  }
  std::vector<std::string> labels;
  for (int f = 0; f < n; f++) {
    labels.push_back(g.label(f));
  }
  std::vector<std::string> names;
  for (const Conversation& conversation : conversations) {
    names.push_back(conversation.name);
  }
  TracedGrid ranks = t.table("rank in thousandths", labels, names);
  TracedGrid repo_map = t.table("repo map", {}, {"conversation", "tokens", "total"});
  t.set("token budget", budget);
  std::vector<std::vector<int>> maps;
  for (int c = 0; c < static_cast<int>(conversations.size()); c++) {
    const Conversation& conversation = conversations[static_cast<std::size_t>(c)];
    const std::vector<int>& files = conversation.files;
    if (c > 0) {
      for (int f = 0; f < n; f++) {
        g.mark_node(f, "idle");
      }
    }
    t.set("conversation", conversation.name);
    for (int f : files) {
      g.mark_node(f, "target");
      ranks.mark(f, c, "target");
    }
    std::vector<double> rank = personalised_pagerank(g, restart_weights(n, files), t);
    for (int f = 0; f < n; f++) {
      ranks.set(f, c, static_cast<int>(rank[static_cast<std::size_t>(f)] * 1000.0 + 0.5));
    }

    // Take outlines in rank order until the next one does not fit.
    std::vector<int> chosen;
    int used = 0;
    for (int f : by_rank(rank)) {
      if (std::find(files.begin(), files.end(), f) != files.end()) {
        continue;  // the model already has the whole file
      }
      int cost = tokens[static_cast<std::size_t>(f)];
      if (used + cost > budget) {
        g.mark_node(f, "rejected");
        ranks.mark(f, c, "rejected");
        t.note(g.label(f) + " is next by rank, but its " + std::to_string(cost) +
               " tokens would take the map past the budget of " + std::to_string(budget) + ": the map is full at " +
               std::to_string(used));
        break;
      }
      used += cost;
      chosen.push_back(f);
      g.mark_node(f, "done");
      ranks.mark(f, c, "done");
      int row = repo_map.add_row(outlines[static_cast<std::size_t>(f)]);
      repo_map.set(row, 0, c + 1);
      repo_map.set(row, 1, cost);
      repo_map.set(row, 2, used);
    }
    t.set("map tokens", used);
    maps.push_back(chosen);
  }
  return maps;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "In the conversation");
  t.legend("done", "In the map");
  t.legend("rejected", "Does not fit");
  TracedGraph g = t.graph("repo", input["graph"]);
  std::vector<std::string> outlines;
  for (const Json& outline : input["outlines"].as_array()) {
    outlines.push_back(outline.as_string());
  }
  std::vector<Conversation> conversations;
  for (const Json& item : input["conversations"].as_array()) {
    conversations.push_back({item["name"].as_string(), item["files"].as_int_vector()});
  }
  build_maps(g, outlines, static_cast<int>(input["budget"].as_int()), conversations, t);
}

ALGOVIZ_TOPIC("language-models/repo-map", run)

}  // namespace
