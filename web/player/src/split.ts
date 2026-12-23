// The divider between the stage and the source: how wide the source panel is, as a share of the player.

export const SPLIT_KEY = 'algoviz.split';
export const SPLIT_MIN = 20;
export const SPLIT_MAX = 70;
/** One press of an arrow key on the divider. */
export const SPLIT_STEP = 2;

/** A share of the player's width the source panel may take, in percent, or null if `value` is not one. */
export function clampSplit(value: unknown): number | null {
  const share = typeof value === 'string' && value.trim() !== '' ? Number(value) : value;
  if (typeof share !== 'number' || !Number.isFinite(share)) return null;
  return Math.round(Math.min(SPLIT_MAX, Math.max(SPLIT_MIN, share)) * 10) / 10;
}

/** The source panel's share when the divider is dragged to `x`, in a player spanning `left` to `left + width`. */
export function splitAt(left: number, width: number, x: number): number | null {
  if (!(width > 0)) return null;
  return clampSplit(((left + width - x) / width) * 100);
}

/** Fitting the source to its longest line never gives it more than this share: the stage keeps room. */
export const FIT_MAX = 60;
/** Nor does it leave the stage narrower than this, in pixels: below it the labels of a drawing get hard to read. */
export const FIT_STAGE = 760;

/**
 * The share that shows a source `need` pixels wide, its longest line included, in a player `width`
 * pixels wide: never less than `base` (the panel's usual share), never more than FIT_MAX or than
 * leaves the stage FIT_STAGE pixels, or null if the player has no width yet.
 */
export function fitSplit(need: number, width: number, base: number): number | null {
  if (!(width > 0) || !Number.isFinite(need)) return null;
  const share = Math.ceil((need / width) * 1000) / 10;
  const most = Math.min(FIT_MAX, Math.floor((1 - FIT_STAGE / width) * 1000) / 10);
  return clampSplit(Math.max(base, Math.min(most, share)));
}
