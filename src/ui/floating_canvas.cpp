#include "ui/floating_canvas.h"

#include <algorithm>
#include <cmath>

#include "ui/painter.h"
#include "ui/application.h"
#include "ui/text_context.h"
#include "ui/window.h"

#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRegion.h"
#include "include/core/SkSurface.h"
#include "include/effects/SkImageFilters.h"


namespace nord::ui {

FloatingPanel::FloatingPanel(FloatingAnchor anchor)
    : FrostedSurface(FrostedRole::Floating)
    , m_anchor(anchor)
{
    setMargins(Margins::all(6.));
    setSpacing(5.);
    setCornerRadius(12.);
    setDensity(.68);
    setClipsChildren(true);
    setChildClipRadius(12.);
}

FloatingPanel::~FloatingPanel()
{
    stopWatching();
}

void FloatingPanel::stopWatching()
{
    if (!m_watchedWindow)
        return;

    if (auto* app = Application::instance()) {
        const auto& windows = app->windows();

        if (std::find(
                windows.begin(),
                windows.end(),
                m_watchedWindow) != windows.end()) {
            m_watchedWindow->unwatchDamage(this);
        }
    }

    m_watchedWindow = nullptr;
}

bool FloatingPanel::paintBackdrop(Painter& painter)
{
    const auto& theme = Theme::current();

    auto* owner = window();
    auto* canvas = dynamic_cast<FloatingCanvas*>(parent());

    if (!theme.palette ||
        theme.reduceTransparency ||
        !owner || !canvas) {
        stopWatching();
        return false;
    }

    // The initial implementation samples panels
    // in ordinary, untransformed application layouts.
    for (const View* view = this; view; view = view->parent()) {
        if (view->isLayered() ||
            !view->transform().isIdentity()) {
            stopWatching();
            return false;
        }
    }

    const auto bounds = localRect();

    if (bounds.width < 2. || bounds.height < 2.)
        return false;

    constexpr double padding = 24.;
    constexpr double sigma = 8.;

    const double scale = painter.scale();

    const int width = int(std::ceil(
        (bounds.width + padding * 2.) * scale));

    const int height = int(std::ceil(
        (bounds.height + padding * 2.) * scale));

    const auto info =
        SkImageInfo::MakeN32Premul(width, height);

    const auto props =
        Application::instance()->text().surfaceProps(false);

    auto surface =
        painter.canvas()->makeSurface(info, &props);

    if (!surface && !painter.canvas()->recordingContext())
        surface = SkSurfaces::Raster(info, &props);

    if (!surface)
        return false;

    if (owner != m_watchedWindow) {
        stopWatching();
        m_watchedWindow = owner;
    }

    const auto position = mapToWindow({});

    const auto sourceRect = SkIRect::MakeLTRB(
        int(std::floor((position.x - padding) * scale)),
        int(std::floor((position.y - padding) * scale)),
        int(std::ceil(
            (position.x + bounds.width + padding) * scale)),
        int(std::ceil(
            (position.y + bounds.height + padding) * scale)));

    owner->watchDamage(
        this, canvas->content(), sourceRect, true);

    // Render only the content subtree, excluding all
    // floating panels. This avoids recursive sampling.
    surface->getCanvas()->clear(theme.background.argb());

    Painter source(surface->getCanvas(), scale);

    source.translate({
        padding - geometry().x,
        padding - geometry().y
    });

    const SkRegion region(
        SkIRect::MakeWH(width, height));

    canvas->content()->paintTree(source, &region);

    auto image = surface->makeImageSnapshot();

    if (!image)
        return false;

    SkPaint paint;

    paint.setAlphaf(float(painter.opacity()));

    paint.setImageFilter(
        SkImageFilters::Blur(
            float(sigma * scale),
            float(sigma * scale),
            SkTileMode::kClamp,
            nullptr));

    painter.save();
    painter.clipRoundedRect(bounds, 12.);

    const auto offset = painter.offset();

    painter.canvas()->drawImage(
        image,
        float(std::round((offset.x - padding) * scale)),
        float(std::round((offset.y - padding) * scale)),
        SkSamplingOptions(),
        &paint);

    painter.restore();

    return true;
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

    paintSurface(painter, paintBackdrop(painter));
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
