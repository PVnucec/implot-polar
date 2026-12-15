// implot_polar.h — native polar (r, theta) plotting on top of ImPlot.
//
// ImPlot (https://github.com/epezent/implot) has no built-in polar axes.
// implot_polar wraps a regular 2D ImPlot plot with hidden Cartesian axes and
// draws a polar grid (concentric rings + angular spokes + labels) on the
// plot draw list. Data is plotted directly in polar coordinates — no manual
// conversion to Cartesian.
//
// Conventions:
//   - Angles follow the math convention: theta = 0 on the right horizontal
//     axis, increasing counterclockwise (pi/2 at the top).
//   - theta is in radians by default; pass ImPlotPolarFlags_Degrees to use
//     degrees for both input data and angular labels.
//   - Negative r plots at theta + pi.
//   - Wheel zoom keeps the origin centered (no mouse-anchored drift, no
//     panning); double-click fits the view to the maximum data radius.
//   - The ImPlot right-click context menu is always disabled (its Cartesian
//     options don't apply to a polar plot).
//   - Rings are drawn at a fixed data step (ImPlotPolarStyle::RadialStep, or
//     an automatic "nice" step), so they move with zoom instead of just
//     relabeling.
//
// Usage:
//     if (ImPlotPolar::BeginPolarPlot("Antenna pattern", ImVec2(400,400))) {
//         ImPlotPolar::SetupPolarLimits(1.0);                  // radial range [0, 1]
//         ImPlotPolar::PlotPolarLine("gain", theta, r, count);  // (theta, r) input
//         ImPlotPolar::EndPolarPlot();
//     }
//
// Multiple series can be plotted on the same grid by calling PlotPolar* more
// than once between BeginPolarPlot/EndPolarPlot.
//
// Source: https://github.com/PVnucec/implot-polar
// Requires Dear ImGui + ImPlot (tested with ImGui v1.90.4 / ImPlot v0.16).
// MIT license.

#pragma once

#include "implot.h"

#include <cmath>
#include <type_traits>

#ifndef IMPLOT_POLAR_API
#define IMPLOT_POLAR_API
#endif

// pi, defined here so this header does not depend on imgui_internal.h
#define IMPLOT_POLAR_PI 3.14159265358979323846

typedef int ImPlotPolarFlags; // -> enum ImPlotPolarFlags_

enum ImPlotPolarFlags_ {
    ImPlotPolarFlags_None     = 0,
    ImPlotPolarFlags_NoTitle  = 1 << 0, // hide the plot title
    ImPlotPolarFlags_NoLegend = 1 << 1, // hide the legend
    ImPlotPolarFlags_NoGrid   = 1 << 2, // hide circles and spokes
    ImPlotPolarFlags_NoLabels = 1 << 3, // hide angular and radial tick labels
    ImPlotPolarFlags_Degrees  = 1 << 4, // theta is given in degrees (default: radians); angular labels switch to degrees too
    ImPlotPolarFlags_Loop     = 1 << 5, // connect the last point of line plots back to the first
    ImPlotPolarFlags_NoInputs = 1 << 6, // disable mouse interaction
};

// Styling for the polar grid. Colors set to 0 mean "use the corresponding
// ImPlot style color" (ImPlotCol_AxisGrid / ImPlotCol_AxisText).
struct ImPlotPolarStyle {
    float  GridWeight       = 1.0f;  // line weight of the concentric rings
    float  SpokeWeight      = 1.0f;  // line weight of the angular spokes
    int    RadialDivisions  = 4;     // target ring count when RadialStep is 0 (auto step picks ~this many rings across r_max)
    double RadialStep       = 0.0;   // fixed ring spacing in data units; 0 = auto (nice 1/2/5 x 10^n step). Rings move with zoom.
    int    AngularDivisions = 12;    // spokes around the circle: 12 = 30 deg, 8 = 45 deg (pi/4), 6 = 60 deg, ...
    int    CircleSegments   = 128;   // polygon segments used to draw each ring
    float  LabelPadding     = 6.0f;  // px between the rim and the angular labels
    float  RadialLabelAngle = 0.0f;  // angle (radians) of the spoke carrying the radial tick labels
    ImU32  GridColor        = 0;     // 0 = ImPlotCol_AxisGrid
    ImU32  SpokeColor       = 0;     // 0 = ImPlotCol_AxisGrid
    ImU32  TextColor        = 0;     // 0 = ImPlotCol_AxisText
};

namespace ImPlotPolar {

// Starts a polar plot. If this returns true, EndPolarPlot() MUST be called.
IMPLOT_POLAR_API bool BeginPolarPlot(const char* title_id, const ImVec2& size = ImVec2(-1, 0), ImPlotPolarFlags flags = 0);
IMPLOT_POLAR_API void EndPolarPlot();

// Call between BeginPolarPlot and the first Plot call (setup phase, like any
// ImPlot::Setup* call). Sets both hidden Cartesian axes to [-r_max, r_max].
IMPLOT_POLAR_API void SetupPolarLimits(double r_max, ImPlotCond cond = ImPlotCond_Once);
// Overrides the polar grid styling. Call between BeginPolarPlot and plotting.
IMPLOT_POLAR_API void SetupPolarStyle(const ImPlotPolarStyle& style);

// Plot data given as parallel (theta, r) arrays. theta in radians, or in
// degrees when ImPlotPolarFlags_Degrees is set. Negative r plots at theta+pi.
// Call multiple times between BeginPolarPlot/EndPolarPlot to overlay series
// on the same polar grid. The D-suffixed overloads take already-converted
// Cartesian (x, y) arrays; the templates below do the (theta, r) -> (x, y)
// conversion.
IMPLOT_POLAR_API void PlotPolarLineD(const char* label_id, const double* theta, const double* r, int count, ImPlotLineFlags flags = 0);
IMPLOT_POLAR_API void PlotPolarScatterD(const char* label_id, const double* theta, const double* r, int count, ImPlotScatterFlags flags = 0);

// Flags of the currently active polar plot (used by the templates below).
IMPLOT_POLAR_API ImPlotPolarFlags GetActiveFlags();

template <typename T>
inline void PlotPolarLine(const char* label_id, const T* theta, const T* r, int count, ImPlotLineFlags flags = 0) {
    static_assert(std::is_floating_point<T>::value, "PlotPolarLine requires a floating point type");
    double* buf = (double*)ImGui::MemAlloc(sizeof(double) * (size_t)count * 2);
    const double scale = (GetActiveFlags() & ImPlotPolarFlags_Degrees) ? IMPLOT_POLAR_PI / 180.0 : 1.0;
    for (int i = 0; i < count; i++) {
        const double t = (double)theta[i] * scale;
        const double rr = (double)r[i];
        buf[i]           = rr * std::cos(t);
        buf[count + i]   = rr * std::sin(t);
    }
    PlotPolarLineD(label_id, buf, buf + count, count, flags);
    ImGui::MemFree(buf);
}

template <typename T>
inline void PlotPolarScatter(const char* label_id, const T* theta, const T* r, int count, ImPlotScatterFlags flags = 0) {
    static_assert(std::is_floating_point<T>::value, "PlotPolarScatter requires a floating point type");
    double* buf = (double*)ImGui::MemAlloc(sizeof(double) * (size_t)count * 2);
    const double scale = (GetActiveFlags() & ImPlotPolarFlags_Degrees) ? IMPLOT_POLAR_PI / 180.0 : 1.0;
    for (int i = 0; i < count; i++) {
        const double t = (double)theta[i] * scale;
        const double rr = (double)r[i];
        buf[i]           = rr * std::cos(t);
        buf[count + i]   = rr * std::sin(t);
    }
    PlotPolarScatterD(label_id, buf, buf + count, count, flags);
    ImGui::MemFree(buf);
}

// True if the most recently ended polar plot was hovered.
IMPLOT_POLAR_API bool IsPolarHovered();
// Mouse position of the most recently ended polar plot as (theta, r).
// theta respects ImPlotPolarFlags_Degrees. Valid after EndPolarPlot.
IMPLOT_POLAR_API ImPlotPoint GetPolarMousePos();
// Convert between polar and pixel coordinates inside an active plot.
IMPLOT_POLAR_API ImPlotPoint PixelsToPolar(const ImVec2& pix);
IMPLOT_POLAR_API ImVec2      PolarToPixels(double theta, double r);
// Radial limit passed to the last SetupPolarLimits call.
IMPLOT_POLAR_API double GetPolarRMax();

} // namespace ImPlotPolar
