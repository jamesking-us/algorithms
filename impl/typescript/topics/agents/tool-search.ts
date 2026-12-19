// Tool search: an agent with a large catalogue of tools can put every tool definition in the
// context up front, or keep only a small search tool there, search the catalogue with the words of
// the task, and load the definitions of the best matches alone.
//
// No language model runs here. The task's own wording is used as the search query, where a real
// agent would write the query itself, and each task names the tool it needs so the result can be
// checked. The token counts are illustrative.
import type { Tracer } from '#algoviz';

/** The distinct words of a text in order of first appearance, without the ignored ones. */
function terms(text: string, ignore: string[]): string[] {
  const found: string[] = [];
  for (const word of text.replaceAll('_', ' ').split(' ')) {
    if (word !== '' && !ignore.includes(word) && !found.includes(word)) {
      found.push(word);
    }
  }
  return found;
}

/** The query's words that also appear in the tool's name or description. */
function sharedTerms(query: string[], tool: string[]): string[] {
  return query.filter((word) => tool.includes(word));
}

/** The `topK` tools with the highest scores above zero, earlier tool first among equals. */
function bestMatches(scores: number[], topK: number): number[] {
  const order: number[] = [];
  for (let tool = 0; tool < scores.length; tool++) {
    let at = order.length;
    while (at > 0 && scores[order[at - 1]] < scores[tool]) {
      at -= 1;
    }
    order.splice(at, 0, tool);
  }
  return order.slice(0, topK).filter((tool) => scores[tool] > 0);
}

interface Tool {
  name: string;
  description: string;
  tokens: number;
}

interface Task {
  query: string;
  needs: string;
}

interface Input {
  tools: Tool[];
  tasks: Task[];
  ignore: string[];
  top_k: number;
  search_tool_tokens: number;
}

/** Serve every task both ways. Return the context tokens spent on tool definitions with every
 * tool loaded up front, the tokens spent with tool search, and how many tasks got the tool they need. */
function compare(input: Input, t: Tracer): [number, number, number] {
  const tools = input.tools;
  const tasks = input.tasks;
  const ignore = input.ignore;
  const topK = input.top_k;
  const searchTool = input.search_tool_tokens; // the definition of the search tool itself
  const names = tools.map((tool) => tool.name);
  const numbers = tasks.map((_, k) => `task ${k + 1}`);
  const catalogue = t.table('catalogue', names, ['tokens', ...numbers]);
  const spent = t.table('context tokens', ['all tools up front', 'tool search'], numbers);
  const chart = t.plot('tokens per task', ['all tools up front', 'tool search'], 'task', 'context tokens');
  let upFront = 0;
  for (let k = 0; k < tools.length; k++) {
    catalogue.set(k, 0, tools[k].tokens);
    upFront += tools[k].tokens;
  }
  t.set('all definitions', upFront);

  let totalUpFront = 0;
  let totalSearch = 0;
  let served = 0;
  for (let c = 0; c < tasks.length; c++) {
    const task = tasks[c];
    t.set('task', task.query);
    const query = terms(task.query, ignore);
    const scores: number[] = [];
    for (let k = 0; k < tools.length; k++) {
      const tool = tools[k];
      t.set('tool', tool.name + ': ' + tool.description);
      const shared = sharedTerms(query, terms(tool.name + ' ' + tool.description, ignore));
      t.set('shared words', shared.length > 0 ? shared.join(' ') : 'none');
      scores.push(shared.length);
      catalogue.set(k, c + 1, shared.length);
    }

    const loaded = bestMatches(scores, topK);
    const needed = names.indexOf(task.needs);
    let cost = searchTool;
    for (const k of loaded) {
      cost += tools[k].tokens;
      catalogue.mark(k, c + 1, k === needed ? 'target' : 'done');
    }
    if (loaded.includes(needed)) {
      served += 1;
    } else {
      catalogue.mark(needed, c + 1, 'rejected');
      if (loaded.length > 0) {
        t.note(
          `Task ${c + 1} needs ${task.needs}, but other tools share more words with the task: ` +
            'the wrong definitions are loaded',
        );
      } else {
        t.note(`Task ${c + 1} needs ${task.needs}, but its description shares no word with the task: nothing is loaded`);
      }
    }
    spent.set(0, c, upFront);
    spent.set(1, c, cost);
    chart.add('all tools up front', c + 1, upFront);
    chart.add('tool search', c + 1, cost);
    totalUpFront += upFront;
    totalSearch += cost;
  }
  t.set('tool', null);
  t.set('shared words', null);
  t.set('tokens up front', totalUpFront);
  t.set('tokens with search', totalSearch);
  t.set('right tool loaded', `${served} of ${tasks.length} tasks`);
  return [totalUpFront, totalSearch, served];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Right tool, loaded');
  t.legend('done', 'Loaded');
  t.legend('rejected', 'Right tool, missed');
  compare(input, t);
}
