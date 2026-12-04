// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/button.h"

#include <algorithm>
#include <utility>

#include "ui/color_provider.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/control_renderer.h"
#include "ui/softglass_material.h"

namespace nord::ui {

static constexpr double kMinimumWidth = 64;
static constexpr double kMinimumHeight = 32;

Button::Button(std::string text)
    : m_label(addChild<Label>(std::move(text)))
{
    m_label->setTextAlignment(Label::TextAlignment::Center);
    m_label->setVerticallyCentered(true);
    // A button colours its icon and label instead of fading them.
    m_label->setFadesWhenDisabled(false);
    m_label->setRecessed(
        controlRenderersFor(
            Theme::current()).recessedButtonLabel);
}

Button::~Button() = default;

void Button::setText(std::string text)
{
    m_label->setText(std::move(text));
}

SizeF Button::sizeHint() const
{
    const Theme& theme = Theme::current();
    const SizeF text = m_label->sizeHint();
    return {std::max(kMinimumWidth, text.width + 2 * theme.largeSpacing),
            std::max(kMinimumHeight, text.height + 2 * theme.smallSpacing)};
}

void Button::layout()
{
    const Theme& theme = Theme::current();
    m_label->setRecessed(
        controlRenderersFor(theme).recessedButtonLabel);

    const double padding = theme.largeSpacing;
    const double displacement =
        isEnabled() && m_pressed
            ? softGlassContentOffset(
                localRect(), theme.mediumRadius,
                SoftGlassMaterial::Pressed, theme)
            : 0.;

    m_label->setGeometry(localRect().adjusted(
        padding, displacement,
        -padding, displacement));
    m_label->setColor(isEnabled() ? std::nullopt : std::optional<Color>(theme.disabledText));
}

void Button::enabledChanged()
{
    requestLayout();
    requestPaint();
}

void Button::paint(Painter& painter)
{
    const auto& colors = ColorProvider::current();

    const ButtonRenderState state{
        .enabled = isEnabled(),
        .hovered = m_hovered,
        .pressed = m_pressed,
        .focused = hasVisibleFocus()
    };

    controlRenderersFor(colors.theme()).paintButton(
        painter, localRect(), state, colors);
}

void Button::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void Button::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void Button::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    m_pressed = true;
    requestLayout();
    requestPaint();
}

void Button::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestLayout();
    requestPaint();
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

bool Button::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier)
        return false;
    if (event.key == key::Space) {
        m_pressed = true;
        requestLayout();
        requestPaint();
        return true;
    }
    if (event.key == key::Return || event.key == key::KeypadEnter) {
        if (onClicked)
            onClicked();
        return true;
    }
    return false;
}

bool Button::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || !m_pressed)
        return false;
    m_pressed = false;
    requestLayout();
    requestPaint();
    if (onClicked)
        onClicked();
    return true;
}

} // namespace nord::ui
