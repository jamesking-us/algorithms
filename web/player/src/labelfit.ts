// How short names fit the room they have under a bar or over a column. Pure functions, so they can be tested.

/** Characters of a bar's name that fit under it on one line at full size. */
export const NAME_ROOM = 6;
/** A name is never set smaller than this, as a part of its full size. */
const LEAST_FIT = 0.7;

/**
 * How to set the name under a bar: at `fit` of its full size, on one line or, with `wrap`, on two.
 * A name of up to NAME_ROOM characters is set as it is; one a little longer is shrunk a little;
 * a longer one goes onto two lines, broken where it has a space or a hyphen if it can be, and is
 * shrunk only as far as two lines need.
 */
export function nameLayout(text: string): { fit: number; wrap: boolean } {
  const length = [...text].length;
  if (length <= NAME_ROOM) return { fit: 1, wrap: false };
  if (length <= NAME_ROOM + 2) return { fit: NAME_ROOM / length, wrap: false };
  const parts = text.split(/(?<=[\s\-_/.,])/);
  // Where the name can be broken, the longer of the two lines is what must fit.
  let line = length;
  let used = 0;
  for (const part of parts.slice(0, -1)) {
    used += [...part].length;
    line = Math.min(line, Math.max(used, length - used));
  }
  if (line >= length) line = Math.ceil(length / 2);
  return { fit: Math.max(LEAST_FIT, Math.min(1, NAME_ROOM / line)), wrap: true };
}
