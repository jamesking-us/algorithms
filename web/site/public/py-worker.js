// Runs the Python implementation of one topic off the main thread: on an input of the reader's own,
// or from source the reader has edited. The page sends { base, topic, data, source? }; the answer is
// { ready } once Python has loaded, and then { bundle?, error?, line?, output? }. The bundle has the shape of a recorded trace. After an error in
// edited code it holds the steps recorded before the error, and `line` is the line of the edited code
// the error came from. If the code never finishes, the page simply terminates this worker.
import { loadPyodide } from './pyodide/pyodide.mjs';

const DRIVER = `
import contextlib, importlib, io, json, traceback, types
from algoviz import Tracer

LIMIT = 20000  # steps: beyond this a recording is too long to watch, and usually means a loop that never ends
YOURS = "<your code>"
PRINTED = 4000  # characters of printed output kept


class Recording(io.StringIO):
    """Collects the trace, and stops a run that goes on too long."""

    def __init__(self):
        super().__init__()
        self.lines = 0

    def write(self, text):
        self.lines += text.count("\\n")
        if self.lines > LIMIT:
            raise RuntimeError(f"More than {LIMIT} steps: try a smaller input, or look for a loop that never ends.")
        return super().write(text)


def failure(error):
    """The message a reader can act on, and the line of their own code it came from (0 if none)."""
    line = 0
    if isinstance(error, SyntaxError) and error.filename == YOURS:
        line = error.lineno or 0
    else:
        for frame in traceback.extract_tb(error.__traceback__):
            if frame.filename == YOURS:
                line = frame.lineno or 0
    text = "".join(traceback.format_exception_only(type(error), error)).strip().splitlines()
    return (text[-1] if text else type(error).__name__), line


def run_topic(topic_id, data_json, source=None):
    data = json.loads(data_json)
    out = Recording()
    printed = io.StringIO()
    tracer = Tracer(out)
    tracer.header(topic_id, "custom")
    name = "topics." + topic_id.replace("/", ".").replace("-", "_")
    result = {}
    try:
        with contextlib.redirect_stdout(printed):
            if source is None:
                module = importlib.import_module(name)
            else:
                module = types.ModuleType(name)
                module.__file__ = YOURS
                module.__package__ = name.rpartition(".")[0]
                exec(compile(source, YOURS, "exec"), module.__dict__)
                if not callable(getattr(module, "run", None)):
                    raise NameError("the code must keep its run(data, t) function: that is what the page calls")
            module.run(data, tracer)
    except BaseException as error:
        result["error"], result["line"] = failure(error)
    rows = [json.loads(line) for line in out.getvalue().splitlines() if line.strip()]
    events = rows[1:]
    result["bundle"] = {
        "topic": topic_id,
        "input": "custom",
        "data": data,
        "events": [{k: v for k, v in e.items() if k != "line"} for e in events],
        "lines": {"python": [e.get("line", 0) for e in events]},
    }
    text = printed.getvalue()
    if text:
        result["output"] = text if len(text) <= PRINTED else text[:PRINTED] + "\\n… (more was printed)"
    return json.dumps(result)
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
  const { base, topic, data, source } = event.data;
  try {
    ready ??= start(base);
    const pyodide = await ready;
    // The page allows for the loading apart from the run, and times the run from here.
    self.postMessage({ ready: true });
    const run = pyodide.globals.get('run_topic');
    const edited = typeof source === 'string';
    const result = JSON.parse(edited ? run(topic, JSON.stringify(data), source) : run(topic, JSON.stringify(data)));
    run.destroy();
    // A run of the page's own code that failed has nothing worth showing.
    if (result.error && !edited) delete result.bundle;
    self.postMessage(result);
  } catch (error) {
    self.postMessage({ error: brief(error) });
  }
};
