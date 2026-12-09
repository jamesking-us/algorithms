// Runs the Python implementation of one topic on an input of the reader's own, off the main thread.
// The page sends { base, topic, data }; the answer is { bundle } (the same shape as a recorded trace)
// or { error }. If the code never finishes, the page simply terminates this worker.
import { loadPyodide } from './pyodide/pyodide.mjs';

const DRIVER = `
import importlib, io, json
from algoviz import Tracer

LIMIT = 20000  # steps: beyond this a recording is too long to watch, and usually means a loop that never ends


class Recording(io.StringIO):
    """Collects the trace, and stops a run that goes on too long."""

    def __init__(self):
        super().__init__()
        self.lines = 0

    def write(self, text):
        self.lines += text.count("\\n")
        if self.lines > LIMIT:
            raise RuntimeError(f"More than {LIMIT} steps: try a smaller input.")
        return super().write(text)


def run_topic(topic_id, data_json):
    data = json.loads(data_json)
    out = Recording()
    tracer = Tracer(out)
    tracer.header(topic_id, "custom")
    module = importlib.import_module("topics." + topic_id.replace("/", ".").replace("-", "_"))
    module.run(data, tracer)
    rows = [json.loads(line) for line in out.getvalue().splitlines() if line.strip()]
    events = rows[1:]
    return json.dumps({
        "topic": topic_id,
        "input": "custom",
        "data": data,
        "events": [{k: v for k, v in e.items() if k != "line"} for e in events],
        "lines": {"python": [e.get("line", 0) for e in events]},
    })
`;

let ready = null;

async function start(base) {
  const pyodide = await loadPyodide({ indexURL: `${base}pyodide/` });
  const response = await fetch(`${base}traces/_python.zip`);
  if (!response.ok) throw new Error(`The Python sources could not be loaded (${response.status}).`);
  pyodide.unpackArchive(await response.arrayBuffer(), 'zip', { extractDir: '/home/pyodide' });
  pyodide.runPython(DRIVER);
  return pyodide;
}

/** The last line of a Python traceback is the message a reader can act on. */
function brief(error) {
  const lines = String(error?.message ?? error).trim().split('\n');
  return lines[lines.length - 1];
}

self.onmessage = async (event) => {
  const { base, topic, data } = event.data;
  try {
    ready ??= start(base);
    const pyodide = await ready;
    const run = pyodide.globals.get('run_topic');
    const bundle = JSON.parse(run(topic, JSON.stringify(data)));
    run.destroy();
    self.postMessage({ bundle });
  } catch (error) {
    self.postMessage({ error: brief(error) });
  }
};
