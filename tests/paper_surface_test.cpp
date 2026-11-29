#include <gtest/gtest.h>

#include "ui/paper_surface.h"
#include "ui/painter.h"
#include "ui/image.h"
#include "ui/window.h"
#include "ui/softglass_palette.h"

using namespace nord::ui;

namespace {

class PaperTestView final : public View
{
public:
    PaperStyle style;
    Theme theme;

protected:
    void paint(Painter& p) override
    {
        paintPaperSurface(
            p, {30., 30., 160., 100.},
            style, theme);
    }
};

Image renderPaper(
    PaperStyle style,
    Theme theme,
    double scale = 1.)
{
    Window window;

    window.setScale(scale);
    window.resize({220., 160.});
    window.setBackgroundColor(theme.background);

    auto view = std::make_unique<PaperTestView>();

    view->style = style;
    view->theme = theme;

    window.setContentView(std::move(view));
    window.show();

    return window.grab();
}

}

TEST(PaperSurfaceTest, TextureIsDeterministic)
{
    auto theme = softGlassTheme(
        Theme::light(),
        SoftGlassPalette::Boreal,
        false);

    const auto first = renderPaper({}, theme);
    const auto second = renderPaper({}, theme);

    for (int y = 40; y < 120; ++y) {
        for (int x = 40; x < 180; ++x) {
            ASSERT_EQ(
                first.pixel(x, y),
                second.pixel(x, y));
        }
    }
}

TEST(PaperSurfaceTest, TextureCanBeDisabled)
{
    auto theme = softGlassTheme(
        Theme::light(),
        SoftGlassPalette::Boreal,
        false);

    PaperStyle plain;
    plain.texture = 0.;

    const auto textured = renderPaper({}, theme);
    const auto smooth = renderPaper(plain, theme);

    int differences = 0;

    for (int y = 40; y < 120; ++y) {
        for (int x = 40; x < 180; ++x) {
            if (textured.pixel(x, y) !=
                smooth.pixel(x, y))
                ++differences;
        }
    }

    EXPECT_GT(differences, 100);
}

TEST(PaperSurfaceTest, SupportsPalettesAndScaling)
{
    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        for (bool dark : {false, true}) {
            auto theme = softGlassTheme(
                dark ? Theme::dark() : Theme::light(),
                palette, dark);

            for (double scale : {1., 1.5, 2.}) {
                const auto image =
                    renderPaper({}, theme, scale);

                EXPECT_EQ(
                    image.width(),
                    int(220 * scale));

                EXPECT_EQ(
                    image.height(),
                    int(160 * scale));

                EXPECT_NE(
                    image.pixel(
                        int(110 * scale),
                        int(80 * scale)),
                    theme.background);
            }
        }
    }
}

TEST(PaperSurfaceTest, SimplifiedAppearance)
{
    auto theme = softGlassTheme(
        Theme::light(),
        SoftGlassPalette::Boreal,
        false);

    theme.reduceTransparency = true;

    const auto image = renderPaper({}, theme);

    EXPECT_EQ(
        image.pixel(80, 60),
        image.pixel(140, 100));
}


TEST(PaperSurfaceTest, CutefishInheritsThemeSurface)
{
    for (bool dark : {false, true}) {
        auto theme = dark ? Theme::dark() : Theme::light();
        theme.reduceTransparency = true;

        const auto image = renderPaper({}, theme);

        EXPECT_EQ(
            image.pixel(110, 80),
            theme.secondBackground);
    }
}

TEST(PaperSurfaceTest, CutefishPreservesExplicitPaperColor)
{
    auto theme = Theme::light();
    theme.reduceTransparency = true;

    PaperStyle style;
    style.color = Color::rgb(0xF8EEDD);

    const auto image = renderPaper(style, theme);

    EXPECT_EQ(
        image.pixel(110, 80),
        *style.color);
}
