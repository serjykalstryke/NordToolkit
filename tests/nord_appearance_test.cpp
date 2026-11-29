#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>

#include "base/settings.h"
#include "ui/nord_appearance.h"
#include "ui/softglass_palette.h"
#include "ui/color_provider.h"
#include "ui/control_renderer.h"

using namespace nord::ui;

class NordAppearanceTest : public testing::Test
{
protected:
    std::filesystem::path directory;

    void SetUp() override
    {
        char path[] = "/tmp/nord-appearance-XXXXXX";
        ASSERT_NE(mkdtemp(path), nullptr);
        directory = path;
    }

    void TearDown() override
    {
        if (!directory.empty())
            std::filesystem::remove_all(directory);
    }

    std::string config() const
    {
        return (directory / "appearance.conf").string();
    }
};

TEST_F(NordAppearanceTest, DefaultsToBorealLight)
{
    const auto theme = loadNordAppearance(config());

    EXPECT_EQ(theme.palette, SoftGlassPalette::Boreal);
    EXPECT_FALSE(theme.darkMode);
    EXPECT_FALSE(theme.reduceMotion);
    EXPECT_FALSE(theme.reduceTransparency);
}

TEST_F(NordAppearanceTest, ReadsNordPreferences)
{
    {
        nord::base::Settings settings(config());
        settings.setValue("Palette", "Arctic");
        settings.setValue("Mode", "Dark");
        settings.setValue("ReduceMotion", true);
        settings.setValue("ReduceTransparency", true);
        ASSERT_TRUE(settings.sync());
    }

    const auto theme = loadNordAppearance(config());

    EXPECT_EQ(theme.palette, SoftGlassPalette::Arctic);
    EXPECT_TRUE(theme.darkMode);
    EXPECT_TRUE(theme.reduceMotion);
    EXPECT_TRUE(theme.reduceTransparency);
}

TEST_F(NordAppearanceTest, InvalidPreferencesUseDefaults)
{
    {
        nord::base::Settings settings(config());
        settings.setValue("Palette", "Unknown");
        settings.setValue("Mode", "Unknown");
        ASSERT_TRUE(settings.sync());
    }

    const auto theme = loadNordAppearance(config());

    EXPECT_EQ(theme.palette, SoftGlassPalette::Boreal);
    EXPECT_FALSE(theme.darkMode);
}

TEST_F(NordAppearanceTest, AllPalettesSupportBothModes)
{
    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        const auto light =
            softGlassTheme(Theme::light(), palette, false);

        const auto dark =
            softGlassTheme(Theme::light(), palette, true);

        EXPECT_EQ(light.palette, palette);
        EXPECT_EQ(dark.palette, palette);

        EXPECT_FALSE(light.darkMode);
        EXPECT_TRUE(dark.darkMode);

        EXPECT_NE(light.background, dark.background);
        EXPECT_NE(light.text, dark.text);
    }
}

TEST_F(NordAppearanceTest, AlternateModePreservesPalette)
{
    const auto original = Theme::current();

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        Theme::setCurrent(
            softGlassTheme(Theme::light(), palette, false));

        const auto alternate =
            ColorProvider::forMode(true).theme();

        EXPECT_EQ(alternate.palette, palette);
        EXPECT_TRUE(alternate.darkMode);

        EXPECT_EQ(alternate.background,
                  softGlassColors(palette, true).matte);
    }

    Theme::setCurrent(original);
}


TEST_F(NordAppearanceTest, DefaultInterfaceTypefaceIsLora)
{
    EXPECT_EQ(Theme::light().fontFamily, "Lora");
    EXPECT_EQ(Theme::dark().fontFamily, "Lora");
    EXPECT_EQ(loadNordAppearance(config()).fontFamily, "Lora");
}

TEST_F(NordAppearanceTest, TypographyOverridesAreRespected)
{
    {
        nord::base::Settings settings(config());

        settings.setValue("FontFamily", "Liberation Sans");
        settings.setValue("FontPointSize", 14.);

        ASSERT_TRUE(settings.sync());
    }

    const auto theme = loadNordAppearance(config());

    EXPECT_EQ(theme.fontFamily, "Liberation Sans");
    EXPECT_DOUBLE_EQ(theme.fontPointSize, 14.);
}


TEST_F(NordAppearanceTest, CutefishUsesOriginalRenderer)
{
    for (const bool dark : {false, true}) {
        {
            nord::base::Settings settings(config());
            settings.setValue("Palette", "Cutefish");
            settings.setValue("Mode", dark ? "Dark" : "Light");
            ASSERT_TRUE(settings.sync());
        }

        const auto theme = loadNordAppearance(config());
        const auto original = dark ? Theme::dark() : Theme::light();

        EXPECT_FALSE(theme.palette.has_value());
        EXPECT_EQ(theme.darkMode, dark);
        EXPECT_EQ(theme.background, original.background);
        EXPECT_EQ(theme.secondBackground, original.secondBackground);
        EXPECT_EQ(theme.alternateBackground, original.alternateBackground);
        EXPECT_EQ(theme.text, original.text);
        EXPECT_EQ(theme.highlight, original.highlight);
        EXPECT_TRUE(theme.fontFamily.empty());
        EXPECT_EQ(theme.iconTheme, "Cutefish");
    }
}

TEST_F(NordAppearanceTest, CutefishRespectsFontOverride)
{
    {
        nord::base::Settings settings(config());
        settings.setValue("Palette", "Cutefish");
        settings.setValue("FontFamily", "Liberation Sans");
        ASSERT_TRUE(settings.sync());
    }

    const auto theme = loadNordAppearance(config());

    EXPECT_FALSE(theme.palette.has_value());
    EXPECT_EQ(theme.fontFamily, "Liberation Sans");
}


TEST_F(NordAppearanceTest, BuiltinThemeRegistry)
{
    EXPECT_EQ(builtinThemes().size(), 4u);

    for (const auto& definition : builtinThemes()) {
        EXPECT_EQ(
            findBuiltinTheme(definition.name),
            definition.id);

        EXPECT_EQ(
            findBuiltinTheme(definition.key),
            definition.id);

        for (bool dark : {false, true}) {
            const auto theme =
                makeBuiltinTheme(definition.id, dark);

            EXPECT_EQ(builtinThemeId(theme), definition.id);
            EXPECT_EQ(theme.palette, definition.palette);
            EXPECT_EQ(theme.darkMode, dark);
        }
    }

    EXPECT_FALSE(findBuiltinTheme("Unknown").has_value());
}

TEST_F(NordAppearanceTest, ThemeSwitchPreservesPreferences)
{
    auto theme = makeBuiltinTheme(
        BuiltinThemeId::Boreal, false);

    theme.fontFamily = "Liberation Sans";
    theme.fontPointSize = 14.;
    theme.reduceMotion = true;
    theme.reduceTransparency = true;

    for (const auto& definition : builtinThemes()) {
        theme = applyBuiltinTheme(
            theme, definition.id, true);

        EXPECT_EQ(builtinThemeId(theme), definition.id);
        EXPECT_EQ(theme.fontFamily, "Liberation Sans");
        EXPECT_DOUBLE_EQ(theme.fontPointSize, 14.);
        EXPECT_TRUE(theme.reduceMotion);
        EXPECT_TRUE(theme.reduceTransparency);
        EXPECT_TRUE(theme.darkMode);
    }
}

TEST_F(NordAppearanceTest, ThemeSwitchUsesDefaultTypefaces)
{
    auto theme = makeBuiltinTheme(
        BuiltinThemeId::Cutefish, false);

    EXPECT_TRUE(theme.fontFamily.empty());

    theme = applyBuiltinTheme(
        theme, BuiltinThemeId::Boreal, false);

    EXPECT_EQ(theme.fontFamily, "Lora");

    theme = applyBuiltinTheme(
        theme, BuiltinThemeId::Cutefish, true);

    EXPECT_TRUE(theme.fontFamily.empty());
}


TEST_F(NordAppearanceTest, ControlRendererDispatch)
{
    const auto cutefish = makeBuiltinTheme(
        BuiltinThemeId::Cutefish, false);

    const auto boreal = makeBuiltinTheme(
        BuiltinThemeId::Boreal, false);

    const auto& original = controlRenderersFor(cutefish);
    const auto& softGlass = controlRenderersFor(boreal);

    EXPECT_NE(original.paintButton, nullptr);
    EXPECT_NE(softGlass.paintButton, nullptr);
    EXPECT_NE(original.paintButton, softGlass.paintButton);

    EXPECT_FALSE(original.recessedButtonLabel);
    EXPECT_TRUE(softGlass.recessedButtonLabel);

    for (const auto& definition : builtinThemes()) {
        for (bool dark : {false, true}) {
            const auto theme =
                makeBuiltinTheme(definition.id, dark);

            const auto& renderers =
                controlRenderersFor(theme);

            const auto& expected =
                definition.id == BuiltinThemeId::Cutefish
                    ? original
                    : softGlass;

            EXPECT_EQ(&renderers, &expected);
        }
    }
}
