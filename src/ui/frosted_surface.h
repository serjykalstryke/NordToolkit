#pragma once

#include "ui/layout.h"
#include "ui/theme.h"

namespace nord::ui {

enum class FrostedRole {
    Structural,
    Navigation,
    Floating
};

void paintFrostedSurface(
    Painter& painter,
    RectF rect,
    double radius,
    FrostedRole role,
    double density,
    bool backdropAvailable,
    const Theme& theme = Theme::current());

class FrostedSurface : public Column
{
public:
    explicit FrostedSurface(
        FrostedRole role = FrostedRole::Structural);

    void setDensity(double density);

    void setPaletteOverride(
        std::optional<SoftGlassPalette> palette);

    std::optional<SoftGlassPalette> paletteOverride() const
    {
        return m_paletteOverride;
    }
    void setCornerRadius(double radius);
    double cornerRadius() const { return m_radius; }

    // The owning window must provide a real
    // diffused backdrop before enabling transparency.
    void setBackdropAvailable(bool available);

protected:
    void paint(Painter& painter) override;
    void paintSurface(Painter& painter, bool backdrop);

private:
    std::optional<SoftGlassPalette> m_paletteOverride;

    FrostedRole m_role;
    double m_density;
    double m_radius = 12.;
    bool m_backdropAvailable = false;
};

} // namespace nord::ui
