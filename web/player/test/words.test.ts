// Astro drops the line break between a word and a tag that starts the next line, and the space with it.
import { readdirSync, readFileSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { expect, test } from 'vitest';

const site = resolve(__dirname, '../../site/src');
const pages = readdirSync(site, { recursive: true, encoding: 'utf-8' }).filter((path) => path.endsWith('.astro'));
const INLINE = '(?:a|abbr|b|code|em|i|kbd|span|strong)';
const LOST = new RegExp(`[\\w.,;:·–)]\\n\\s*<${INLINE}\\b|</${INLINE}>\\n\\s*[\\w·(–]`, 'g');

test('no page loses the space between two words at a line break', () => {
  expect(pages.length).toBeGreaterThan(5);
  const lost = pages.flatMap((path) => {
    const text = readFileSync(join(site, path), 'utf-8').replace(/^---[^]*?\n---/, '').replace(/<(script|style)\b[^]*?<\/\1>/g, '');
    return [...text.matchAll(LOST)].map((match) => `${path}: ${match[0]}`);
  });
  expect(lost).toEqual([]);
});
