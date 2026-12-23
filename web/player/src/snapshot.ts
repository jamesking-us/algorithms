// A PNG of the stage as it is now, with its caption underneath, for slides and handouts.
//
// The drawing is a WebGL canvas and the labels over it are HTML. The labels are copied into an SVG
// image together with the page's style rules, so they are painted as the browser shows them, and
// that image is laid over a copy of the canvas. If the browser will not export a canvas with such
// an image on it, the picture is given without its labels rather than not at all.

const XHTML = 'http://www.w3.org/1999/xhtml';
/** The height of the bar under the picture that holds the step and the caption, in CSS pixels. */
export const BAR = 58;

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

/**
 * The style rules that can touch what is on a stage: those written for the player and those that
 * set the page's colours and fonts. A film asks for the labels of every frame, and leaving the rest
 * of the page's rules out makes each of those images several times smaller.
 */
export function stageRules(): string {
  const out: string[] = [];
  for (const sheet of Array.from(document.styleSheets)) {
    try {
      for (const rule of Array.from(sheet.cssRules)) {
        const text = rule.cssText;
        if (/algo-player|\.ap-|:root|data-theme|@font-face/.test(text)) out.push(text);
      }
    } catch {
      // A sheet from another origin cannot be read; the player's own never is.
    }
  }
  return out.join('\n');
}

/** The labels and legend of a stage as an image the size of the stage, in CSS pixels. */
async function overlay(stage: HTMLElement, theme: string, css = rules()): Promise<HTMLImageElement> {
  const width = stage.clientWidth;
  const height = stage.clientHeight;
  const copy = stage.cloneNode(true) as HTMLElement;
  copy.querySelectorAll('canvas, .ap-message, .ap-waiting, .ap-quiz, .ap-unseen').forEach((node) => node.remove());
  copy.setAttribute(
    'style',
    // No limit on the height: the page's own limit is a share of the window's height, and in this
    // image the window is the picture itself, so the limit would cut off the labels low on the stage.
    `position:relative;width:${width}px;height:${height}px;min-height:0;max-height:none;aspect-ratio:auto;margin:0;border:0;border-radius:0;box-shadow:none;background:transparent;opacity:1;`,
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
  style.textContent = css;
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
  /** Leave out the bar with the step and caption: the picture alone, for a page that sets its own caption. */
  bare?: boolean;
  /** Device pixels for each CSS pixel of the stage. Without it: at least 2, for slides. */
  scale?: number;
  /** The style rules to draw the labels with, when the caller has gathered them already. */
  css?: string;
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
  return toBlob(await picture(shot));
}

/** The same picture as a canvas, which a film takes its frames from. */
export async function picture(shot: Shot): Promise<HTMLCanvasElement> {
  const { stage, canvas } = shot;
  const width = stage.clientWidth;
  const height = stage.clientHeight;
  const scale = shot.scale ?? Math.max(2, canvas.width / Math.max(1, canvas.clientWidth));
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
    out.height = Math.round((height + (shot.bare ? 0 : BAR)) * scale);
    const ctx = out.getContext('2d')!;
    ctx.drawImage(scene, 0, 0);
    if (labels) ctx.drawImage(labels, 0, 0, scene.width, scene.height);
    if (shot.bare) return out;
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

  let labels: HTMLImageElement | null = null;
  try {
    labels = await overlay(stage, shot.theme, shot.css);
  } catch {
    // The picture without its labels, rather than no picture.
  }
  const out = compose(labels);
  try {
    // A browser that will not let a canvas with such an image on it be read says so here.
    out.getContext('2d')!.getImageData(0, 0, 1, 1);
    return out;
  } catch {
    return compose(null);
  }
}
