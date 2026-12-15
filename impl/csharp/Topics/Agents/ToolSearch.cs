// Tool search: an agent with a large catalogue of tools can put every tool definition in the
// context up front, or keep only a small search tool there, search the catalogue with the words of
// the task, and load the definitions of the best matches alone.
//
// No language model runs here. The task's own wording is used as the search query, where a real
// agent would write the query itself, and each task names the tool it needs so the result can be
// checked. The token counts are illustrative.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class ToolSearch
{
    public sealed record Tool(string Name, string Description, int Tokens);

    public sealed record Task(string Query, string Needs);

    /// <summary>The distinct words of a text in order of first appearance, without the ignored ones.</summary>
    public static List<string> Terms(string text, List<string> ignore)
    {
        var found = new List<string>();
        foreach (string word in text.Replace('_', ' ').Split(' '))
        {
            if (word.Length > 0 && !ignore.Contains(word) && !found.Contains(word))
            {
                found.Add(word);
            }
        }
        return found;
    }

    /// <summary>The query's words that also appear in the tool's name or description.</summary>
    public static List<string> SharedTerms(List<string> query, List<string> tool) =>
        query.Where(tool.Contains).ToList();

    /// <summary>The topK tools with the highest scores above zero, earlier tool first among equals.</summary>
    public static List<int> BestMatches(List<int> scores, int topK)
    {
        var order = new List<int>();
        for (int tool = 0; tool < scores.Count; tool++)
        {
            int at = order.Count;
            while (at > 0 && scores[order[at - 1]] < scores[tool])
            {
                at--;
            }
            order.Insert(at, tool);
        }
        return order.Take(topK).Where(tool => scores[tool] > 0).ToList();
    }

    /// <summary>Serve every task both ways. Return the context tokens spent on tool definitions with every
    /// tool loaded up front, the tokens spent with tool search, and how many tasks got the tool they need.</summary>
    public static (int UpFront, int Search, int Served) Compare(List<Tool> tools, List<Task> tasks, List<string> ignore,
        int topK, int searchTool, Tracer t)
    {
        List<string> names = tools.Select(tool => tool.Name).ToList();
        List<string> numbers = Enumerable.Range(1, tasks.Count).Select(k => $"task {k}").ToList();
        TracedGrid catalogue = t.Table("catalogue", names, ["tokens", .. numbers]);
        TracedGrid spent = t.Table("context tokens", ["all tools up front", "tool search"], numbers);
        TracedPlot chart = t.Plot("tokens per task", ["all tools up front", "tool search"], "task", "context tokens");
        int upFront = 0;
        for (int k = 0; k < tools.Count; k++)
        {
            catalogue.Set(k, 0, tools[k].Tokens);
            upFront += tools[k].Tokens;
        }
        t.Set("all definitions", upFront);

        int totalUpFront = 0;
        int totalSearch = 0;
        int served = 0;
        for (int c = 0; c < tasks.Count; c++)
        {
            Task task = tasks[c];
            t.Set("task", task.Query);
            List<string> query = Terms(task.Query, ignore);
            var scores = new List<int>();
            for (int k = 0; k < tools.Count; k++)
            {
                Tool tool = tools[k];
                t.Set("tool", tool.Name + ": " + tool.Description);
                List<string> shared = SharedTerms(query, Terms(tool.Name + " " + tool.Description, ignore));
                t.Set("shared words", shared.Count > 0 ? string.Join(" ", shared) : "none");
                scores.Add(shared.Count);
                catalogue.Set(k, c + 1, shared.Count);
            }

            List<int> loaded = BestMatches(scores, topK);
            int needed = names.IndexOf(task.Needs);
            int cost = searchTool;
            foreach (int k in loaded)
            {
                cost += tools[k].Tokens;
                catalogue.Mark(k, c + 1, k == needed ? "target" : "done");
            }
            if (loaded.Contains(needed))
            {
                served++;
            }
            else
            {
                catalogue.Mark(needed, c + 1, "rejected");
                if (loaded.Count > 0)
                {
                    t.Note($"Task {c + 1} needs {task.Needs}, but other tools share more words with the task: "
                        + "the wrong definitions are loaded");
                }
                else
                {
                    t.Note($"Task {c + 1} needs {task.Needs}, but its description shares no word with the task: "
                        + "nothing is loaded");
                }
            }
            spent.Set(0, c, upFront);
            spent.Set(1, c, cost);
            chart.Add("all tools up front", c + 1, upFront);
            chart.Add("tool search", c + 1, cost);
            totalUpFront += upFront;
            totalSearch += cost;
        }
        t.Set("tool", null);
        t.Set("shared words", null);
        t.Set("tokens up front", totalUpFront);
        t.Set("tokens with search", totalSearch);
        t.Set("right tool loaded", $"{served} of {tasks.Count} tasks");
        return (totalUpFront, totalSearch, served);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Right tool, loaded");
        t.Legend("done", "Loaded");
        t.Legend("rejected", "Right tool, missed");
        List<Tool> tools = input.GetProperty("tools").EnumerateArray()
            .Select(item => new Tool(item.GetProperty("name").GetString()!, item.GetProperty("description").GetString()!,
                item.GetProperty("tokens").GetInt32()))
            .ToList();
        List<Task> tasks = input.GetProperty("tasks").EnumerateArray()
            .Select(item => new Task(item.GetProperty("query").GetString()!, item.GetProperty("needs").GetString()!))
            .ToList();
        List<string> ignore = input.GetProperty("ignore").EnumerateArray().Select(word => word.GetString()!).ToList();
        Compare(tools, tasks, ignore, input.GetProperty("top_k").GetInt32(),
            input.GetProperty("search_tool_tokens").GetInt32(), t);
    }
}
