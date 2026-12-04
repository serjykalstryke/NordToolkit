// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/check_box.h"

#include <algorithm>
#include <utility>

#include "ui/color_provider.h"
#include "ui/icon.h"
#include "ui/painter.h"
#include "ui/cell_layout.h"
#include "ui/theme.h"
#include "ui/control_renderer.h"
#include "ui/softglass_material.h"

namespace nord::ui {

static constexpr SizeF kIndicator = {20, 20};
static constexpr double kPadding = 4;
static constexpr double kCheckSize = 14;

CheckBox::CheckBox(std::string text)
    : ToggleControl(std::move(text), kIndicator, kPadding)
    , m_check(addChild<Icon>("check", kCheckSize))
{
    m_check->setColor(ColorId::ToggleMark);
    m_check->setVisible(false);
}

void CheckBox::layout()
{
    ToggleControl::layout();
    m_check->setGeometry(indicatorRect());

    const auto& colors = ColorProvider::current();

    const auto style =
        controlRenderersFor(colors.theme()).checkMarkStyle(
            isEnabled(), colors);

    m_check->setColor(style.color);
}

void CheckBox::checkedChanged(bool)
{
    m_check->setVisible(isChecked());
    requestLayout();
}

void CheckBox::paintIndicator(Painter& painter, const RectF& rect)
{
    const auto& colors = ColorProvider::current();

    const ToggleRenderState state{
        .enabled = isEnabled(),
        .hovered = isHovered(),
        .pressed = isPressed(),
        .focused = hasVisibleFocus(),
        .checked = isChecked()
    };

    const auto& renderers =
        controlRenderersFor(colors.theme());

    renderers.paintCheckBox(
        painter, rect, state, colors);

    m_check->setOpacity(
        renderers.checkMarkStyle(
            state.enabled, colors).opacity);
}

ButtonGroup::~ButtonGroup()
{
    for (RadioButton* button : m_buttons)
        button->m_group = nullptr;
}

void ButtonGroup::add(RadioButton* button)
{
    if (std::find(m_buttons.begin(), m_buttons.end(), button) != m_buttons.end())
        return;
    if (button->m_group && button->m_group != this)
        button->m_group->remove(button);
    m_buttons.push_back(button);
    button->m_group = this;
    if (button->isChecked())
        checked(button, false);
}

void ButtonGroup::remove(RadioButton* button)
{
    std::erase(m_buttons, button);
    if (button->m_group == this)
        button->m_group = nullptr;
}

RadioButton* ButtonGroup::checkedButton() const
{
    for (RadioButton* button : m_buttons) {
        if (button->isChecked())
            return button;
    }
    return nullptr;
}

int ButtonGroup::checkedIndex() const
{
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        if (m_buttons[i]->isChecked())
            return int(i);
    }
    return -1;
}

void ButtonGroup::checked(RadioButton* button, bool byUser)
{
    for (RadioButton* other : m_buttons) {
        if (other != button && other->isChecked())
            other->setChecked(false);
    }
    if (byUser && onChanged)
        onChanged(checkedIndex());
}

RadioButton::RadioButton(std::string text)
    : ToggleControl(std::move(text), kIndicator, kPadding)
{
}

RadioButton::~RadioButton()
{
    if (m_group)
        m_group->remove(this);
}

void RadioButton::setGroup(ButtonGroup* group)
{
    if (group)
        group->add(this);
    else if (m_group)
        m_group->remove(this);
}

void RadioButton::toggle()
{
    // Picking the button that is on leaves it on.
    if (isChecked())
        return;
    ToggleControl::toggle();
    if (m_group)
        m_group->checked(this, true);
}

void RadioButton::checkedChanged(bool animated)
{
    if (isChecked() && m_group && !animated)
        m_group->checked(this, false);
}

void RadioButton::paintIndicator(Painter& painter, const RectF& rect)
{
    const auto& colors = ColorProvider::current();

    const ToggleRenderState state{
        .enabled = isEnabled(),
        .hovered = isHovered(),
        .pressed = isPressed(),
        .focused = hasVisibleFocus(),
        .checked = isChecked()
    };

    const auto& renderers =
        controlRenderersFor(colors.theme());

    renderers.paintRadioButton(
        painter, rect, state, colors);
}

} // namespace nord::ui
