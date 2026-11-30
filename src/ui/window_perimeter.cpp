#include "ui/window_perimeter.h"

#include <algorithm>

#include "ui/painter.h"
#include "ui/path.h"
#include "ui/control_renderer.h"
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
    controlRenderersFor(theme)
        .paintWindowPerimeter(
            painter, bounds, radius,
            active, states, theme);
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
