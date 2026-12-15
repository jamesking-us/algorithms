// Routing: classify each incoming request and send it to the handler that specialises in its kind. The
// classifier here is a stand-in for a model: it counts how many of the request's words are on each
// route's keyword list, picks the highest count, and falls back to a default route when no count
// reaches a threshold. Costs are illustrative.
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int ROUTER = 0;  // node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default

using Words = std::vector<std::string>;

struct Routed {
  std::vector<int> chosen;  // the node chosen for each request
  int cost;
};

Words split(const std::string& text) {
  Words words;
  std::istringstream in(text);
  std::string word;
  while (in >> word) words.push_back(word);
  return words;
}

// How many of the words are keywords of a route. This is the whole of the stand-in classifier.
int keyword_score(const Words& words, const Words& keywords) {
  int score = 0;
  for (const std::string& word : words) {
    if (std::find(keywords.begin(), keywords.end(), word) != keywords.end()) score++;
  }
  return score;
}

// Route every request. keywords[r] belongs to route node r + 1, costs[v] is what the handler at node v
// charges for one request, and expected[i] is the node request i was meant for.
Routed route_requests(TracedGraph& g, TracedGrid& scores, Tracer& t, const std::vector<Words>& keywords,
                      const std::vector<int>& costs, int min_score, const Words& requests,
                      const std::vector<int>& expected) {
  const int m = static_cast<int>(keywords.size());
  const int fallback = m + 1;
  const int count = static_cast<int>(requests.size());
  std::vector<int> handled(m + 2, 0);
  std::vector<int> chosen;
  int cost = 0;
  int wrong = 0;
  int last = -1;
  for (int i = 0; i < count; i++) {
    if (last >= 0) g.mark_node(last, "visited");
    const int row = scores.add_row(requests[i]);
    const Words words = split(requests[i]);
    int best = fallback;
    int best_score = 0;
    for (int r = 0; r < m; r++) {
      g.inspect(ROUTER, r + 1);
      const int score = keyword_score(words, keywords[r]);
      scores.set(row, r, score);
      if (score > best_score) {  // a tie stays with the earlier route
        best_score = score;
        best = r + 1;
      }
    }
    if (best_score < min_score) best = fallback;  // too little evidence for any route
    g.mark_edge(ROUTER, best, "path");
    g.mark_node(best, "active");
    scores.mark(row, best - 1, "path");
    handled[best]++;
    g.set_value(best, handled[best]);
    cost += costs[best];
    t.set("cost", cost);
    if (best != expected[i]) {
      wrong++;
      scores.mark(row, best - 1, "rejected");
      t.note("Misrouted: this request was meant for " + g.label(expected[i]) + ", but the count sends it to " +
             g.label(best));
    }
    chosen.push_back(best);
    last = best;
  }
  int dearest = 0;
  for (int v = 1; v <= m + 1; v++) dearest = std::max(dearest, costs[v]);
  t.note(std::to_string(count - wrong) + " of " + std::to_string(count) +
         " requests reached the handler they were meant for. The cost is " + std::to_string(cost) +
         "; sending every request to the dearest handler would cost " + std::to_string(count * dearest));
  return {chosen, cost};
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Chosen route");
  t.legend("active", "Handling");
  t.legend("visited", "Has handled");
  t.legend("rejected", "Misrouted");
  TracedGraph g = t.graph("routes", input["graph"]);
  std::vector<std::string> columns;
  for (int v = 1; v < g.size(); v++) columns.push_back(g.label(v));
  TracedGrid scores = t.table("scores", {}, columns);
  std::vector<Words> keywords;
  for (const Json& list : input["keywords"].as_array()) {
    Words words;
    for (const Json& word : list.as_array()) words.push_back(word.as_string());
    keywords.push_back(words);
  }
  Words requests;
  std::vector<int> expected;
  for (const Json& request : input["requests"].as_array()) {
    requests.push_back(request["text"].as_string());
    expected.push_back(static_cast<int>(request["expected"].as_int()));
  }
  route_requests(g, scores, t, keywords, input["costs"].as_int_vector(), static_cast<int>(input["min_score"].as_int()),
                 requests, expected);
}

ALGOVIZ_TOPIC("agents/routing", run)

}  // namespace
