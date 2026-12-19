// Runs topics and writes their traces.
//
// Usage: node impl/typescript/algoviz/runner.ts <manifest>
// Each manifest line is: topic-id TAB input-name TAB input-path TAB output-path

import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname } from 'node:path';
import { loadTopic } from './topics.ts';
import { Tracer } from './tracer.ts';

if (process.argv.length !== 3) {
  console.error('usage: node impl/typescript/algoviz/runner.ts <manifest>');
  process.exit(2);
}

for (const line of readFileSync(process.argv[2], 'utf-8').split('\n')) {
  if (line.trim() === '') {
    continue;
  }
  const [id, name, inputPath, outputPath] = line.split('\t');
  const run = await loadTopic(id);
  const input = JSON.parse(readFileSync(inputPath, 'utf-8')) as never;
  const lines: string[] = [];
  const tracer = new Tracer({ write: (text) => lines.push(text) });
  tracer.header(id, name);
  try {
    run(input, tracer);
  } finally {
    mkdirSync(dirname(outputPath), { recursive: true });
    writeFileSync(outputPath, lines.join(''), 'utf-8');
  }
}
