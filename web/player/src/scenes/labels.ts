// Text on the stage is HTML positioned over the canvas, so it stays crisp at any size.

import { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

export function label(className: string, text = ''): CSS2DObject {
  const element = document.createElement('div');
  element.className = `ap-label ${className}`;
  element.textContent = text;
  return new CSS2DObject(element);
}

export function setText(object: CSS2DObject, text: string): void {
  if (object.element.textContent !== text) object.element.textContent = text;
}

/** CSS2DObjects leave their element in the page unless removed explicitly. */
export function removeLabel(object: CSS2DObject): void {
  object.removeFromParent();
  object.element.remove();
}

/**
 * The smallest, in pixels, that text standing free of any shape is set on a stage with room
 * (`--least` in player.css). The views that keep such text clear of other text allow for it.
 */
export const LEAST = 10;

/**
 * Of the numbers 0, 1, 2… under a row of `count` places, `pitch` pixels apart, the step between
 * those there is room to write: every one, or every second, fifth, tenth and so on.
 */
export function indexStep(count: number, pitch: number, font: number): number {
  const needed = String(Math.max(0, count - 1)).length * font * 0.6 + 3;
  for (const step of [1, 2, 5, 10, 20, 50]) if (pitch * step >= needed) return step;
  return 100;
}
