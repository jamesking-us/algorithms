// A PNG of the stage as it is now, with its caption underneath, for slides and handouts.
//
// The drawing is a WebGL canvas and the labels over it are HTML. The labels are copied into an SVG
// image together with the page's style rules, so they are painted as the browser shows them, and
// that image is laid over a copy of the canvas. If the browser will not export a canvas with such
// an image on it, the picture is given without its labels rather than not at all.

const XHTML = 'http://www.w3.org/1999/xhtml';
const BAR = 58;

/** Every style rule on the page that this script may read. */
function rules(): string {
  const out: string[] = [];
  for (const sheet of Array.from(document.styleSheets)) {
    try {
      for (const rule of Array.from(sheet.cssRules)) out.push(rule.cssText);
    } catch {
      // A sheet from another origin cannot be read; the player's own never is.
    }
  }
  return out.join('\n');
}

/** The labels and legend of a stage as an image the size of the stage, in CSS pixels. */
async function overlay(stage: HTMLElement, theme: string): Promise<HTMLImageElement> {
  const width = stage.clientWidth;
  const height = stage.clientHeight;
  const copy = stage.cloneNode(true) as HTMLElement;
  copy.querySelectorAll('canvas, .ap-message, .ap-quiz, .ap-unseen').forEach((node) => node.remove());
  copy.setAttribute(
    'style',
    `position:relative;width:${width}px;height:${height}px;min-height:0;aspect-ratio:auto;margin:0;border:0;border-radius:0;box-shadow:none;background:transparent;`,
  );
  // The same ancestors the rules are written against: a themed root and the player element.
  const root = document.createElementNS(XHTML, 'div') as HTMLElement;
  root.setAttribute('data-theme', theme);
  const computed = getComputedStyle(stage);
  root.setAttribute('style', `width:${width}px;height:${height}px;font-family:${computed.fontFamily};`);
  for (const name of ['--font-ui', '--font-code', '--accent', '--stage-bg', '--stage-text', '--stage-muted', '--text', '--muted', '--panel', '--border', '--chip']) {
    root.style.setProperty(name, computed.getPropertyValue(name));
  }
  const style = document.createElementNS(XHTML, 'style');
  style.textContent = rules();
  const player = document.createElementNS(XHTML, 'algo-player');
  player.setAttribute('style', 'display:block;');
  player.appendChild(copy);
  root.append(style, player);
  const svg =
    `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}">` +
    `<foreignObject x="0" y="0" width="${width}" height="${height}">${new XMLSerializer().serializeToString(root)}</foreignObject></svg>`;
  const image = new Image();
  image.src = `data:image/svg+xml;charset=utf-8,${encodeURIComponent(svg)}`;
  await image.decode();
  return image;
}

export interface Shot {
  stage: HTMLElement;
  canvas: HTMLCanvasElement;
  /** Draws the current frame into `canvas`; called just before it is copied. */
  render: () => void;
  theme: string;
  step: string;
  caption: string;
}

function toBlob(canvas: HTMLCanvasElement): Promise<Blob> {
  return new Promise((resolve, reject) => {
    try {
      canvas.toBlob((made) => (made ? resolve(made) : reject(new Error('no image'))), 'image/png');
    } catch (error) {
      reject(error);
    }
  });
}

/** The picture of the stage, at least twice its size on screen, with the step and caption in a bar below. */
export async function snapshot(shot: Shot): Promise<Blob> {
  const { stage, canvas } = shot;
  const width = stage.clientWidth;
  const height = stage.clientHeight;
  const scale = Math.max(2, canvas.width / Math.max(1, canvas.clientWidth));
  const style = getComputedStyle(stage);
  const colour = (name: string): string => style.getPropertyValue(name).trim();

  // The WebGL canvas keeps its picture only until the browser next paints, so draw and copy at once.
  shot.render();
  const scene = document.createElement('canvas');
  scene.width = Math.round(width * scale);
  scene.height = Math.round(height * scale);
  const sceneContext = scene.getContext('2d')!;
  sceneContext.fillStyle = colour('--stage-bg');
  sceneContext.fillRect(0, 0, scene.width, scene.height);
  sceneContext.drawImage(canvas, 0, 0, scene.width, scene.height);

  const compose = (labels: HTMLImageElement | null): HTMLCanvasElement => {
    const out = document.createElement('canvas');
    out.width = scene.width;
    out.height = Math.round((height + BAR) * scale);
    const ctx = out.getContext('2d')!;
    ctx.drawImage(scene, 0, 0);
    if (labels) ctx.drawImage(labels, 0, 0, scene.width, scene.height);
    ctx.scale(scale, scale);
    ctx.fillStyle = colour('--panel');
    ctx.fillRect(0, height, width, BAR);
    ctx.textBaseline = 'middle';
    ctx.font = `500 14px ${colour('--font-code') || 'monospace'}`;
    ctx.fillStyle = colour('--muted');
    ctx.fillText(shot.step, 20, height + BAR / 2);
    const left = 20 + ctx.measureText(shot.step).width + 22;
    ctx.fillStyle = colour('--text');
    // A long caption is set smaller rather than cut off.
    let size = 20;
    const font = (): string => `600 ${size}px ${colour('--font-ui') || 'sans-serif'}`;
    ctx.font = font();
    while (size > 11 && ctx.measureText(shot.caption).width > width - left - 20) {
      size -= 1;
      ctx.font = font();
    }
    ctx.fillText(shot.caption, left, height + BAR / 2);
    return out;
  };

  try {
    return await toBlob(compose(await overlay(stage, shot.theme)));
  } catch {
    return toBlob(compose(null));
  }
}
