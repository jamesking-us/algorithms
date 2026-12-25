## The idea

**Mean shift** finds clusters by finding the peaks of the data's density. It never needs to
be told how many clusters there are. From each point it climbs:

1. Put a circular **window** of a fixed radius on the current position.
2. Move to the **mean** of the data points inside the window.
3. Repeat until the mean is where the window already is.

Every point ends on a peak; points that end on the same peak form a cluster.

On screen the surface is the density: its hills rise where points crowd together. The point being
processed is highlighted, a diamond starts on it, and the **Window** circle shows what the
diamond can see. Each step moves the diamond to the mean of the points inside, and the
**Climb** line traces its route. When the diamond stops, it either becomes a new peak, in a
new colour, or it has reached a peak already found and disappears. Either way the starting
point takes the colour of its peak. Variables show how many points are in the window and how
many peaks have been found.

## Why it works

Moving to the mean of the points in a flat window is exactly a step uphill on a smooth
density estimate: the one built from a dome-shaped (Epanechnikov) bump of the same radius on
every point, which is the surface drawn here. The step points up the slope of that density, and
its length is the slope divided by the height, so the climber takes long strides on the thin
outskirts and short ones near the top. The density can only rise along the way, and since
the points can be split among windows in only finitely many ways, the climb ends in a finite
number of steps, on a spot where the window's mean is the window's centre.

The radius, called the **bandwidth**, decides what counts as a peak. In **Window radius 2.5:
three peaks** each window covers one blob and the three blobs give three peaks. In **Window
radius 6: everything flows to one peak** a window covers most of the data, the density is a
single broad hill, and every climb ends at its top. In **Window radius 1.2: the blobs break
into small peaks** the windows see only a few neighbours each and five peaks come out.

## Cost

| Measure | Cost |
|---|---|
| One step | O(n): every point is checked against the window |
| One climb | O(n · steps) |
| All climbs | O(n² · steps) |
| Memory | O(n) |

Spatial indexes (grids, k-d trees) find the points in a window without checking them all.

## Pitfalls

- **The bandwidth is the whole answer.** Too small and every blob splits; too large and
  separate blobs merge. Rules of thumb exist, but no setting is right for clusters of very
  different sizes.
- **Plateaus.** A climb stops when its window's mean is exactly its centre (or after a
  maximum number of steps). Two climbs can end a little apart on the same flat-topped peak;
  here peaks closer than half a window are treated as one.
- **Empty windows never happen here.** A climb starts on a data point, and the mean of the
  points in a window always has at least one of them within a radius of it.
- **It is slow in many dimensions.** Density estimates need far more data as dimensions are
  added, and windows become nearly empty.

## In practice

Mean shift is used for image segmentation (climbing in a space of position and colour),
for tracking objects in video (CamShift follows the peak of a colour histogram frame by
frame), and for finding modes in low-dimensional data. scikit-learn's MeanShift estimates a
bandwidth from the data and starts a climb from every point, or, with `bin_seeding=True`,
from a grid of seeds to save time.
