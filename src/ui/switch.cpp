// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/color_provider.h"
#include "ui/switch.h"

#include <algorithm>
#include <chrono>

#include "ui/animation.h"
#include "ui/painter.h"
#include "ui/control_renderer.h"

namespace nord::ui {

static constexpr SizeF kIndicator = {38, 20};

Switch::Switch(std::string text)
    : ToggleControl(std::move(text), kIndicator, 8, Kind::Switch)
{
}

Switch::~Switch() = default;

void Switch::checkedChanged(bool animated)
{
    const double target = isChecked() ? 1 : 0;
    if (!animated || !window() ||
        ColorProvider::current().theme().reduceMotion) {

        // Cancel previous transitions before assigning
        // the new electrical and mechanical state.
        m_handleAnimation.reset();
        m_colorAnimation.reset();

        m_handle = m_color = target;
        m_handleFrom = m_colorFrom = target;

        requestPaint();
        return;
    }
    if (!m_handleAnimation) {
        m_handleAnimation = std::make_unique<Animation>(window());
        m_handleAnimation->setDuration(std::chrono::milliseconds(250));
        m_handleAnimation->setEasing(Animation::Easing::OutSine);
        m_handleAnimation->onUpdate = [this](double value) {
            m_handle = m_handleFrom + ((isChecked() ? 1 : 0) - m_handleFrom) * value;
            requestPaint();
        };
        m_colorAnimation = std::make_unique<Animation>(window());
        m_colorAnimation->setDuration(std::chrono::milliseconds(125));
        m_colorAnimation->setEasing(Animation::Easing::InOutCubic);
        m_colorAnimation->onUpdate = [this](double value) {
            m_color = m_colorFrom + ((isChecked() ? 1 : 0) - m_colorFrom) * value;
            requestPaint();
        };
    }
    m_handleFrom = m_handle;
    m_colorFrom = m_color;
    m_handleAnimation->start();
    m_colorAnimation->start();
}

void Switch::paintIndicator(Painter& painter, const RectF& rect)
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

    renderers.paintSwitch(
        painter, rect, state, m_handle, m_color, colors);
}

} // namespace nord::ui
