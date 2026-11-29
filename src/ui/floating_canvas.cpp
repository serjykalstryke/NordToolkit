#include "ui/floating_canvas.h"

#include <algorithm>
#include <cmath>

#include "ui/painter.h"

namespace nord::ui {

FloatingPanel::FloatingPanel(FloatingAnchor anchor)
    : FrostedSurface(FrostedRole::Floating)
    , m_anchor(anchor)
{
    setMargins(Margins::all(6.));
    setSpacing(5.);
    setCornerRadius(12.);
    setDensity(.80);
    setClipsChildren(true);
    setChildClipRadius(12.);
}

void FloatingPanel::setAnchor(FloatingAnchor anchor)
{
    if (anchor == m_anchor)
        return;

    m_anchor = anchor;
    requestLayout();
}

RectF FloatingPanel::visualRect() const
{
    return localRect().adjusted(
        -20., -20., 20., 24.);
}

void FloatingPanel::paint(Painter& painter)
{
    const auto& theme = Theme::current();

    if (theme.palette && !theme.reduceTransparency) {
        painter.drawOuterShadow(
            localRect(),
            12.,
            Corners::Circular,
            6.,
            Color::rgb(0x000000).withAlpha(.38),
            {0., 4.});
    }

    FrostedSurface::paint(painter);
}

FloatingCanvas::FloatingCanvas()
    : m_content(addChild<Column>())
{
    setClipsChildren(true);
    m_content->setClipsChildren(true);
}

FloatingPanel* FloatingCanvas::addPanel(
    FloatingAnchor anchor)
{
    auto* panel = addChild<FloatingPanel>(anchor);

    requestLayout();

    return panel;
}

void FloatingCanvas::setTopInset(double inset)
{
    if (!std::isfinite(inset))
        return;

    inset = std::max(0., inset);

    if (inset == m_topInset)
        return;

    m_topInset = inset;
    requestLayout();
}

SizeF FloatingCanvas::sizeHint() const
{
    return m_content->preferredSize();
}

double FloatingCanvas::heightForWidth(double width) const
{
    return m_content->heightForWidth(width);
}

void FloatingCanvas::layout()
{
    const auto bounds = localRect();

    // Overlay panels never reserve content space.
    m_content->setGeometry(bounds);

    constexpr double inset = 12.;

    for (const auto& child : children()) {
        auto* panel =
            dynamic_cast<FloatingPanel*>(child.get());

        if (!panel || !panel->isVisible())
            continue;

        const auto preferred = panel->preferredSize();

        const double width = std::min(
            preferred.width,
            std::max(0., bounds.width - 2. * inset));

        const double height = std::min(
            panel->heightForWidth(width),
            std::max(0., bounds.height - 2. * inset));

        double x = inset;
        double y = m_topInset;

        switch (panel->anchor()) {
        case FloatingAnchor::TopCenter:
        case FloatingAnchor::BottomCenter:
            x = (bounds.width - width) / 2.;
            break;

        case FloatingAnchor::TopRight:
        case FloatingAnchor::BottomRight:
            x = bounds.width - width - inset;
            break;

        default:
            break;
        }

        switch (panel->anchor()) {
        case FloatingAnchor::BottomLeft:
        case FloatingAnchor::BottomCenter:
        case FloatingAnchor::BottomRight:
            y = bounds.height - height - inset;
            break;

        default:
            break;
        }

        panel->setGeometry({
            std::clamp(
                x, 0., std::max(0., bounds.width - width)),
            std::clamp(
                y, 0., std::max(0., bounds.height - height)),
            width,
            height
        });
    }
}

} // namespace nord::ui
