// Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
// what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
// first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
// the permission mode's default.
//
// No language model runs here: the tool calls are scripted, where a real agent's model would choose them.
import type { TracedGrid, Tracer } from '#algoviz';

const PRECEDENCE = ['deny', 'ask', 'allow']; // the strictest effect is tried first
const MARK = new Map<string, string>([
  ['deny', 'rejected'],
  ['ask', 'frontier'],
  ['allow', 'done'],
]);

interface Rule {
  effect: string;
  tool: string;
  pattern: string;
}

interface Call {
  tool: string;
  arg: string;
  note?: string;
}

/** A pattern ending in * matches any argument that starts with the rest of it; any other pattern
 * must equal the argument. */
function patternMatches(pattern: string, argument: string): boolean {
  if (pattern.endsWith('*')) {
    return argument.startsWith(pattern.slice(0, -1));
  }
  return argument === pattern;
}

/** Does the rule speak about this call? A rule for tool * is about every tool. */
function ruleMatches(rule: Rule, call: Call): boolean {
  return (rule.tool === '*' || rule.tool === call.tool) && patternMatches(rule.pattern, call.arg);
}

/** Return what happens to the call and the index of the rule that decided, or -1 if the mode did. */
function decide(rules: Rule[], mode: string, call: Call, c: number, checks: TracedGrid): [string, number] {
  for (const effect of PRECEDENCE) {
    for (let r = 0; r < rules.length; r++) {
      const rule = rules[r];
      if (rule.effect !== effect) {
        continue;
      }
      if (ruleMatches(rule, call)) {
        checks.setText(r, c, effect);
        checks.mark(r, c, MARK.get(effect)!);
        return [effect, r];
      }
      checks.setText(r, c, 'no');
    }
  }
  checks.setText(rules.length, c, mode); // no rule matched: the mode's default
  checks.mark(rules.length, c, MARK.get(mode)!);
  return [mode, -1];
}

/** Decide every call in turn. Return each decision with the rule that made it. */
function evaluate(rules: Rule[], mode: string, calls: Call[], t: Tracer): [string, number][] {
  const rowLabels = rules.map((rule) => `${rule.effect} ${rule.tool}(${rule.pattern})`);
  rowLabels.push(`no rule: ${mode}`);
  const colLabels = calls.map((call) => `${call.tool}(${call.arg})`);
  const checks = t.table('rules', rowLabels, colLabels);
  t.set('mode default', mode);
  const counts = new Map<string, number>([
    ['allow', 0],
    ['ask', 0],
    ['deny', 0],
  ]);
  const decisions: [string, number][] = [];
  for (let c = 0; c < calls.length; c++) {
    const call = calls[c];
    t.set('call', colLabels[c]);
    if (call.note !== undefined) {
      t.note(call.note);
    }
    const [effect, rule] = decide(rules, mode, call, c, checks);
    counts.set(effect, counts.get(effect)! + 1);
    if (effect === 'allow') {
      t.set('allowed', counts.get('allow')!);
    } else if (effect === 'ask') {
      t.set('approvals asked', counts.get('ask')!);
    } else {
      t.set('denied', counts.get('deny')!);
    }
    decisions.push([effect, rule]);
  }
  return decisions;
}

interface Input {
  rules: Rule[];
  mode: string;
  calls: Call[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Allowed');
  t.legend('frontier', 'Ask the user');
  t.legend('rejected', 'Denied');
  evaluate(input.rules, input.mode, input.calls, t);
}
