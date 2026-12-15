# implot_polar

Native polar (r, θ) plotting for [ImPlot](https://github.com/epezent/implot) / Dear ImGui.
Source: https://github.com/PVnucec/implot-polar

![demo](docs/polar_demo.png)

Cardioid with 45° (π/4) spokes, a spiral and a random scatter — all on polar
grids, straight from `(theta, r)` input arrays.

ImPlot has no built-in polar axes. `implot_polar` wraps a regular 2D ImPlot plot
with hidden Cartesian axes, draws a polar grid (concentric rings, angular spokes,
rim labels, radial labels), and lets you plot data directly in `(theta, r)` — no
manual conversion to Cartesian coordinates.

## Features

- Polar line and scatter plots with `(theta, r)` input arrays (float or double)
- Multiple series on one polar grid (just call `PlotPolar*` several times)
- Radian input by default, degree input via `ImPlotPolarFlags_Degrees`
- Angles in math convention: 0 on the right horizontal axis, counterclockwise
- Polar grid: rings at a fixed data step, spokes at a configurable step
  (12 = 30°, 8 = 45°/π/4, …), angular labels as exact fractions of π (or degrees)
- Grid tracks zoom: wheel zoom keeps the origin centered, rings move in pixel
  space; double-click fits the view to the maximum data radius
- Mouse readout in polar coordinates
- Built on a regular ImPlot plot, so legend, tooltips, hover and item styling
  come along unchanged

## Usage

```cpp
#include "implot_polar/implot_polar.h"

// theta in radians, r in arbitrary units
float theta[360], r[360];
// ... fill ...

if (ImPlotPolar::BeginPolarPlot("Antenna pattern", ImVec2(400, 400))) {
    ImPlotPolar::SetupPolarLimits(1.0);                        // radial range [0, 1]
    ImPlotPolar::PlotPolarLine("gain", theta, r, 360);         // native polar input
    ImPlotPolar::PlotPolarLine("reference", theta2, r2, 360);  // second series, same grid
    ImPlotPolar::EndPolarPlot();
}

// after EndPolarPlot: polar mouse readout
if (ImPlotPolar::IsPolarHovered()) {
    ImPlotPoint p = ImPlotPolar::GetPolarMousePos();           // (theta, r)
}
```

Degrees instead of radians:

```cpp
if (ImPlotPolar::BeginPolarPlot("scatter", ImVec2(400, 400), ImPlotPolarFlags_Degrees)) {
    ImPlotPolar::SetupPolarLimits(2.0);
    ImPlotPolar::PlotPolarScatter("pts", theta_deg, r, count);
    ImPlotPolar::EndPolarPlot();
}
```

Custom grid (45° spokes, rings every 0.25):

```cpp
ImPlotPolarStyle st;
st.AngularDivisions = 8;   // 45-degree (pi/4) spokes
st.RadialStep       = 0.25; // fixed ring spacing in data units (0 = automatic nice step)
ImPlotPolar::SetupPolarStyle(st);
```

## Using it in your project

Via FetchContent directly from GitHub:

```cmake
include(FetchContent)
FetchContent_Declare(
    implot_polar
    GIT_REPOSITORY https://github.com/PVnucec/implot-polar.git
    GIT_TAG        main
)
FetchContent_MakeAvailable(implot_polar)

target_link_libraries(your_app PRIVATE implot_polar::implot_polar)
```

Or as a git submodule / vendored copy:

```cmake
add_subdirectory(implot-polar)   # demo stays off automatically
target_link_libraries(your_app PRIVATE implot_polar::implot_polar)
```

`implot_polar` reuses `imgui` and `implot` targets if your project already
provides them; otherwise it fetches the pinned, tested versions itself
(ImGui v1.90.4, ImPlot v0.16 — override with `IMPLOT_POLAR_IMGUI_TAG` /
`IMPLOT_POLAR_IMPLOT_TAG`). Requires CMake 3.20+ and a C++17 compiler.

## Building the demo standalone

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/polar_demo        # needs a display
```

The demo shows a cardioid (radians), a spiral and a random scatter (degrees),
and a live polar mouse readout.

## API summary

| Function | Purpose |
|---|---|
| `BeginPolarPlot(title, size, flags)` / `EndPolarPlot()` | polar plot widget |
| `SetupPolarLimits(r_max, cond)` | radial axis range, `[-r_max, r_max]` |
| `SetupPolarStyle(style)` | rings/spokes/labels styling |
| `PlotPolarLine(label, theta, r, count, flags)` | polar line (templated on float/double) |
| `PlotPolarScatter(label, theta, r, count, flags)` | polar scatter |
| `IsPolarHovered()` / `GetPolarMousePos()` | hover + mouse as `(theta, r)` |
| `PixelsToPolar(pix)` / `PolarToPixels(theta, r)` | coordinate conversion |
| `GetPolarRMax()` | radial limit from the last `SetupPolarLimits` |

Flags: `NoTitle`, `NoLegend`, `NoGrid`, `NoLabels`, `Degrees`, `Loop`, `NoInputs`.

`ImPlotPolarStyle` fields: `GridWeight`, `SpokeWeight`, `RadialDivisions`,
`RadialStep`, `AngularDivisions`, `CircleSegments`, `LabelPadding`,
`RadialLabelAngle`, `GridColor`, `SpokeColor`, `TextColor`
(colors 0 = follow the corresponding ImPlot style color).

## Behavior notes

- The underlying plot uses `ImPlotFlags_Equal` (units/pixel identical on both
  axes) with both Cartesian axes hidden (`NoDecorations`).
- Wheel zoom is re-centered on the origin every frame, so the polar center
  never drifts and panning is disabled; double-click fits `[-R, R]` with
  `R = 1.1 * max(data radius)` so the whole curve sits inside the rings.
- Rings sit at a fixed data step, so zooming moves them in pixel space;
  angular labels stay at the plot rim.
- The ImPlot right-click context menu is always disabled
  (`ImPlotFlags_NoMenus`) — its Cartesian options don't apply to polar plots.
- Negative `r` plots at `theta + pi`.
- `PlotPolarLine/Scatter` convert `(theta, r)` to Cartesian and forward to
  `ImPlot::PlotLine/Scatter`, so ImPlot item flags, legends and tooltips work
  unchanged.

## License

MIT — see [LICENSE](LICENSE).
