#include "ui/sidebar.h"

#include <algorithm>
#include <utility>

#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"

namespace nord::ui {

NavigationItem::NavigationItem(
    std::string text, std::string icon)
    : m_label(addChild<Label>(std::move(text)))
    , m_icon(addChild<Icon>(std::move(icon), 16))
{
    m_label->setVerticallyCentered(true);
    m_label->setFadesWhenDisabled(false);
    m_label->setElide(Label::Elide::Right);

    m_icon->setVisible(!m_icon->iconName().empty());

    setLayoutHints({.fillWidth = true});
}

SizeF NavigationItem::sizeHint() const
{
    return {
        std::max(
            120.,
            m_label->sizeHint().width +
                (m_icon->isVisible() ? 50. : 30.)),
        36.
    };
}

void NavigationItem::setCompact(bool compact)
{
    if (m_compact == compact)
        return;

    m_compact = compact;

    m_label->setVisible(
        !compact || !m_icon->isVisible());

    setToolTip(compact ? m_label->text() : "");

    requestLayout();
    requestPaint();
}

void NavigationItem::setSelected(bool selected)
{
    if (selected == m_selected)
        return;

    m_selected = selected;

    updateColors();
    requestPaint();
}

void NavigationItem::layout()
{
    const auto bounds = localRect();

    if (m_compact && m_icon->isVisible()) {
        m_icon->setGeometry({
            (bounds.width - 18.) / 2,
            (bounds.height - 18.) / 2,
            18., 18.
        });

        updateColors();
        return;
    }

    const double left =
        m_icon->isVisible() ? 38. : 16.;

    m_icon->setGeometry({
        14, (bounds.height - 16) / 2,
        16, 16
    });

    m_label->setGeometry({
        left, 0,
        std::max(0., bounds.width - left - 10),
        bounds.height
    });

    updateColors();
}

void NavigationItem::updateColors()
{
    const auto& theme = Theme::current();

    Color ink = !isEnabled()
        ? theme.disabledText
        : m_selected
            ? theme.highlightedText
            : theme.text;

    if (theme.palette) {
        const auto roles = softGlassColors(
            *theme.palette, theme.darkMode);

        if (!isEnabled())
            ink = roles.navMuted.withAlpha(.65);
        else if (m_selected || m_pressed)
            ink = theme.reduceTransparency
                ? roles.navText : roles.engraved;
        else
            ink = roles.navText;
    }

    m_label->setColor(ink);
    m_icon->setColor(ink);

    m_label->setWeight(m_selected ? 600 : 400);
}

void NavigationItem::paint(Painter& painter)
{
    const auto& theme = Theme::current();
    const auto bounds = localRect();
    const bool enabled = isEnabled();

    constexpr double radius = 9.;

    if (theme.palette) {
        const auto roles = softGlassColors(
            *theme.palette, theme.darkMode);

        if (enabled && m_pressed) {
            paintSoftGlassMaterial(
                painter, bounds, radius,
                SoftGlassMaterial::Pressed, theme);
        } else if (enabled && m_selected) {
            paintSoftGlassMaterial(
                painter, bounds, radius,
                SoftGlassMaterial::NavEngaged, theme);
        } else {
            // Available destinations remain flush with
            // the navigation surface.
            if (enabled && m_hovered) {
                painter.fillRoundedRect(
                    bounds, radius,
                    roles.rim.withAlpha(.12));
            }

            // Small availability light, rather than
            // illuminating the entire unselected item.
            if (enabled) {
                painter.fillRoundedRect(
                    {4, bounds.height / 2 - 4, 3, 8},
                    1.5,
                    softGlassValueLight(1., theme)
                        .withAlpha(m_hovered ? .44 : .32));
            }

            if (!enabled && m_selected) {
                painter.strokeRoundedRect(
                    bounds, radius, roles.navMuted);
            }
        }

        if (enabled && hasVisibleFocus()) {
            paintSoftGlassFocus(
                painter, bounds, radius, theme);
        }

        return;
    }

    // Preserve compatibility with the original themes.
    if (enabled && m_selected) {
        painter.fillRoundedRect(
            bounds, radius, theme.highlight);
    } else if (enabled && m_hovered) {
        painter.fillRoundedRect(
            bounds, radius,
            theme.text.withAlpha(.08));
    }

    if (enabled && hasVisibleFocus()) {
        painter.strokeRoundedRect(
            bounds, radius, theme.highlight, 2);
    }
}

void NavigationItem::setPressed(bool pressed)
{
    if (pressed == m_pressed)
        return;

    m_pressed = pressed;
    updateColors();
    requestPaint();
}

void NavigationItem::activate()
{
    if (isEnabled() && onActivated)
        onActivated();
}

void NavigationItem::enabledChanged()
{
    m_keyboardPressed = false;
    m_pressed = false;
    m_hovered = false;

    updateColors();
    requestPaint();
}

void NavigationItem::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void NavigationItem::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void NavigationItem::pointerPress(
    const PointerEvent& event)
{
    if (event.button == MouseButton::Left &&
        isEnabled())
        setPressed(true);
}

void NavigationItem::pointerRelease(
    const PointerEvent& event)
{
    if (event.button != MouseButton::Left ||
        !m_pressed || m_keyboardPressed)
        return;

    setPressed(false);

    if (localRect().contains(event.position))
        activate();
}

void NavigationItem::focusIn(FocusReason)
{
    requestPaint();
}

void NavigationItem::focusOut()
{
    if (m_keyboardPressed) {
        m_keyboardPressed = false;
        setPressed(false);
    }

    requestPaint();
}

bool NavigationItem::keyPress(
    const KeyEvent& event)
{
    if (!isEnabled() ||
        event.modifiers != NoModifier)
        return false;

    if (event.key == key::Space) {
        m_keyboardPressed = true;
        setPressed(true);
        return true;
    }

    if (event.key == key::Return ||
        event.key == key::KeypadEnter) {
        activate();
        return true;
    }

    return false;
}

bool NavigationItem::keyRelease(
    const KeyEvent& event)
{
    if (event.key != key::Space ||
        !m_keyboardPressed)
        return false;

    m_keyboardPressed = false;
    setPressed(false);
    activate();

    return true;
}

Sidebar::Sidebar()
{
    setMargins(Margins::all(12));
    setSpacing(5);
}

NavigationItem* Sidebar::addDestination(
    std::string text, std::string icon)
{
    const int index = int(m_items.size());

    auto* item = addChild<NavigationItem>(
        std::move(text), std::move(icon));

    m_items.push_back(item);
    item->setCompact(m_compact);

    item->onActivated = [this, index] {
        setCurrentIndex(index);
    };

    return item;
}

void Sidebar::setCompact(bool compact)
{
    if (compact == m_compact)
        return;

    m_compact = compact;

    for (auto* item : m_items)
        item->setCompact(compact);

    requestLayout();
}

void Sidebar::setCurrentIndex(int index)
{
    if (index < -1 ||
        index >= int(m_items.size()) ||
        index == m_current)
        return;

    if (index >= 0 &&
        !m_items[index]->isEnabled())
        return;

    if (m_current >= 0)
        m_items[m_current]->setSelected(false);

    m_current = index;

    if (m_current >= 0)
        m_items[m_current]->setSelected(true);

    if (onCurrentChanged)
        onCurrentChanged(m_current);
}

void Sidebar::paint(Painter& painter)
{
    const auto& theme = Theme::current();

    if (theme.palette) {
        paintSoftGlassMaterial(
            painter, localRect(), 12,
            SoftGlassMaterial::Rail, theme);
    } else {
        painter.fillRect(
            localRect(), theme.secondBackground);
    }
}

} // namespace nord::ui
