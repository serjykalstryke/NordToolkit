// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/color_provider.h"
#include "ui/segmented_control.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "base/event_loop.h"
#include "ui/application.h"
#include "ui/keys.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/control_renderer.h"
#include "ui/softglass_material.h"

namespace nord::ui {

// 32 high inside a padding of 2, the plate 2 inside its button. A tab bar: a
// tab button high, a medium icon and a small spacing, without padding.
static constexpr double kSegmentedHeight = 32;
static constexpr double kTabHeight = 38;
static constexpr double kSegmentedPadding = 2;
static constexpr std::chrono::milliseconds kPressDelay{50};

class SegmentedControl::Segment : public View
{
public:
    Segment(SegmentedControl* control, std::string text)
        : m_control(control)
        , m_label(addChild<Label>(std::move(text)))
    {
        // The label is plain text, coloured rather than faded.
        m_label->setFadesWhenDisabled(false);
        m_label->setTextAlignment(Label::TextAlignment::Center);
        m_label->setVerticallyCentered(true);
        m_icon = addChild<Icon>("", 18.);
        m_icon->setVisible(false);

        if (m_control->m_style == Style::Options) {
            m_label->setWeight(600);
            m_label->setElide(Label::Elide::Right);
        }

        setTracksHover(true);
    }

    Label* label() const { return m_label; }
    Icon* icon() const { return m_icon; }

    double contentWidth() const
    {
        return m_label->sizeHint().width +
            (m_icon->isVisible()
                ? 18. + Theme::current().smallSpacing
                : 0.);
    }
    bool acceptsFocus() const override { return true; }

    void updateLabelGeometry()
    {
        const auto& theme = Theme::current();

        const int i = index();

        const auto material =
            !m_control->isEnabled()
                ? SoftGlassMaterial::Disabled :
            i == m_control->m_pressed
                ? SoftGlassMaterial::Pressed :
            i == m_control->m_current
                ? SoftGlassMaterial::Engaged :
            SoftGlassMaterial::Resin;

        const auto face =
            localRect().adjusted(2, 2, -2, -2);

        const double radius =
            m_control->m_style == Style::Options
                ? face.height / 2.
                : theme.mediumRadius;

        const double dy = softGlassContentOffset(
            face, radius, material, theme);

        if (m_icon->isVisible()) {
            const double gap = theme.smallSpacing;

            const double available =
                std::max(0., localRect().width - 16.);

            const double textWidth = std::min(
                m_label->sizeHint().width,
                std::max(0., available - 18. - gap));

            const double total =
                18. + gap + textWidth;

            const double x =
                (localRect().width - total) / 2.;

            m_icon->setGeometry({
                x,
                (localRect().height - 18.) / 2. + dy,
                18., 18.
            });

            m_label->setGeometry({
                x + 18. + gap,
                dy,
                textWidth,
                localRect().height
            });
        } else {
            m_label->setGeometry(
                localRect().adjusted(0, dy, 0, dy));
        }
    }

protected:
    void layout() override
    {
        updateLabelGeometry();
    }

    bool keyPress(const KeyEvent& event) override
    {
        if (event.key != key::Space || event.modifiers != NoModifier)
            return false;
        m_control->setPressed(index());
        return true;
    }

    bool keyRelease(const KeyEvent& event) override
    {
        if (event.key != key::Space || m_control->m_pressed != index())
            return false;
        m_control->setPressed(-1);
        m_control->pick(index());
        return true;
    }

    void hoverChanged() override
    {
        m_control->requestPaint();
    }

    void focusIn(FocusReason) override
    {
        m_control->requestPaint();
    }

    void focusOut() override
    {
        m_control->requestPaint();
        if (m_control->m_pressed == index())
            m_control->setPressed(-1);
    }

private:
    int index() const
    {
        const auto& segments = m_control->m_segments;
        return int(std::find(segments.begin(), segments.end(), this) - segments.begin());
    }

    SegmentedControl* m_control;
    Label* m_label;
    Icon* m_icon = nullptr;
};

SegmentedControl::SegmentedControl(std::vector<std::string> items, Style style)
    : m_style(style)
    , m_contentHeight(
        style == Style::Options ? 44. :
        style == Style::Segmented ? kSegmentedHeight :
        kTabHeight)
{
    setItems(std::move(items));
}

SegmentedControl::~SegmentedControl()
{
    if (m_pressTimer)
        Application::instance()->loop().stopTimer(m_pressTimer);
}

void SegmentedControl::setItems(std::vector<std::string> items)
{
    for (Segment* segment : m_segments)
        takeChild(segment);
    m_segments.clear();
    for (std::string& item : items) {
        Segment* segment = addChild<Segment>(this, std::move(item));
        segment->label()->setFontSize(m_fontSize);
        m_segments.push_back(segment);
    }
    m_current = std::clamp(m_current, 0, std::max(0, int(m_segments.size()) - 1));
    m_pressed = -1;
    updateColors();
    requestLayout();
}

void SegmentedControl::setItemIcons(
    std::vector<std::string> icons)
{
    for (size_t i = 0; i < m_segments.size(); ++i) {
        auto* icon = m_segments[i]->icon();

        const std::string name =
            i < icons.size() ? icons[i] : std::string{};

        icon->setIconName(name);
        icon->setVisible(!name.empty());
    }

    updateColors();
    requestLayout();
    requestPaint();
}

void SegmentedControl::setCurrentIndex(int index)
{
    if (index < 0 || index >= int(m_segments.size()) || index == m_current)
        return;
    m_current = index;
    updateColors();
    requestPaint();
}

void SegmentedControl::setContentHeight(double height)
{
    if (height == m_contentHeight)
        return;
    m_contentHeight = height;
    requestLayout();
}

void SegmentedControl::setFontSize(double size)
{
    if (size == m_fontSize)
        return;
    m_fontSize = size;
    for (Segment* segment : m_segments)
        segment->label()->setFontSize(size);
    requestLayout();
}

void SegmentedControl::setTrackColor(std::optional<ColorRecipe> color)
{
    m_trackColor = std::move(color);
    requestPaint();
}

double SegmentedControl::padding() const
{
    return m_style == Style::Options ? 6. :
        m_style == Style::Segmented ? kSegmentedPadding : 0.;
}

double SegmentedControl::implicitItemWidth(size_t index) const
{
    return index < m_segments.size()
        ? m_segments[index]->contentWidth()
        : 0.;
}

SizeF SegmentedControl::sizeHint() const
{
    double width = 0;
    for (size_t i = 0; i < m_segments.size(); ++i)
        width += implicitItemWidth(i);
    if (m_style == Style::Options &&
        !m_segments.empty()) {

        double largest = 0.;

        for (size_t i = 0; i < m_segments.size(); ++i)
            largest = std::max(
                largest, implicitItemWidth(i));

        width = (largest + 24.) * m_segments.size()
            + itemSpacing() * (m_segments.size() - 1);
    }

    return {
        width + 2 * padding() +
            Theme::current().smallSpacing,
        m_contentHeight + 2 * padding()
    };
}

double SegmentedControl::itemSpacing() const
{
    return m_style == Style::Options
        ? Theme::current().mediumSpacing
        : 0.;
}

// Buttons without a width of their own get equal shares.
RectF SegmentedControl::itemRect(size_t index) const
{
    const RectF inner = localRect().adjusted(padding(), padding(), -padding(), -padding());
    if (m_segments.empty())
        return {};

    const double count = double(m_segments.size());

    const double gap = std::min(
        itemSpacing(),
        std::max(0., inner.width / (2. * count)));

    const double width = std::max(
        0., (inner.width - gap * (count - 1.)) / count);

    return {
        inner.x + (width + gap) * double(index),
        inner.y,
        width,
        inner.height
    };
}

int SegmentedControl::itemAt(PointF point) const
{
    for (size_t i = 0; i < m_segments.size(); ++i) {
        if (itemRect(i).contains(point))
            return int(i);
    }
    return -1;
}

void SegmentedControl::layout()
{
    for (size_t i = 0; i < m_segments.size(); ++i)
        m_segments[i]->setGeometry(itemRect(i));

    updateColors();
}

void SegmentedControl::paint(Painter& painter)
{
    const auto& colors = ColorProvider::current();

    const SegmentedRenderState state{
        .enabled = isEnabled(),
        .tabs = m_style == Style::Tabs,
        .trackColor = m_trackColor
            ? std::optional<Color>(m_trackColor->resolve())
            : std::nullopt,
        .options = m_style == Style::Options
    };

    std::vector<SegmentRenderItem> items;
    items.reserve(m_segments.size());

    for (size_t i = 0; i < m_segments.size(); ++i) {
        items.push_back({
            .bounds = itemRect(i),
            .selected = int(i) == m_current,
            .hovered = m_segments[i]->isHovered(),
            .pressed = int(i) == m_pressed,
            .focused = m_segments[i]->hasVisibleFocus()
        });
    }

    controlRenderersFor(colors.theme()).paintSegmented(
        painter, localRect(), state, items, colors);
}

void SegmentedControl::enabledChanged()
{
    updateColors();
    requestPaint();
}

void SegmentedControl::updateColors()
{
    const auto& colors = ColorProvider::current();
    const auto& renderers =
        controlRenderersFor(colors.theme());

    for (size_t i = 0; i < m_segments.size(); ++i) {
        const SegmentLabelState state{
            .enabled = isEnabled(),
            .selected = int(i) == m_current,
            .pressed = int(i) == m_pressed,
            .pressShown = m_pressShown
        };

        const auto style =
            renderers.segmentLabelStyle(state, colors);

        auto* label = m_segments[i]->label();

        label->setColor(style.color);
        label->setRecessed(style.recessed);

        auto* icon = m_segments[i]->icon();

        icon->setColor(style.color);
        icon->setRecessed(style.recessed);

        m_segments[i]->updateLabelGeometry();
    }
}

void SegmentedControl::setPressed(int index)
{
    if (index == m_pressed)
        return;
    m_pressed = index;
    requestPaint();
    // A quick click shows no pressed label; a held press does.
    m_pressShown = false;
    if (m_pressTimer) {
        Application::instance()->loop().stopTimer(m_pressTimer);
        m_pressTimer = 0;
    }
    if (index >= 0) {
        m_pressTimer = Application::instance()->loop().startTimer(kPressDelay, false, [this] {
            m_pressTimer = 0;
            m_pressShown = true;
            updateColors();
        });
    }
    updateColors();
}

void SegmentedControl::pick(int index)
{
    if (index < 0 || index >= int(m_segments.size()) || index == m_current)
        return;
    m_current = index;
    updateColors();
    requestPaint();
    if (onCurrentChanged)
        onCurrentChanged(index);
}

void SegmentedControl::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    const int index = itemAt(event.position);
    if (index >= 0)
        m_segments[size_t(index)]->setFocus(FocusReason::Mouse);
    setPressed(index);
}

void SegmentedControl::pointerRelease(const PointerEvent& event)
{
    const int pressed = m_pressed;
    setPressed(-1);
    if (pressed >= 0 && itemAt(event.position) == pressed)
        pick(pressed);
}

} // namespace nord::ui
