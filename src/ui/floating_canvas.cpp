#include "ui/floating_canvas.h"

#include <algorithm>
#include <cmath>

#include "ui/painter.h"
#include "ui/button.h"
#include <utility>
#include <vector>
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


void FloatingPanel::configureCollapse(std::string label)
{
    m_expanded = addChild<Row>();
    m_expanded->setSpacing(5.);
    m_expanded->setLayoutHints({
        .fillWidth = true
    });

    m_body = m_expanded->addChild<Column>();
    m_body->setSpacing(5.);

    m_collapseButton =
        m_expanded->addChild<Button>("›");

    m_collapseButton->setName("Collapse panel");
    m_collapseButton->setToolTip("Collapse " + label);

    m_collapseButton->onClicked = [this] {
        setCollapsed(true);
    };

    m_expandButton = addChild<Button>(label);

    m_expandButton->setName("Expand " + label);
    m_expandButton->setToolTip("Expand " + label);
    m_expandButton->setVisible(false);

    m_expandButton->onClicked = [this] {
        setCollapsed(false);
    };
}

void FloatingPanel::setCollapsed(bool collapsed)
{
    if (!m_expanded || collapsed == m_collapsed)
        return;

    const bool transferFocus =
        m_expandButton->hasFocus() ||
        m_collapseButton->hasFocus();

    m_collapsed = collapsed;

    m_expanded->setVisible(!collapsed);
    m_expandButton->setVisible(collapsed);

    if (transferFocus) {
        (collapsed
            ? m_expandButton
            : m_collapseButton)->setFocus();
    }

    requestLayout();
}

void FloatingPanel::setRequestedVisible(bool visible)
{
    m_suppressed = false;
    View::setVisible(visible);

    if (!visible)
        stopWatching();

    requestLayout();
}

void FloatingPanel::setPlacement(
    std::optional<RectF> bounds)
{
    m_suppressed = !bounds.has_value();

    if (bounds) {
        setGeometry(*bounds);
        View::setVisible(true);
    } else {
        View::setVisible(false);
        stopWatching();
    }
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


FloatingPanel* FloatingCanvas::addCollapsiblePanel(
    FloatingAnchor anchor,
    std::string label)
{
    auto* panel = addPanel(anchor);
    panel->configureCollapse(std::move(label));
    return panel;
}

void FloatingCanvas::setProtectedRect(
    std::optional<RectF> rect)
{
    if (rect == m_protectedRect)
        return;

    m_protectedRect = rect;
    requestLayout();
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


static bool floatingOverlaps(RectF a, RectF b)
{
    return a.x < b.right() &&
           a.right() > b.x &&
           a.y < b.bottom() &&
           a.bottom() > b.y;
}

void FloatingCanvas::layout()
{
    const auto bounds = localRect();

    m_content->setGeometry(bounds);

    constexpr double inset = 12.;
    constexpr double gap = 8.;

    std::vector<RectF> obstacles;

    if (m_protectedRect) {
        obstacles.push_back(
            m_protectedRect->adjusted(
                -12., -12., 12., 12.));
    }

    for (const auto& child : children()) {
        auto* panel =
            dynamic_cast<FloatingPanel*>(child.get());

        if (!panel || !panel->requestedVisible())
            continue;

        const auto preferred = panel->preferredSize();

        const double width = preferred.width;
        const double height = std::max(
            preferred.height,
            panel->heightForWidth(width));

        const double left = inset;
        const double right =
            bounds.width - width - inset;

        const double top = m_topInset;
        const double bottom =
            bounds.height - height - inset;

        if (width <= 0. || height <= 0. ||
            right < left || bottom < top) {
            panel->setPlacement(std::nullopt);
            continue;
        }

        double preferredX = left;
        double preferredY = top;

        switch (panel->anchor()) {
        case FloatingAnchor::TopCenter:
        case FloatingAnchor::BottomCenter:
            preferredX = (left + right) / 2.;
            break;

        case FloatingAnchor::TopRight:
        case FloatingAnchor::BottomRight:
            preferredX = right;
            break;

        default:
            break;
        }

        switch (panel->anchor()) {
        case FloatingAnchor::BottomLeft:
        case FloatingAnchor::BottomCenter:
        case FloatingAnchor::BottomRight:
            preferredY = bottom;
            break;

        default:
            break;
        }

        if (panel->isCollapsed())
            preferredX = right;

        std::vector<double> xs{
            preferredX, left, right,
            (left + right) / 2.
        };

        std::vector<double> ys{
            preferredY, top, bottom
        };

        for (const auto& obstacle : obstacles) {
            xs.push_back(obstacle.x - width);
            xs.push_back(obstacle.right());

            ys.push_back(obstacle.y - height);
            ys.push_back(obstacle.bottom());
        }

        if (panel->isCollapsed())
            xs = {right};

        std::optional<RectF> best;
        double bestCost = 0.;

        for (double x : xs) {
            for (double y : ys) {
                RectF candidate{
                    std::clamp(x, left, right),
                    std::clamp(y, top, bottom),
                    width,
                    height
                };

                const bool blocked = std::any_of(
                    obstacles.begin(),
                    obstacles.end(),
                    [&](RectF obstacle) {
                        return floatingOverlaps(
                            candidate, obstacle);
                    });

                if (blocked)
                    continue;

                const double dx =
                    candidate.x - preferredX;

                const double dy =
                    candidate.y - preferredY;

                const double cost =
                    dx * dx + dy * dy;

                if (!best || cost < bestCost) {
                    best = candidate;
                    bestCost = cost;
                }
            }
        }

        panel->setPlacement(best);

        if (best) {
            obstacles.push_back(
                best->adjusted(
                    -gap, -gap, gap, gap));
        }
    }
}

} // namespace nord::ui
