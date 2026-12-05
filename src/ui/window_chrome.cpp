#include "ui/window_chrome.h"

#include <algorithm>

#include "ui/frosted_surface.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/softglass_palette.h"
#include "ui/theme.h"

namespace nord::ui {

namespace {

class ChromeSidebar final : public Sidebar
{
protected:
    void paint(Painter&) override {}
};

}

WindowChrome::WindowChrome()
{
    m_sidebar = leadingPane()->addChild<ChromeSidebar>();

    m_sidebar->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    m_sidebar->setMargins({12, 50, 12, 12});
}

void WindowChrome::layout()
{
    SplitView::layout();

    constexpr double frame = 6.;
    constexpr double radius = 10.;

    const auto content = contentPane()->geometry();

    const double left = isCollapsed() ? frame : 0.;
    const double top = isCollapsed() ? 42. : frame;

    contentPane()->setGeometry({
        content.x + left,
        content.y + top,
        std::max(0., content.width - left - frame),
        std::max(0., content.height - top - frame)
    });

    contentPane()->setClipsChildren(true);
    contentPane()->setChildClipRadius(radius);

    auto* owner = window();

    if (!owner || !m_sidebar)
        return;

    const auto& theme = Theme::current();

    const bool available =
        theme.palette.has_value() &&
        !theme.reduceTransparency &&
        owner->backgroundGlassAvailable();

    m_sidebar->setBackdropAvailable(available);

    if (available != m_glassActive) {
        m_glassActive = available;

        if (available) {
            owner->setBackgroundColor(
                Color::rgb(0x000000).withAlpha(0));

            owner->setTranslucentSubpixelText(false);
        } else {
            owner->setBackgroundGlass(std::nullopt);
            owner->setBackgroundBlurShape(Path{});
            owner->setBackgroundBlur({}, 0.);
            owner->setBackgroundColor(std::nullopt);
            owner->setTranslucentSubpixelText(true);

            m_lastGlass.reset();
            m_lastBounds.reset();
            m_lastContentBounds.reset();
        }
    }

    if (!available)
        return;

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    GlassMaterial glass;

    glass.blurSigma = 24.;
    glass.bevel = 8.;
    glass.depth = 10.;
    glass.displacement = 4.;
    glass.chroma = .01;
    glass.saturation = .78;

    glass.tintRed = roles.navigation.r / 255.;
    glass.tintGreen = roles.navigation.g / 255.;
    glass.tintBlue = roles.navigation.b / 255.;
    glass.tintAlpha = .16;

    if (!m_lastGlass || *m_lastGlass != glass) {
        owner->setBackgroundGlass(glass);
        m_lastGlass = glass;
    }

    const auto bounds = localRect();
    const auto inner = contentPane()->geometry();

    if (!m_lastBounds || *m_lastBounds != bounds ||
        !m_lastContentBounds ||
        *m_lastContentBounds != inner) {

        Path outerShape;
        outerShape.addRoundedRect(
            bounds,
            theme.windowRadius,
            theme.windowRadius);

        Path contentShape;
        contentShape.addRoundedRect(
            inner, radius, radius);

        owner->setBackgroundBlur(
            bounds, theme.windowRadius);

        owner->setBackgroundBlurShape(
            outerShape.subtracted(contentShape));

        m_lastBounds = bounds;
        m_lastContentBounds = inner;
    }
}

void WindowChrome::paint(Painter& painter)
{
    const auto& theme = Theme::current();

    paintFrostedSurface(
        painter,
        localRect(),
        theme.windowRadius,
        FrostedRole::Navigation,
        .48,
        m_glassActive,
        theme);

    painter.fillRoundedRect(
        contentPane()->geometry(),
        10.,
        theme.background);
}

} // namespace nord::ui
