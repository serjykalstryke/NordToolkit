#include "ui/rotary_knob.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"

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
    const auto& theme = Theme::current();
    const bool softGlass = theme.palette.has_value();

    const auto roles = softGlassColors(
        theme.palette.value_or(SoftGlassPalette::Boreal),
        theme.darkMode);

    const auto bounds = localRect();
    const double side =
        std::min(bounds.width, bounds.height);

    if (side < 24.)
        return;

    const PointF center{
        bounds.x + bounds.width / 2,
        bounds.y + bounds.height / 2
    };

    const double radius = side / 2;

    const RectF housing{
        center.x - radius,
        center.y - radius,
        side, side
    };

    if (softGlass) {
        paintSoftGlassMaterial(
            painter, housing, radius,
            SoftGlassMaterial::Inset, theme);
    } else {
        painter.fillRoundedRect(
            housing, radius,
            theme.alternateBackground);
    }

    const auto ring = housing.adjusted(5, 5, -5, -5);

    // 264-degree physical travel, beginning at bottom left.
    constexpr double startAngle = -138.;
    constexpr double sweep = -264.;

    Path track;
    track.arcTo(ring, startAngle, sweep);

    painter.strokePath(
        track,
        softGlass ? roles.border
                  : theme.text.withAlpha(.20),
        3.);

    if (m_value > 0.) {
        Path filled;

        filled.arcTo(
            ring, startAngle, sweep * m_value);

        if (!softGlass) {
            painter.strokePath(
                filled,
                isEnabled() ? theme.highlight
                            : theme.disabledText,
                3.);
        } else if (isEnabled()) {
            const auto light =
                softGlassValueLight(m_value, theme);

            if (!theme.reduceTransparency)
                painter.strokePath(
                    filled,
                    light.withAlpha(.15 * m_value),
                    6.);

            painter.strokePath(filled, light, 3.);
        } else {
            painter.strokePath(
                filled, roles.secondary, 3.);
        }
    }

    const auto dial =
        housing.adjusted(11, 11, -11, -11);

    if (softGlass) {
        paintSoftGlassValueHandle(
            painter, dial, dial.width / 2,
            .8 * m_value, isEnabled(), theme);
    } else {
        painter.fillRoundedRect(
            dial, dial.width / 2,
            theme.secondBackground);

        painter.strokeRoundedRect(
            dial, dial.width / 2,
            theme.text.withAlpha(.12));
    }

    const double angle =
        (startAngle + sweep * m_value) *
        std::numbers::pi / 180.;

    const double inner = dial.width * .28;
    const double outer = dial.width * .40;

    const PointF from{
        center.x + inner * std::cos(angle),
        center.y - inner * std::sin(angle)
    };

    const PointF to{
        center.x + outer * std::cos(angle),
        center.y - outer * std::sin(angle)
    };

    Path marker;
    marker.moveTo(from);
    marker.lineTo(to);

    painter.strokePath(
        marker,
        softGlass ? roles.engraved
                  : (isEnabled() ? theme.text
                                 : theme.disabledText),
        3.);

    if (softGlass && isEnabled() && m_value > 0.)
        painter.strokePath(
            marker,
            softGlassValueLight(m_value, theme), 1.5);

    if (hasVisibleFocus()) {
        if (softGlass) {
            paintSoftGlassFocus(
                painter, housing, radius, theme);
        } else {
            painter.strokeRoundedRect(
                housing, radius,
                theme.highlight.withAlpha(.65));
        }
    }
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
