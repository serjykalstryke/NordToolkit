#include "ui/split_view.h"

#include <algorithm>
#include <cmath>

#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"

namespace nord::ui {

namespace {

constexpr double kMinimumLeading = 144.;
constexpr double kMaximumLeading = 400.;
constexpr double kMinimumContent = 240.;
constexpr double kWindowControlInset = 12.;

}

class SplitView::Divider : public View
{
public:
    explicit Divider(SplitView* owner)
        : m_owner(owner)
    {
        setCursorShape(CursorShape::ResizeHorizontal);
        setToolTip("Drag to resize sidebar");
    }

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

protected:
    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();
        const auto bounds = localRect();

        if (bounds.height < 12. ||
            (!m_hovered && !m_dragging &&
             !hasVisibleFocus()))
            return;

        const double length =
            std::min(48., bounds.height - 8.);

        const RectF handle{
            bounds.width / 2 - 1.5,
            (bounds.height - length) / 2,
            3., length
        };

        if (theme.palette) {
            const auto roles = softGlassColors(
                *theme.palette, theme.darkMode);

            painter.fillRoundedRect(
                handle, 1.5, roles.well);

            if (isEnabled()) {
                const double illumination =
                    m_dragging ? 1. :
                    m_hovered ? .44 : .32;

                painter.fillRoundedRect(
                    handle, 1.5,
                    softGlassValueLight(1., theme)
                        .withAlpha(illumination));
            }

            if (hasVisibleFocus()) {
                painter.strokeRoundedRect(
                    handle.adjusted(-1, -2, 1, 2),
                    2., roles.focus);
            }
        } else {
            painter.fillRoundedRect(
                handle, 1.5,
                theme.text.withAlpha(
                    m_dragging ? .9 :
                    m_hovered ? .6 : .25));
        }
    }

    void pointerEnter() override
    {
        m_hovered = true;
        requestPaint();
    }

    void pointerLeave() override
    {
        m_hovered = false;
        requestPaint();
    }

    void pointerPress(
        const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left ||
            !isEnabled())
            return;

        m_dragging = true;

        m_grabOffset = m_owner->mapFromWindow(
            mapToWindow(event.position)).x -
            m_owner->leadingPane()->geometry().width;

        requestPaint();
    }

    void pointerMove(
        const PointerEvent& event) override
    {
        if (!m_dragging)
            return;

        const auto point =
            m_owner->mapFromWindow(
                mapToWindow(event.position));

        const double maximum = std::max(
            kMinimumLeading,
            m_owner->geometry().width -
                kMinimumContent);

        m_owner->setLeadingWidth(
            std::clamp(
                point.x - m_grabOffset,
                kMinimumLeading, maximum));
    }

    void pointerRelease(
        const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left)
            return;

        m_dragging = false;
        requestPaint();
    }

    void enabledChanged() override
    {
        m_dragging = false;
        m_hovered = false;
        requestPaint();
    }

    void focusIn(FocusReason) override
    {
        requestPaint();
    }

    void focusOut() override
    {
        requestPaint();
    }

    bool keyPress(const KeyEvent& event) override
    {
        if (!isEnabled())
            return false;

        const double width =
            m_owner->leadingPane()->geometry().width;

        if (event.key == key::Left)
            m_owner->setLeadingWidth(width - 12.);
        else if (event.key == key::Right)
            m_owner->setLeadingWidth(width + 12.);
        else
            return false;

        return true;
    }

private:
    SplitView* m_owner;
    bool m_hovered = false;
    bool m_dragging = false;
    double m_grabOffset = 0.;
};

SplitView::SplitView()
    : m_leading(addChild<Column>())
    , m_content(addChild<Column>())
    , m_divider(addChild<Divider>(this))
    , m_topControls(addChild<Row>())
{
    m_leading->setClipsChildren(true);
    m_content->setClipsChildren(true);
    m_topControls->setSpacing(5);
}

void SplitView::setLeadingWidth(double width)
{
    if (!std::isfinite(width))
        return;

    width = std::clamp(
        width, kMinimumLeading, kMaximumLeading);

    if (width == m_width)
        return;

    m_width = width;
    requestLayout();
}

void SplitView::setCollapsed(bool collapsed)
{
    if (collapsed == m_collapsed)
        return;

    m_collapsed = collapsed;
    m_divider->setEnabled(!collapsed);
    m_divider->setVisible(!collapsed);
    m_leading->setVisible(!collapsed);

    requestLayout();
}

double SplitView::leadingWidthFor(
    double available) const
{
    available = std::max(
        0., available);

    if (m_collapsed)
        return 0.;

    const double maximum = std::max(
        kMinimumLeading,
        available - kMinimumContent);

    return std::min({
        m_width, maximum, available
    });
}

SizeF SplitView::sizeHint() const
{
    const auto content =
        m_content->preferredSize();

    const auto leading =
        m_leading->preferredSize();

    return {
        (m_collapsed ? 0. : m_width) +
            std::max(kMinimumContent, content.width),
        m_collapsed ? content.height
                    : std::max(leading.height, content.height)
    };
}

void SplitView::layout()
{
    const auto bounds = localRect();

    const double leading =
        leadingWidthFor(bounds.width);

    const double divider = m_collapsed
        ? 0.
        : std::min(
            dividerWidth,
            std::max(0., bounds.width - leading));

    m_leading->setGeometry({
        0, 0, leading, bounds.height
    });

    m_divider->setGeometry({
        std::clamp(
            leading - divider / 2.,
            0.,
            std::max(0., bounds.width - divider)),
        0, divider, bounds.height
    });

    m_content->setGeometry({
        leading, 0,
        std::max(
            0., bounds.width - leading),
        bounds.height
    });

    const auto controls =
        m_topControls->preferredSize();

    m_topControls->setGeometry({
        kWindowControlInset,
        kWindowControlInset,
        controls.width,
        controls.height
    });
}

} // namespace nord::ui
