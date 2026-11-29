#include "ui/rotary_knob.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/control_renderer.h"
#include "ui/color_provider.h"

namespace nord::ui {

void RotaryKnob::setValue(double value)
{
    if (!std::isfinite(value))
        return;

    value = std::clamp(value, 0., 1.);

    if (value == m_value)
        return;

    m_value = value;
    requestPaint();
}

void RotaryKnob::moveTo(double value)
{
    const double previous = m_value;

    setValue(value);

    if (m_value != previous && onMoved)
        onMoved(m_value);
}

void RotaryKnob::paint(Painter& painter)
{
    const auto& colors = ColorProvider::current();

    const RotaryRenderState state{
        .value = m_value,
        .enabled = isEnabled(),
        .focused = hasVisibleFocus()
    };

    controlRenderersFor(colors.theme()).paintRotaryKnob(
        painter, localRect(), state, colors);
}

void RotaryKnob::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;

    m_pressed = true;
    m_grabY = event.position.y;
    m_grabValue = m_value;
}

void RotaryKnob::pointerMove(const PointerEvent& event)
{
    if (!m_pressed)
        return;

    // Up increases, down decreases. Relative dragging
    // avoids jumping when the user grabs the dial.
    moveTo(m_grabValue +
        (m_grabY - event.position.y) / 100.);
}

void RotaryKnob::pointerRelease(const PointerEvent&)
{
    m_pressed = false;
}

bool RotaryKnob::keyPress(const KeyEvent& event)
{
    switch (event.key) {
    case key::Up:
    case key::Right:
        moveTo(m_value + .05);
        return true;
    case key::Down:
    case key::Left:
        moveTo(m_value - .05);
        return true;
    case key::Home:
        moveTo(0.);
        return true;
    case key::End:
        moveTo(1.);
        return true;
    default:
        return false;
    }
}

} // namespace nord::ui
