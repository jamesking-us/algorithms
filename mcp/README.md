# Visual Algorithms for AI agents

A [Model Context Protocol](https://modelcontextprotocol.io) server over the catalog of
[Visual Algorithms](https://visualalgorithms.org). An agent that has it can ask which algorithm or data
structure fits a problem, read a topic's lesson, and take tested code in eight languages, with a link to the
page where the algorithm runs step by step.

The public server is at `https://mcp.visualalgorithms.org/mcp`. It only reads, and asks nobody to sign in.

## The tools

| Tool | What it gives |
|---|---|
| `recommend` | For a problem in plain words: the candidates, what decides between them, when each is right, and what to avoid. |
| `search_topics` | Topics by name or keyword, each with its summary, its costs and its page. With a module alone, the module's topics. |
| `get_topic` | One topic: lesson, costs, what stays true while it runs, where it is used, and its code in the language asked for. |
| `compare_topics` | Two to five topics side by side, with the cases where the catalog sets them against each other. |

There is no language model in the server. `recommend` matches the words of the problem against about a hundred
common needs written by hand (`catalog/choose.json`, the same data as the site's
[Which one should I use?](https://visualalgorithms.org/choose/) page) and against the names of the topics.
The agent that calls it does the reasoning.

## Adding it to an agent

Claude Code:

    claude mcp add --transport http visual-algorithms https://mcp.visualalgorithms.org/mcp

Claude (the apps): on the connectors page choose **+ Add**, then **Add custom connector**, give the address
above, and choose **No sign-in**.

Codex, in `~/.codex/config.toml`:

    [mcp_servers.visual_algorithms]
    url = "https://mcp.visualalgorithms.org/mcp"

A project file that Claude Code and VS Code both read, `.mcp.json` at the root of a repository:

    { "mcpServers": { "visual-algorithms": { "type": "http", "url": "https://mcp.visualalgorithms.org/mcp" } } }

Any other client that takes the address of a Streamable HTTP server takes this one.

## How it is made

A Cloudflare Worker of five small files:

- `src/index.js`: the addresses, the limit on calls, and the SDK's handler.
- `src/tools.js`: the four tools.
- `src/find.js`: the search through the topics.
- `src/data.js`: reading the site's files, and keeping them ten minutes.
- `../web/site/src/lib/choose.ts`: the search through the needs, shared with the site's page.

The protocol itself is the official SDK's business (`@modelcontextprotocol/server`). Its `createMcpHandler`
answers the 2026-07-28 revision of the protocol, which has no handshake and no sessions, and clients of the
2025 revisions too, each request on its own. So the Worker keeps nothing between calls: no Durable Object, no
database, no secrets.

The server holds no data. It reads three kinds of file that the site publishes:

- `/agents/topics.json`: every topic, for searching.
- `/agents/topics/<id>.json`: one topic with its lesson and its code.
- `/choose.json`: the needs.

So the catalog can grow without the Worker being put up again.

## Running it here

    npm install
    npm test        # the search by itself, then the server as three kinds of client see it

The tests start `wrangler dev` and a stand-in for the site made from the catalog in this repository. With
`MCP_SITE_DIR=../web/dist` the stand-in serves a built site's own files instead.

## Putting it on your own Cloudflare account

    npm install
    npx wrangler deploy

`wrangler.toml` asks for the address `mcp.visualalgorithms.org`; change `pattern` to a name on a domain of
yours, and `SITE` to the site it should read. The free plan is enough. Two of its limits are worth knowing:

- 100,000 requests a day across the account's Workers. Each call from an agent is one or two.
- About 10 milliseconds of processor time a request. A call takes 2 to 6 here once the Worker is warm; the
  first call after a quiet spell takes more. If Cloudflare's log shows "exceeded CPU" errors (1102), the paid
  plan lifts the limit.

`[[ratelimits]]` keeps one address to 120 calls a minute. If your account or your version of wrangler does not
take that block, delete it: the Worker runs without.
