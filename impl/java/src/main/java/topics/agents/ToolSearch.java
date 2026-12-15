// Tool search: an agent with a large catalogue of tools can put every tool definition in the
// context up front, or keep only a small search tool there, search the catalogue with the words of
// the task, and load the definitions of the best matches alone.
//
// No language model runs here. The task's own wording is used as the search query, where a real
// agent would write the query itself, and each task names the tool it needs so the result can be
// checked. The token counts are illustrative.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ToolSearch {
    private ToolSearch() {}

    public record Tool(String name, String description, int tokens) {}

    public record Task(String query, String needs) {}

    /**
     * The context tokens spent on tool definitions with every tool loaded up front, the tokens
     * spent with tool search, and how many tasks got the tool they need.
     */
    public record Result(int upFront, int search, int served) {}

    /** The distinct words of a text in order of first appearance, without the ignored ones. */
    public static List<String> terms(String text, List<String> ignore) {
        List<String> found = new ArrayList<>();
        for (String word : text.replace('_', ' ').split(" ")) {
            if (!word.isEmpty() && !ignore.contains(word) && !found.contains(word)) {
                found.add(word);
            }
        }
        return found;
    }

    /** The query's words that also appear in the tool's name or description. */
    public static List<String> sharedTerms(List<String> query, List<String> tool) {
        List<String> shared = new ArrayList<>();
        for (String word : query) {
            if (tool.contains(word)) {
                shared.add(word);
            }
        }
        return shared;
    }

    /** The topK tools with the highest scores above zero, earlier tool first among equals. */
    public static List<Integer> bestMatches(List<Integer> scores, int topK) {
        List<Integer> order = new ArrayList<>();
        for (int tool = 0; tool < scores.size(); tool++) {
            int at = order.size();
            while (at > 0 && scores.get(order.get(at - 1)) < scores.get(tool)) {
                at--;
            }
            order.add(at, tool);
        }
        List<Integer> best = new ArrayList<>();
        for (int k = 0; k < order.size() && k < topK; k++) {
            if (scores.get(order.get(k)) > 0) {
                best.add(order.get(k));
            }
        }
        return best;
    }

    /** Serve every task both ways: with every definition up front, and with tool search. */
    public static Result compare(List<Tool> tools, List<Task> tasks, List<String> ignore, int topK,
            int searchTool, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Tool tool : tools) {
            names.add(tool.name());
        }
        List<String> numbers = new ArrayList<>();
        for (int k = 0; k < tasks.size(); k++) {
            numbers.add("task " + (k + 1));
        }
        List<String> columns = new ArrayList<>();
        columns.add("tokens");
        columns.addAll(numbers);
        TracedGrid catalogue = t.table("catalogue", names, columns);
        TracedGrid spent = t.table("context tokens", List.of("all tools up front", "tool search"), numbers);
        TracedPlot chart = t.plot("tokens per task", List.of("all tools up front", "tool search"), "task", "context tokens");
        int upFront = 0;
        for (int k = 0; k < tools.size(); k++) {
            catalogue.set(k, 0, tools.get(k).tokens());
            upFront += tools.get(k).tokens();
        }
        t.set("all definitions", upFront);

        int totalUpFront = 0;
        int totalSearch = 0;
        int served = 0;
        for (int c = 0; c < tasks.size(); c++) {
            Task task = tasks.get(c);
            t.set("task", task.query());
            List<String> query = terms(task.query(), ignore);
            List<Integer> scores = new ArrayList<>();
            for (int k = 0; k < tools.size(); k++) {
                Tool tool = tools.get(k);
                t.set("tool", tool.name() + ": " + tool.description());
                List<String> shared = sharedTerms(query, terms(tool.name() + " " + tool.description(), ignore));
                t.set("shared words", shared.isEmpty() ? "none" : String.join(" ", shared));
                scores.add(shared.size());
                catalogue.set(k, c + 1, shared.size());
            }

            List<Integer> loaded = bestMatches(scores, topK);
            int needed = names.indexOf(task.needs());
            int cost = searchTool; // the definition of the search tool itself
            for (int k : loaded) {
                cost += tools.get(k).tokens();
                catalogue.mark(k, c + 1, k == needed ? "target" : "done");
            }
            if (loaded.contains(needed)) {
                served++;
            } else {
                catalogue.mark(needed, c + 1, "rejected");
                if (!loaded.isEmpty()) {
                    t.note("Task " + (c + 1) + " needs " + task.needs() + ", but other tools share more words with the task: "
                            + "the wrong definitions are loaded");
                } else {
                    t.note("Task " + (c + 1) + " needs " + task.needs() + ", but its description shares no word with the task: "
                            + "nothing is loaded");
                }
            }
            spent.set(0, c, upFront);
            spent.set(1, c, cost);
            chart.add("all tools up front", c + 1, upFront);
            chart.add("tool search", c + 1, cost);
            totalUpFront += upFront;
            totalSearch += cost;
        }
        t.set("tool", null);
        t.set("shared words", null);
        t.set("tokens up front", totalUpFront);
        t.set("tokens with search", totalSearch);
        t.set("right tool loaded", served + " of " + tasks.size() + " tasks");
        return new Result(totalUpFront, totalSearch, served);
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Right tool, loaded");
        t.legend("done", "Loaded");
        t.legend("rejected", "Right tool, missed");
        List<Tool> tools = new ArrayList<>();
        for (Json item : input.get("tools").asList()) {
            tools.add(new Tool(item.get("name").asString(), item.get("description").asString(), item.get("tokens").asInt()));
        }
        List<Task> tasks = new ArrayList<>();
        for (Json item : input.get("tasks").asList()) {
            tasks.add(new Task(item.get("query").asString(), item.get("needs").asString()));
        }
        List<String> ignore = new ArrayList<>();
        for (Json word : input.get("ignore").asList()) {
            ignore.add(word.asString());
        }
        compare(tools, tasks, ignore, input.get("top_k").asInt(), input.get("search_tool_tokens").asInt(), t);
    }
}
