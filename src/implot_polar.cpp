// implot_polar.cpp — implementation of the polar plot extension. See implot_polar.h.

#include "implot_polar/implot_polar.h"

#include "implot_internal.h" // GetStyleColorVec4: resolves IMPLOT_AUTO_COL entries

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ImPlotPolar {

namespace {

struct PolarState {
    bool              active       = false;
    ImPlotPolarFlags  flags        = 0;
    ImPlotPolarStyle  style;
    double            r_max        = 1.0;
    bool              grid_drawn   = false;
    bool              last_hovered = false;
    double            mouse_theta  = 0.0;
    double            mouse_r      = 0.0;
    double            data_r_max   = 0.0; // max radius of plotted items, for double-click fit
};

PolarState g;

ImU32 ResolveColor(ImU32 col, ImPlotCol fallback) {
    if (col != 0)
        return col;
    // GetStyleColorU32 resolves IMPLOT_AUTO_COL entries; reading
    // GetStyle().Colors[] directly would yield alpha=0 for auto colors.
    return ImGui::GetColorU32(ImPlot::GetStyleColorVec4(fallback)); // resolves auto colors
}

// Formats an angle as a fraction of pi when it is a multiple of pi/12
// (e.g. "pi/2", "3pi/4", "pi", "2pi"), otherwise as a plain radian number.
// den is the spoke count, so any division (pi/4 steps with 8 spokes, etc.)
// labels as an exact fraction of pi. ASCII "pi" is used so the ImGui
// default font can render it.
void FormatAngleRad(char* buf, size_t n, double theta, int den) {
    const double t = theta / IMPLOT_POLAR_PI; // in [0, 2]
    const int num = (int)lround(t * den);
    if (std::fabs(t * den - num) < 1e-9 && num >= 0) {
        int a = num, b = den;
        while (b != 0) { const int tmp = a % b; a = b; b = tmp; } // gcd
        const int rn = num / a, rd = den / a;
        if (rd == 1)
            std::snprintf(buf, n, "%dpi", rn);
        else if (rn == 1)
            std::snprintf(buf, n, "pi/%d", rd);
        else
            std::snprintf(buf, n, "%dpi/%d", rn, rd);
    } else {
        std::snprintf(buf, n, "%.2f", theta);
    }
}

void FormatAngle(char* buf, size_t n, double theta, int den) {
    if (g.flags & ImPlotPolarFlags_Degrees)
        std::snprintf(buf, n, "%.0f deg", theta * 180.0 / IMPLOT_POLAR_PI);
    else
        FormatAngleRad(buf, n, theta, den);
}

// Unit vector for angle a (radians, math convention: 0 = +x, CCW positive)
// in PIXEL space, where y points down — hence the negated sin.
ImVec2 AngDir(double a) {
    return ImVec2((float)std::cos(a), -(float)std::sin(a));
}

// ImPlot anchors wheel zoom at the mouse, which would drag the origin off
// the plot center. For a polar plot the origin must stay centered, so
// re-center the visible range on (0,0), preserving the zoom magnitude (this
// also cancels panning). Uses the axis ranges directly because
// SetupAxesLimits(Cond_Always) would lock user input entirely. Must run
// after setup is locked (i.e. from the first Plot call or EndPolarPlot),
// because GetPlotLimits locks setup.
void RecenterOrigin() {
    if (GImPlot->CurrentPlot == nullptr)
        return;
    const ImPlotRect lim = ImPlot::GetPlotLimits();
    const double r = std::max((lim.X.Max - lim.X.Min) * 0.5,
                              (lim.Y.Max - lim.Y.Min) * 0.5);
    if (r > 1e-12) {
        GImPlot->CurrentPlot->Axes[ImAxis_X1].SetRange(-r, r);
        GImPlot->CurrentPlot->Axes[ImAxis_Y1].SetRange(-r, r);
    }
}

// Draws circles, spokes and labels on the plot draw list. Must run after the
// setup phase and before any data items so the grid stays under the data.
void DrawGrid() {
    RecenterOrigin();
    if (g.grid_drawn)
        return;
    g.grid_drawn = true;

    if (g.flags & (ImPlotPolarFlags_NoGrid | ImPlotPolarFlags_NoLabels))
        return;

    ImDrawList* dl = ImPlot::GetPlotDrawList();
    if (dl == nullptr)
        return;

    const ImPlotPolarStyle& st = g.style;
    const ImVec2 plot_pos  = ImPlot::GetPlotPos();
    const ImVec2 plot_size = ImPlot::GetPlotSize();
    const ImVec2 center    = ImPlot::PlotToPixels(0.0, 0.0);

    // Rim radius in pixels: the largest circle around the center that still
    // fits inside the plot rectangle (Equal flag keeps units/pixel square).
    const float font_size = ImGui::GetFontSize();
    float rim = center.x - plot_pos.x;
    rim = std::min(rim, plot_pos.x + plot_size.x - center.x);
    rim = std::min(rim, center.y - plot_pos.y);
    rim = std::min(rim, plot_pos.y + plot_size.y - center.y);
    if (!(g.flags & ImPlotPolarFlags_NoLabels))
        rim -= st.LabelPadding + font_size;
    if (rim <= 4.0f)
        return;

    const ImU32 grid_col  = ResolveColor(st.GridColor,  ImPlotCol_AxisGrid);
    const ImU32 spoke_col = ResolveColor(st.SpokeColor, ImPlotCol_AxisGrid);
    const ImU32 text_col  = ResolveColor(st.TextColor,  ImPlotCol_AxisText);

    // Grid geometry follows the CURRENT axis ranges, so it tracks zoom/pan.
    // With ImPlotFlags_Equal the pixels per data unit are identical on both
    // axes; r_vis is only used as a sanity check.
    const ImPlotRect lim = ImPlot::GetPlotLimits();
    const double r_vis = std::max(std::max(std::fabs(lim.X.Min), std::fabs(lim.X.Max)),
                                  std::max(std::fabs(lim.Y.Min), std::fabs(lim.Y.Max)));
    const ImVec2 p_unit = ImPlot::PlotToPixels(0.0, 1.0);
    const double px_per_unit = std::fabs(p_unit.y - center.y);
    if (!(px_per_unit > 1e-6) || !(r_vis > 0.0))
        return;
    const float spoke_len = std::sqrt(plot_size.x * plot_size.x + plot_size.y * plot_size.y);

    // Ring spacing is FIXED in data units, so zooming makes the rings move in
    // pixel space: zoom in and they spread apart with fewer visible; zoom out
    // and more rings appear. Explicit st.RadialStep wins; otherwise a nice
    // 1/2/5 x 10^n step is derived from r_max (~RadialDivisions rings across).
    double step = st.RadialStep;
    if (!(step > 0.0)) {
        const double raw = g.r_max / (double)st.RadialDivisions;
        const double mag = std::pow(10.0, std::floor(std::log10(raw)));
        const double norm = raw / mag;
        step = ((norm < 1.5) ? 1.0 : (norm < 3.5) ? 2.0 : (norm < 7.5) ? 5.0 : 10.0) * mag;
    }
    const int n_rings = std::min((int)std::ceil(spoke_len / (float)(step * px_per_unit)) + 1, 64);

    // Concentric rings (radial grid) + angular spokes, clipped to the plot.
    if (!(g.flags & ImPlotPolarFlags_NoGrid)) {
        ImPlot::PushPlotClipRect();
        for (int i = 1; i <= n_rings; i++) {
            const double r_data = step * (double)i;
            const float rad = (float)(r_data * px_per_unit);
            if (rad > spoke_len)
                break;
            dl->AddNgon(center, rad, grid_col, st.CircleSegments, st.GridWeight);
        }
        for (int k = 0; k < st.AngularDivisions; k++) {
            const double a = 2.0 * IMPLOT_POLAR_PI * (double)k / (double)st.AngularDivisions;
            const ImVec2 dir = AngDir(a);
            dl->AddLine(center, ImVec2(center.x + dir.x * spoke_len, center.y + dir.y * spoke_len), spoke_col, st.SpokeWeight);
        }
        ImPlot::PopPlotClipRect();
    }

    if (g.flags & ImPlotPolarFlags_NoLabels)
        return;

    // Angular labels just outside the rim (rim = largest circle fitting the
    // plot rect, so the labels stay inside the frame at any zoom level).
    for (int k = 0; k < st.AngularDivisions; k++) {
        const double a = 2.0 * IMPLOT_POLAR_PI * (double)k / (double)st.AngularDivisions;
        const ImVec2 dir = AngDir(a);
        char buf[32];
        FormatAngle(buf, sizeof(buf), a, st.AngularDivisions);
        const ImVec2 ts = ImGui::CalcTextSize(buf);
        const ImVec2 lp(center.x + dir.x * (rim + st.LabelPadding + font_size * 0.5f) - ts.x * 0.5f,
                        center.y + dir.y * (rim + st.LabelPadding + font_size * 0.5f) - ts.y * 0.5f);
        dl->AddText(lp, text_col, buf);
    }

    // Radial labels along one spoke, at the same fixed data steps as the rings.
    const double ral = st.RadialLabelAngle;
    const ImVec2 rdir = AngDir(ral);
    ImPlot::PushPlotClipRect();
    for (int i = 1; i <= n_rings; i++) {
        const double r_data = step * (double)i;
        const float rad = (float)(r_data * px_per_unit);
        if (rad > spoke_len)
            break;
        const ImVec2 pp(center.x + rdir.x * rad, center.y + rdir.y * rad);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.3g", r_data);
        const ImVec2 ts = ImGui::CalcTextSize(buf);
        dl->AddText(ImVec2(pp.x + 4.0f, pp.y - ts.y * 0.5f), text_col, buf);
    }
    ImPlot::PopPlotClipRect();
}

} // anonymous namespace

bool BeginPolarPlot(const char* title_id, const ImVec2& size, ImPlotPolarFlags flags) {
    // NoMenus is always set: the stock ImPlot context menu only offers
    // Cartesian actions (box select, axis ranges, etc.) that make no sense
    // for a polar plot.
    ImPlotFlags pflags = ImPlotFlags_Equal | ImPlotFlags_NoMenus; // Equal: same units/pixel on both axes so circles stay circular
    if (flags & ImPlotPolarFlags_NoTitle)  pflags |= ImPlotFlags_NoTitle;
    if (flags & ImPlotPolarFlags_NoLegend) pflags |= ImPlotFlags_NoLegend;
    if (flags & ImPlotPolarFlags_NoInputs) pflags |= ImPlotFlags_NoInputs;

    if (!ImPlot::BeginPlot(title_id, size, pflags))
        return false;

    g.active     = true;
    g.data_r_max = 0.0;
    g.flags      = flags;
    g.style      = ImPlotPolarStyle();
    g.r_max      = 1.0;
    g.grid_drawn = false;

    // Hide the Cartesian axes; the polar grid replaces them.
    ImPlot::SetupAxis(ImAxis_X1, nullptr, ImPlotAxisFlags_NoDecorations);
    ImPlot::SetupAxis(ImAxis_Y1, nullptr, ImPlotAxisFlags_NoDecorations);
    // Default symmetric limits; override with SetupPolarLimits().
    ImPlot::SetupAxesLimits(-1.0, 1.0, -1.0, 1.0, ImPlotCond_Once);
    return true;
}

void EndPolarPlot() {
    if (!g.active)
        return;
    DrawGrid(); // fallback when nothing was plotted
    g.last_hovered = ImPlot::IsPlotHovered();
    const ImPlotPoint m = ImPlot::GetPlotMousePos();
    g.mouse_theta = std::atan2(m.y, m.x);
    g.mouse_r     = std::sqrt(m.x * m.x + m.y * m.y);

    // Double-click fit: ImPlot would fit the Cartesian bounding box of the
    // data, which is wrong for polar data. Fit to the maximum data RADIUS
    // instead, so the whole curve sits inside the grid rings, and suppress
    // ImPlot's own fit.
    ImPlotPlot* plot = GImPlot->CurrentPlot;
    if (plot != nullptr && plot->FitThisFrame) {
        const double R = (g.data_r_max > 1e-12) ? g.data_r_max * 1.1 : g.r_max;
        plot->Axes[ImAxis_X1].SetRange(-R, R);
        plot->Axes[ImAxis_Y1].SetRange(-R, R);
        plot->FitThisFrame = false;
        for (int i = 0; i < ImAxis_COUNT; i++)
            plot->Axes[i].FitThisFrame = false;
    }
    ImPlot::EndPlot();
    g.active = false;
}

void SetupPolarLimits(double r_max, ImPlotCond cond) {
    if (!g.active || !(r_max > 0.0))
        return;
    g.r_max = r_max;
    ImPlot::SetupAxesLimits(-r_max, r_max, -r_max, r_max, cond);
}

void SetupPolarStyle(const ImPlotPolarStyle& style) {
    if (g.active)
        g.style = style;
}

// theta/r here are already Cartesian (x, y) from the template wrapper.
void TrackRadius(const double* x, const double* y, int count) {
    for (int i = 0; i < count; i++) {
        const double rr = std::hypot(x[i], y[i]);
        if (rr > g.data_r_max)
            g.data_r_max = rr;
    }
}

void PlotPolarLineD(const char* label_id, const double* theta, const double* r, int count, ImPlotLineFlags flags) {
    if (!g.active || count <= 0)
        return;
    TrackRadius(theta, r, count);
    DrawGrid();
    if (g.flags & ImPlotPolarFlags_Loop)
        flags |= ImPlotLineFlags_Loop;
    ImPlot::PlotLine(label_id, theta, r, count, flags);
}

void PlotPolarScatterD(const char* label_id, const double* theta, const double* r, int count, ImPlotScatterFlags flags) {
    if (!g.active || count <= 0)
        return;
    TrackRadius(theta, r, count);
    DrawGrid();
    ImPlot::PlotScatter(label_id, theta, r, count, flags);
}

ImPlotPolarFlags GetActiveFlags() {
    return g.flags;
}

bool IsPolarHovered() {
    return g.last_hovered;
}

ImPlotPoint GetPolarMousePos() {
    double t = g.mouse_theta;
    if (g.flags & ImPlotPolarFlags_Degrees)
        t = t * 180.0 / IMPLOT_POLAR_PI;
    return ImPlotPoint(t, g.mouse_r);
}

ImPlotPoint PixelsToPolar(const ImVec2& pix) {
    const ImPlotPoint p = ImPlot::PixelsToPlot(pix);
    double t = std::atan2(p.y, p.x);
    if (g.flags & ImPlotPolarFlags_Degrees)
        t = t * 180.0 / IMPLOT_POLAR_PI;
    return ImPlotPoint(t, std::sqrt(p.x * p.x + p.y * p.y));
}

ImVec2 PolarToPixels(double theta, double r) {
    const double scale = (g.flags & ImPlotPolarFlags_Degrees) ? IMPLOT_POLAR_PI / 180.0 : 1.0;
    const double t = theta * scale;
    return ImPlot::PlotToPixels(r * std::cos(t), r * std::sin(t));
}

double GetPolarRMax() {
    return g.r_max;
}

} // namespace ImPlotPolar
