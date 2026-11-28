#include <gtest/gtest.h>

#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"
#include "ui/image.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "ui/window.h"

using namespace nord::ui;

namespace {

class MaterialView : public View
{
public:
    MaterialView(Theme theme, SoftGlassMaterial material)
        : m_theme(std::move(theme)), m_material(material)
    {
    }

protected:
    void paint(Painter& painter) override
    {
        paintSoftGlassMaterial(
            painter, {10, 10, 80, 40},
            10, m_material, m_theme);
    }

private:
    Theme m_theme;
    SoftGlassMaterial m_material;
};

Image render(Theme theme, SoftGlassMaterial material,
             double scale = 1)
{
    Window window;
    window.setScale(scale);
    window.resize({100, 60});
    window.setBackgroundColor(theme.background);
    window.setContentView(
        std::make_unique<MaterialView>(theme, material));
    window.show();
    return window.grab();
}

Theme boreal()
{
    return softGlassTheme(
        Theme::light(), SoftGlassPalette::Boreal, false);
}

}

TEST(SoftGlassMaterialTest, RendersAtMultipleScales)
{
    for (double scale : {1., 1.25, 1.5, 2.}) {
        auto theme = boreal();
        auto image = render(
            theme, SoftGlassMaterial::Resin, scale);

        EXPECT_EQ(image.width(), int(100 * scale));
        EXPECT_EQ(image.height(), int(60 * scale));

        EXPECT_NE(
            image.pixel(int(50 * scale), int(30 * scale)),
            theme.background);
    }
}

TEST(SoftGlassMaterialTest, StatesAreVisuallyDistinct)
{
    auto theme = boreal();

    auto raised = render(theme, SoftGlassMaterial::Resin);
    auto hovered = render(theme, SoftGlassMaterial::Hovered);
    auto pressed = render(theme, SoftGlassMaterial::Pressed);
    auto engaged = render(theme, SoftGlassMaterial::Engaged);

    EXPECT_NE(raised.pixel(50, 30), hovered.pixel(50, 30));
    EXPECT_NE(raised.pixel(50, 30), pressed.pixel(50, 30));
    EXPECT_NE(raised.pixel(50, 30), engaged.pixel(50, 30));
}

TEST(SoftGlassMaterialTest, PalettesRemainIndependent)
{
    auto light = Theme::light();

    auto borealTheme = softGlassTheme(
        light, SoftGlassPalette::Boreal, false);

    auto arcticTheme = softGlassTheme(
        light, SoftGlassPalette::Arctic, false);

    auto tundraTheme = softGlassTheme(
        light, SoftGlassPalette::Tundra, false);

    auto b = render(borealTheme, SoftGlassMaterial::Resin);
    auto a = render(arcticTheme, SoftGlassMaterial::Resin);
    auto t = render(tundraTheme, SoftGlassMaterial::Resin);

    EXPECT_NE(b.pixel(50, 30), a.pixel(50, 30));
    EXPECT_NE(b.pixel(50, 30), t.pixel(50, 30));
    EXPECT_NE(a.pixel(50, 30), t.pixel(50, 30));

    auto repeated = render(
        borealTheme, SoftGlassMaterial::Resin);

    EXPECT_EQ(b.pixel(50, 30), repeated.pixel(50, 30));
}

TEST(SoftGlassMaterialTest, SupportsReducedTransparency)
{
    auto theme = boreal();

    auto standard = render(
        theme, SoftGlassMaterial::Resin);

    theme.reduceTransparency = true;

    auto reduced = render(
        theme, SoftGlassMaterial::Resin);

    EXPECT_NE(standard.pixel(50, 30), reduced.pixel(50, 30));
    EXPECT_EQ(reduced.pixel(50, 25), reduced.pixel(50, 35));
}

TEST(SoftGlassMaterialTest, TransmitsUnderlyingSurface)
{
    auto light = boreal();
    auto dark = light;

    light.background = Color::rgb(0xFFFFFF);
    dark.background = Color::rgb(0x000000);

    const auto a = render(
        light, SoftGlassMaterial::Resin);

    const auto b = render(
        dark, SoftGlassMaterial::Resin);

    EXPECT_GT(
        int(a.pixel(50, 30).r) -
        int(b.pixel(50, 30).r), 25);

    light.reduceTransparency = true;
    dark.reduceTransparency = true;

    const auto opaqueA = render(
        light, SoftGlassMaterial::Resin);

    const auto opaqueB = render(
        dark, SoftGlassMaterial::Resin);

    EXPECT_EQ(
        opaqueA.pixel(50, 30),
        opaqueB.pixel(50, 30));
}
