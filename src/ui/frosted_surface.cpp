#include "ui/frosted_surface.h"
#include "ui/control_renderer.h"

#include <algorithm>
#include <cmath>

#include "ui/painter.h"
#include "ui/softglass_palette.h"

namespace nord::ui {

namespace {

Color mix(Color a, Color b, double amount)
{
    const auto channel = [amount](int x, int y) {
        return static_cast<uint8_t>(
            std::lround(x + (y - x) * amount));
    };

    return {
        channel(a.r, b.r),
        channel(a.g, b.g),
        channel(a.b, b.b),
        255
    };
}

double defaultDensity(FrostedRole role)
{
    switch (role) {
    case FrostedRole::Navigation:
        return .72;
    case FrostedRole::Floating:
        return .58;
    default:
        return .78;
    }
}

}

namespace detail {

void paintBuiltinFrostedSurface(
    Painter& painter,
    RectF rect,
    double radius,
    FrostedRole role,
    double density,
    bool backdropAvailable,
    const Theme& theme)
{
    if (rect.width < 2. || rect.height < 2.)
        return;

    radius = std::clamp(
        radius, 0.,
        std::min(rect.width, rect.height) / 2.);

    if (!theme.palette) {
        painter.fillRoundedRect(
            rect, radius, theme.secondBackground);
        return;
    }

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    const bool navigation =
        role == FrostedRole::Navigation;

    const auto base = navigation
        ? roles.navigation
        : roles.surface;

    if (theme.reduceTransparency) {
        painter.drawRoundedRect(
            rect, {radius}, base,
            1., roles.border);
        return;
    }

    const double opacity = backdropAvailable
        ? std::clamp(density, 0., 1.)
        : 1.;

    const auto upper =
        mix(base, roles.atmosphere,
            navigation ? .15 : .22);

    const auto lower =
        mix(base, roles.shadow, .14);

    // Diffuse pigmentation through the glass body.
    painter.fillRoundedRect(
        rect, radius,
        LinearGradient{
            rect.topLeft(),
            {rect.right(), rect.bottom()},
            {
                {0., upper.withAlpha(opacity)},
                {.48, base.withAlpha(opacity)},
                {1., lower.withAlpha(opacity)}
            }
        });

    painter.save();
    painter.clipRoundedRect(rect, radius);

    // Broad reflection along the upper shoulder.
    painter.fillRoundedRect(
        rect, radius,
        LinearGradient::vertical(
            rect,
            roles.rim.withAlpha(.14),
            roles.rim.withAlpha(0.)));

    // Inner edge: suggest a polished glass thickness
    // without the raised silhouette of a resin button.
    const auto inner =
        rect.adjusted(1.5, 1.5, -1.5, -1.5);

    if (inner.width > 2. && inner.height > 2.) {
        painter.strokeRoundedRect(
            inner,
            std::max(0., radius - 1.5),
            roles.rim.withAlpha(.16));
    }

    painter.restore();

    // Outer boundary and restrained edge highlight.
    painter.strokeRoundedRect(
        rect, radius,
        mix(base, roles.rim, .35));

    if (rect.width > 2. * radius + 4.) {
        painter.drawLine(
            {rect.x + radius, rect.y + 1.},
            {rect.right() - radius, rect.y + 1.},
            roles.rim.withAlpha(.50),
            1.);
    }
}

} // namespace detail

void paintFrostedSurface(
    Painter& painter,
    RectF rect,
    double radius,
    FrostedRole role,
    double density,
    bool backdropAvailable,
    const Theme& theme)
{
    controlRenderersFor(theme).paintFrostedSurface(
        painter, rect, radius, role,
        density, backdropAvailable, theme);
}

FrostedSurface::FrostedSurface(FrostedRole role)
    : m_role(role)
    , m_density(defaultDensity(role))
{
}

void FrostedSurface::setPaletteOverride(
    std::optional<SoftGlassPalette> palette)
{
    if (m_paletteOverride == palette)
        return;

    m_paletteOverride = palette;
    requestPaint();
}

void FrostedSurface::setDensity(double density)
{
    if (!std::isfinite(density))
        return;

    density = std::clamp(density, 0., 1.);

    if (density == m_density)
        return;

    m_density = density;
    requestPaint();
}

void FrostedSurface::setCornerRadius(double radius)
{
    if (!std::isfinite(radius))
        return;

    radius = std::max(0., radius);

    if (radius == m_radius)
        return;

    m_radius = radius;
    requestPaint();
}

void FrostedSurface::setBackdropAvailable(
    bool available)
{
    if (available == m_backdropAvailable)
        return;

    m_backdropAvailable = available;
    requestPaint();
}

void FrostedSurface::paint(Painter& painter)
{
    paintSurface(painter, m_backdropAvailable);
}

void FrostedSurface::paintSurface(
    Painter& painter, bool backdrop)
{
    const auto& base = Theme::current();

    const auto theme = m_paletteOverride
        ? softGlassTheme(base, *m_paletteOverride, base.darkMode)
        : base;

    paintFrostedSurface(
        painter, localRect(), m_radius,
        m_role, m_density, backdrop, theme);
}

} // namespace nord::ui
