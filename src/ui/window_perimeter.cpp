#include "ui/window_perimeter.h"

#include <algorithm>

#include "ui/painter.h"
#include "ui/path.h"
#include "ui/softglass_palette.h"
#include "ui/window.h"

namespace nord::ui {

void paintWindowPerimeter(
    Painter& painter,
    RectF bounds,
    double radius,
    bool active,
    const WindowStates& states,
    const Theme& theme)
{
    if (!theme.palette ||
        states.maximized ||
        states.fullScreen ||
        states.tiled)
        return;

    if (bounds.width < 8. ||
        bounds.height < 8.)
        return;

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    radius = std::clamp(
        radius, 0.,
        std::min(bounds.width, bounds.height) / 2.);

    // The perimeter is an optical edge inside
    // the window, not an additional frame.
    const auto outer =
        bounds.adjusted(1., 1., -1., -1.);

    const auto inner =
        bounds.adjusted(3., 3., -3., -3.);

    const double outerRadius =
        std::max(0., radius - 1.);

    const double innerRadius =
        std::max(0., radius - 3.);

    Path edge;

    edge.setFillRule(Path::FillRule::EvenOdd);

    edge.addRoundedRect(
        outer, outerRadius, outerRadius);

    edge.addRoundedRect(
        inner, innerRadius, innerRadius);

    if (theme.reduceTransparency) {
        painter.fillPath(
            edge,
            active ? roles.border : roles.well);

        return;
    }

    // Ambient light reflects off the upper glass
    // shoulder and falls into shadow at the base.
    const double strength = active ? 1. : .40;

    painter.fillPath(
        edge,
        LinearGradient{
            outer.topLeft(),
            {outer.right(), outer.bottom()},
            {
                {0., roles.rim.withAlpha(.68 * strength)},
                {.20, roles.rim.withAlpha(.42 * strength)},
                {.52, roles.rim.withAlpha(.15 * strength)},
                {.82, roles.shadow.withAlpha(.24 * strength)},
                {1., roles.shadow.withAlpha(.50 * strength)}
            }
        });

    // Fine inner reflection suggests thickness.
    painter.strokeRoundedRect(
        inner,
        innerRadius,
        roles.rim.withAlpha(.11 * strength));
}

WindowPerimeter::WindowPerimeter(double radius)
    : m_radius(radius)
{
}

void WindowPerimeter::paint(Painter& painter)
{
    auto* owner = window();

    if (!owner)
        return;

    paintWindowPerimeter(
        painter,
        localRect(),
        m_radius,
        owner->isActive(),
        owner->states());
}

} // namespace nord::ui
