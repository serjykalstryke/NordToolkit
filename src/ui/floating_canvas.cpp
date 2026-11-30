#include "ui/floating_canvas.h"
#include "ui/control_renderer.h"

#include <algorithm>
#include <cmath>

#include "ui/painter.h"
#include "ui/button.h"
#include "ui/label.h"
#include "ui/scroll_view.h"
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

    const auto style =
        controlRenderersFor(theme)
            .floatingPanelBackdropStyle.value_or(
                FloatingPanelBackdropStyle{
                    false, 24., 8.
                });

    if (!style.enabled ||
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

    const double padding = style.padding;
    const double sigma = style.blurSigma;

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
    m_panelLabel = label;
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

void FloatingPanel::enableAdaptiveContent(
    double maximumWidth,
    double maximumHeight)
{
    if (!m_expanded ||
        !std::isfinite(maximumWidth) ||
        !std::isfinite(maximumHeight))
        return;

    m_maximumWidth =
        std::max(80., maximumWidth);

    m_maximumHeight =
        std::max(48., maximumHeight);

    if (!m_viewport) {
        // Preserve ownership of all existing controls.
        auto body = m_expanded->takeChild(m_body);

        auto collapse =
            m_expanded->takeChild(m_collapseButton);

        auto oldExpanded =
            takeChild(m_expanded);

        m_expanded = addChild<Column>();

        m_expanded->setSpacing(5.);

        m_expanded->setLayoutHints({
            .fillWidth = true
        });

        m_expanded->setVisible(!m_collapsed);

        m_header = m_expanded->addChild<Row>();

        m_header->setSpacing(5.);

        m_header->setLayoutHints({
            .fillWidth = true
        });

        auto* title =
            m_header->addChild<Label>(
                m_panelLabel);

        title->setWeight(600);

        title->setLayoutHints({
            .fillWidth = true
        });

        m_header->addChild(std::move(collapse));

        m_collapseButton->setLayoutHints({
            .preferredWidth = 32.,
            .preferredHeight = 28.
        });

        m_viewport =
            m_expanded->addChild<ScrollView>();

        m_viewport->setScrollDirections(
            false, true);

        m_viewport->setElastic(false);
        m_viewport->setRevealFocusedChild(true);

        m_viewport->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true,
            .preferredWidth = 0.,
            .preferredHeight = 0.
        });

        m_viewport->setContentView(
            std::move(body));

        // Keep interactive controls clear of the
        // floating vertical scrollbar.
        auto padding = m_body->margins();
        padding.right += 24.;
        m_body->setMargins(padding);

        // The collapse control remains in the
        // stationary header above the viewport.
    }

    requestLayout();
}

FlowLayout* FloatingPanel::addControlGroup()
{
    if (!m_body)
        return nullptr;

    if (!m_viewport)
        enableAdaptiveContent();

    auto* group =
        m_body->addChild<FlowLayout>();

    group->setSpacing(5.);

    group->setPreferredMaximumWidth(
        m_maximumWidth);

    group->setLayoutHints({
        .fillWidth = true
    });

    return group;
}

double FloatingPanel::minimumAdaptiveWidth() const
{
    if (!m_viewport)
        return preferredSize().width;

    double contentWidth = 0.;

    for (const auto& child : m_body->children()) {
        if (!child->isVisible())
            continue;

        const auto& hints =
            child->layoutHints();

        double minimum =
            child->preferredSize().width;

        if (auto* flow =
                dynamic_cast<FlowLayout*>(child.get()))
            minimum = flow->minimumUsableWidth();

        if (hints.minimumWidth >= 0.)
            minimum = hints.minimumWidth;

        contentWidth =
            std::max(contentWidth, minimum);
    }

    return margins().horizontal() +
        std::max(
            m_header->preferredSize().width,
            m_body->margins().horizontal() +
                contentWidth);
}

double FloatingPanel::minimumAdaptiveHeight(
    double width) const
{
    const double natural = heightForWidth(width);

    const double innerWidth = std::max(
        0., width - margins().horizontal());

    const double minimum =
        margins().vertical() +
        m_header->heightForWidth(innerWidth) +
        m_expanded->spacing() +
        48.;

    return std::min(natural, minimum);
}

SizeF FloatingPanel::sizeHint() const
{
    if (!m_viewport || m_collapsed)
        return FrostedSurface::sizeHint();

    const double chrome =
        margins().horizontal();

    const double naturalWidth = std::max(
        m_header->preferredSize().width,
        m_body->preferredSize().width);

    const double width = std::max(
        minimumAdaptiveWidth(),
        std::min(
            m_maximumWidth,
            chrome + naturalWidth));

    return {
        width,
        heightForWidth(width)
    };
}

double FloatingPanel::heightForWidth(
    double width) const
{
    if (!m_viewport || m_collapsed)
        return FrostedSurface::heightForWidth(width);

    const double contentWidth = std::max(
        0., width - margins().horizontal());

    const double chrome =
        margins().vertical() +
        m_header->heightForWidth(contentWidth) +
        m_expanded->spacing();

    const double naturalHeight =
        m_body->heightForWidth(contentWidth);

    const double availableHeight = std::max(
        0., m_maximumHeight - chrome);

    return chrome + std::min(
        naturalHeight, availableHeight);
}

void FloatingPanel::layout()
{
    if (!m_viewport || m_collapsed) {
        FrostedSurface::layout();
        return;
    }

    m_expanded->setGeometry(
        localRect().shrunk(margins()));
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

    controlRenderersFor(theme)
        .paintFloatingPanelShadow(
            painter, localRect(), theme);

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

        if (panel->hasAdaptiveContent() &&
            !panel->isCollapsed()) {

            const double minX = inset;
            const double maxX =
                bounds.width - inset;

            const double minY = m_topInset;
            const double maxY =
                bounds.height - inset;

            const double available =
                std::max(0., maxX - minX);

            const double preferredWidth =
                panel->preferredSize().width;

            const double minimumWidth =
                panel->minimumAdaptiveWidth();

            const double largestWidth =
                std::min(
                    available,
                    preferredWidth);

            std::optional<RectF> placement;

            double bestSizeCost = 0.;
            double bestPositionCost = 0.;

            // Obstacle boundaries define useful
            // horizontal positions and widths.
            std::vector<double> edges{
                minX, maxX
            };

            if (largestWidth >= minimumWidth &&
                maxY > minY) {

                for (const auto& obstacle :
                     obstacles) {

                    edges.push_back(std::clamp(
                        obstacle.x, minX, maxX));

                    edges.push_back(std::clamp(
                        obstacle.right(),
                        minX, maxX));
                }

                std::sort(
                    edges.begin(), edges.end());

                edges.erase(
                    std::unique(
                        edges.begin(), edges.end()),
                    edges.end());

                std::vector<double> widths{
                    largestWidth,
                    minimumWidth
                };

                for (size_t i = 0;
                     i < edges.size(); ++i) {

                    for (size_t j = i + 1;
                         j < edges.size(); ++j) {

                        const double width =
                            std::min(
                                largestWidth,
                                edges[j] - edges[i]);

                        if (width >= minimumWidth)
                            widths.push_back(width);
                    }
                }

                std::sort(
                    widths.begin(), widths.end());

                widths.erase(
                    std::unique(
                        widths.begin(), widths.end()),
                    widths.end());

                for (double width : widths) {
                    if (width <= 0.)
                        continue;

                    const double desiredHeight =
                        panel->heightForWidth(width);

                    const double minimumHeight =
                        panel->minimumAdaptiveHeight(
                            width);

                    if (desiredHeight <= 0.)
                        continue;

                    const double right =
                        maxX - width;

                    double anchorX = minX;
                    bool bottomAnchor = false;

                    switch (panel->anchor()) {
                    case FloatingAnchor::TopRight:
                    case FloatingAnchor::BottomRight:
                        anchorX = right;
                        break;

                    case FloatingAnchor::TopCenter:
                    case FloatingAnchor::BottomCenter:
                        anchorX = (minX + right) / 2.;
                        break;

                    default:
                        break;
                    }

                    switch (panel->anchor()) {
                    case FloatingAnchor::BottomLeft:
                    case FloatingAnchor::BottomCenter:
                    case FloatingAnchor::BottomRight:
                        bottomAnchor = true;
                        break;

                    default:
                        break;
                    }

                    std::vector<double> positions{
                        minX, right, anchorX
                    };

                    for (double edge : edges) {
                        positions.push_back(
                            std::clamp(
                                edge, minX, right));

                        positions.push_back(
                            std::clamp(
                                edge - width,
                                minX, right));
                    }

                    std::sort(
                        positions.begin(),
                        positions.end());

                    positions.erase(
                        std::unique(
                            positions.begin(),
                            positions.end()),
                        positions.end());

                    for (double x : positions) {
                        // Subtract obstacles from the
                        // available vertical intervals.
                        using Interval =
                            std::pair<double, double>;

                        std::vector<Interval> slots{
                            {minY, maxY}
                        };

                        for (const auto& obstacle :
                             obstacles) {

                            if (x >= obstacle.right() ||
                                x + width <= obstacle.x)
                                continue;

                            std::vector<Interval> next;

                            for (const auto& slot :
                                 slots) {

                                if (obstacle.bottom()
                                        <= slot.first ||
                                    obstacle.y
                                        >= slot.second) {

                                    next.push_back(slot);
                                    continue;
                                }

                                if (obstacle.y >
                                    slot.first) {

                                    next.emplace_back(
                                        slot.first,
                                        obstacle.y);
                                }

                                if (obstacle.bottom() <
                                    slot.second) {

                                    next.emplace_back(
                                        obstacle.bottom(),
                                        slot.second);
                                }
                            }

                            slots = std::move(next);
                        }

                        for (const auto& slot : slots) {
                            const double height =
                                std::min(
                                    desiredHeight,
                                    slot.second -
                                        slot.first);

                            if (height < minimumHeight ||
                                height <= 0.)
                                continue;

                            const double anchorY =
                                bottomAnchor
                                    ? maxY - height
                                    : minY;

                            const double y =
                                std::clamp(
                                    anchorY,
                                    slot.first,
                                    slot.second - height);

                            // Prefer usable content area,
                            // then proximity to the anchor.
                            const double sizeCost =
                                .45 * (1. -
                                    width / preferredWidth)
                                + .55 * (1. -
                                    height / desiredHeight);

                            const double dx =
                                x - anchorX;

                            const double dy =
                                y - anchorY;

                            const double positionCost =
                                dx * dx + dy * dy;

                            constexpr double epsilon =
                                1.e-9;

                            if (!placement ||
                                sizeCost <
                                    bestSizeCost - epsilon ||
                                (std::abs(
                                    sizeCost -
                                        bestSizeCost)
                                        <= epsilon &&
                                 positionCost <
                                    bestPositionCost)) {

                                placement = RectF{
                                    x, y, width, height
                                };

                                bestSizeCost = sizeCost;

                                bestPositionCost =
                                    positionCost;
                            }
                        }
                    }
                }
            }

            if (placement) {
                panel->setPlacement(placement);

                obstacles.push_back(
                    placement->adjusted(
                        -gap, -gap, gap, gap));

                continue;
            }

            // Preserve the accessible collapsed
            // control when expansion cannot fit.
            panel->setCollapsed(true);
        }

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

        if (panel->isCollapsed() &&
            !panel->hasAdaptiveContent())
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
