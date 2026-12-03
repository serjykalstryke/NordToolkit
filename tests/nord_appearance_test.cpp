#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>

#include "base/settings.h"
#include "ui/nord_appearance.h"
#include "ui/softglass_palette.h"
#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/window_perimeter.h"
#include "ui/floating_canvas.h"
#include "ui/text_area.h"
#include "ui/test_input.h"
#include "ui/scroll_view.h"
#include "ui/split_view.h"
#include "ui/label.h"
#include "ui/paper_surface.h"
#include "ui/frosted_surface.h"
#include "ui/header_button.h"
#include "ui/window_controls.h"
#include "ui/dialog_window.h"
#include "ui/scroll_bar.h"
#include "ui/sidebar.h"
#include "ui/button.h"
#include "ui/check_box.h"
#include "ui/switch.h"
#include "ui/slider.h"
#include "ui/progress_bar.h"
#include "ui/rotary_knob.h"
#include "ui/text_field.h"
#include "ui/search_field.h"
#include "ui/combo_box.h"
#include "ui/segmented_control.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/window.h"
#include "ui/image.h"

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


TEST_F(NordAppearanceTest, ExternalControlRendererRegistration)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    const ControlRenderers external{
        +[](Painter&, const RectF&,
            const ButtonRenderState&,
            const ColorProvider&) {},
        false
    };

    EXPECT_FALSE(registerControlRenderers(
        id, ControlRenderers{nullptr, false}));

    ASSERT_TRUE(registerControlRenderers(id, external));

    EXPECT_FALSE(registerControlRenderers(id, external));

    EXPECT_EQ(
        controlRenderersFor(theme).paintButton,
        external.paintButton);

    const auto boreal = makeBuiltinTheme(
        BuiltinThemeId::Boreal, false);

    EXPECT_NE(
        controlRenderersFor(boreal).paintButton,
        external.paintButton);

    EXPECT_TRUE(unregisterControlRenderers(id));

    EXPECT_EQ(
        controlRenderersFor(theme).paintButton,
        original.paintButton);
}

TEST_F(NordAppearanceTest, ButtonInvokesExternalRenderer)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct RestoreTheme {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~RestoreTheme()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    static int calls = 0;
    calls = 0;

    const ControlRenderers external{
        +[](Painter& painter,
            const RectF& bounds,
            const ButtonRenderState& state,
            const ColorProvider&) {

            ++calls;

            painter.fillRoundedRect(
                bounds, 4.,
                state.enabled
                    ? Color::rgb(0x7755AA)
                    : Color::rgb(0x888888));
        },
        false
    };

    ASSERT_TRUE(registerControlRenderers(id, external));

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(makeBuiltinTheme(id, false));

    Window window;
    window.resize({220., 160.});

    window.setContentView(
        std::make_unique<Button>("External renderer"));

    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(calls, 0);
}


TEST_F(NordAppearanceTest, PartialToggleRendererRegistration)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    static int checkCalls = 0;
    static int radioCalls = 0;
    static int switchCalls = 0;

    checkCalls = radioCalls = switchCalls = 0;

    ControlRenderers external{};

    external.paintCheckBox =
        +[](Painter&, const RectF&,
            const ToggleRenderState&,
            const ColorProvider&) {
            ++checkCalls;
        };

    external.paintRadioButton =
        +[](Painter&, const RectF&,
            const ToggleRenderState&,
            const ColorProvider&) {
            ++radioCalls;
        };

    external.paintSwitch =
        +[](Painter&, const RectF&,
            const ToggleRenderState&,
            double, double,
            const ColorProvider&) {
            ++switchCalls;
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    const auto& resolved = controlRenderersFor(theme);

    EXPECT_EQ(resolved.paintButton, original.paintButton);
    EXPECT_EQ(resolved.checkMarkStyle, original.checkMarkStyle);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window window;
    window.resize({300., 220.});

    auto controls = std::make_unique<Column>();

    controls->addChild<CheckBox>("Check")->setChecked(true);
    controls->addChild<RadioButton>("Radio")->setChecked(true);
    controls->addChild<Switch>("Switch")->setChecked(true);

    window.setContentView(std::move(controls));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(checkCalls, 0);
    EXPECT_GT(radioCalls, 0);
    EXPECT_GT(switchCalls, 0);
}


TEST_F(NordAppearanceTest, ExternalValueRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    static int sliderCalls = 0;
    static int progressCalls = 0;
    static int rotaryCalls = 0;

    sliderCalls = progressCalls = rotaryCalls = 0;

    ControlRenderers external{};

    external.paintSlider =
        +[](Painter&, const RectF&, const RectF&,
            const SliderRenderState& state,
            const ColorProvider&) {
            ++sliderCalls;
            EXPECT_DOUBLE_EQ(state.value, .25);
        };

    external.paintProgressBar =
        +[](Painter&, const RectF&,
            const ProgressRenderState& state,
            const ColorProvider&) {
            ++progressCalls;
            EXPECT_DOUBLE_EQ(state.value, .6);
        };

    external.paintRotaryKnob =
        +[](Painter&, const RectF&,
            const RotaryRenderState& state,
            const ColorProvider&) {
            ++rotaryCalls;
            EXPECT_DOUBLE_EQ(state.value, .8);
        };

    external.progressBarHeight = 12.;

    ASSERT_TRUE(registerControlRenderers(id, external));

    const auto& resolved = controlRenderersFor(theme);

    EXPECT_EQ(resolved.paintButton, original.paintButton);
    EXPECT_EQ(resolved.paintSwitch, original.paintSwitch);
    EXPECT_EQ(
        resolved.sliderHandleHeight,
        original.sliderHandleHeight);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window window;
    window.resize({320., 280.});

    auto controls = std::make_unique<Column>();

    auto* slider = controls->addChild<Slider>();
    slider->setRange(0., 1.);
    slider->setValue(.25);

    auto* progress = controls->addChild<ProgressBar>();
    progress->setValue(.6);

    EXPECT_DOUBLE_EQ(progress->sizeHint().height, 12.);

    controls->addChild<RotaryKnob>()->setValue(.8);

    window.setContentView(std::move(controls));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(sliderCalls, 0);
    EXPECT_GT(progressCalls, 0);
    EXPECT_GT(rotaryCalls, 0);
}


TEST_F(NordAppearanceTest, ExternalInputRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    static int textCalls = 0;
    static int searchCalls = 0;
    static int comboCalls = 0;

    textCalls = searchCalls = comboCalls = 0;

    ControlRenderers external{};

    external.paintInput =
        +[](Painter& painter, const RectF& bounds,
            const InputRenderState& state,
            const ColorProvider&) {
            switch (state.kind) {
            case InputKind::TextField:
                ++textCalls;
                break;
            case InputKind::SearchField:
                ++searchCalls;
                break;
            case InputKind::ComboBox:
                ++comboCalls;
                break;
            }

            painter.fillRoundedRect(
                bounds, 4., Color::rgb(0x7755AA));
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    const auto& resolved = controlRenderersFor(theme);

    EXPECT_EQ(
        resolved.inputTextStyle,
        original.inputTextStyle);

    EXPECT_EQ(
        resolved.paintSelection,
        original.paintSelection);

    EXPECT_EQ(resolved.paintButton, original.paintButton);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window window;
    window.resize({320., 240.});

    auto controls = std::make_unique<Column>();

    controls->addChild<TextField>()->setText("Text");
    controls->addChild<SearchField>("Search");

    controls->addChild<ComboBox>(
        std::vector<std::string>{"First", "Second"});

    window.setContentView(std::move(controls));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(textCalls, 0);
    EXPECT_GT(searchCalls, 0);
    EXPECT_GT(comboCalls, 0);
}


TEST_F(NordAppearanceTest, ExternalSegmentedRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    static int segmentedCalls = 0;
    static int tabCalls = 0;
    static int labelCalls = 0;

    segmentedCalls = tabCalls = labelCalls = 0;

    ControlRenderers external{};

    external.paintSegmented =
        +[](Painter& painter, const RectF& bounds,
            const SegmentedRenderState& state,
            std::span<const SegmentRenderItem> items,
            const ColorProvider&) {

            if (state.tabs)
                ++tabCalls;
            else
                ++segmentedCalls;

            ASSERT_EQ(items.size(), 2u);
            EXPECT_FALSE(items[0].selected);
            EXPECT_TRUE(items[1].selected);

            painter.fillRoundedRect(
                bounds, 4., Color::rgb(0x7755AA));
        };

    external.segmentLabelStyle =
        +[](const SegmentLabelState& state,
            const ColorProvider&) -> SegmentLabelStyle {

            ++labelCalls;

            return {
                state.selected
                    ? Color::rgb(0xFFFFFF)
                    : Color::rgb(0xBBBBBB),
                false
            };
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    EXPECT_EQ(
        controlRenderersFor(theme).paintInput,
        original.paintInput);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window window;
    window.resize({320., 240.});

    auto controls = std::make_unique<Column>();

    auto* segments = controls->addChild<SegmentedControl>(
        std::vector<std::string>{"First", "Second"});

    segments->setCurrentIndex(1);

    auto* tabs = controls->addChild<TabBar>(
        std::vector<std::string>{"First", "Second"});

    tabs->setCurrentIndex(1);

    window.setContentView(std::move(controls));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(segmentedCalls, 0);
    EXPECT_GT(tabCalls, 0);
    EXPECT_GT(labelCalls, 0);
}


TEST_F(NordAppearanceTest, ExternalNavigationRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            unregisterControlRenderers(
                BuiltinThemeId::Arctic);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    static int paintCalls = 0;
    static int textCalls = 0;

    static bool sawSelected = false;
    static bool sawDisabled = false;
    static bool sawArctic = false;

    paintCalls = textCalls = 0;
    sawSelected = sawDisabled = sawArctic = false;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    ControlRenderers external{};

    external.paintNavigation =
        +[](Painter& painter, const RectF& bounds,
            const NavigationRenderState& state,
            const Theme& effectiveTheme) {

            ++paintCalls;

            sawSelected |= state.selected;
            sawDisabled |= !state.enabled;

            sawArctic |= effectiveTheme.palette ==
                SoftGlassPalette::Arctic;

            painter.fillRoundedRect(
                bounds, 4., Color::rgb(0x7755AA));
        };

    external.navigationTextStyle =
        +[](const NavigationRenderState& state,
            const Theme&) -> NavigationTextStyle {

            ++textCalls;

            return {
                Color::rgb(0xFFFFFF),
                state.selected ? 600 : 400,
                false
            };
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    ASSERT_TRUE(registerControlRenderers(
        BuiltinThemeId::Arctic, external));

    EXPECT_EQ(
        controlRenderersFor(theme).paintMenuItem,
        original.paintMenuItem);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window window;
    window.resize({320., 260.});

    auto controls = std::make_unique<Column>();

    controls->addChild<NavigationItem>(
        "Selected", "folder")->setSelected(true);

    controls->addChild<NavigationItem>(
        "Disabled", "folder")->setEnabled(false);

    controls->addChild<NavigationItem>(
        "Arctic", "folder")->setPaletteOverride(
            SoftGlassPalette::Arctic);

    window.setContentView(std::move(controls));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(paintCalls, 0);
    EXPECT_GT(textCalls, 0);

    EXPECT_TRUE(sawSelected);
    EXPECT_TRUE(sawDisabled);
    EXPECT_TRUE(sawArctic);
}


TEST_F(NordAppearanceTest, ExternalScrollBarRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    static int verticalCalls = 0;
    static int horizontalCalls = 0;
    static bool sawDark = false;

    verticalCalls = horizontalCalls = 0;
    sawDark = false;

    ControlRenderers external{};

    external.paintScrollBar =
        +[](Painter& painter, const RectF& bounds,
            const ScrollBarRenderState& state,
            const ColorProvider& colors) {

            if (state.vertical)
                ++verticalCalls;
            else
                ++horizontalCalls;

            sawDark |= colors.darkMode();

            EXPECT_GT(state.trackLength, 0.);
            EXPECT_GT(state.handleLength, 0.);
            EXPECT_DOUBLE_EQ(state.thickness, 12.);

            painter.fillRoundedRect(
                bounds, 4., Color::rgb(0x7755AA));
        };

    external.scrollBarThickness = 12.;
    external.persistentScrollBar = true;

    ASSERT_TRUE(registerControlRenderers(id, external));

    const auto& resolved = controlRenderersFor(theme);

    EXPECT_EQ(
        resolved.paintScrollIndicator,
        original.paintScrollIndicator);

    EXPECT_EQ(
        resolved.paintNavigation,
        original.paintNavigation);

    EXPECT_TRUE(
        resolved.persistentScrollBar.value_or(false));

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    EXPECT_DOUBLE_EQ(
        ScrollBar::preferredThickness(), 12.);

    for (auto orientation : {
        ScrollBar::Orientation::Vertical,
        ScrollBar::Orientation::Horizontal
    }) {
        Window window;
        window.resize({220., 180.});

        auto bar = std::make_unique<ScrollBar>(
            orientation);

        bar->setRange(100., 500., 200.);
        bar->setAlwaysShown(true);

        bar->setDarkMode(
            orientation ==
                ScrollBar::Orientation::Vertical);

        window.setContentView(std::move(bar));
        window.show();

        const auto image = window.grab();

        EXPECT_GT(image.width(), 0);
    }

    EXPECT_GT(verticalCalls, 0);
    EXPECT_GT(horizontalCalls, 0);
    EXPECT_TRUE(sawDark);
}


TEST_F(NordAppearanceTest, ExternalDialogRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    static int buttonCalls = 0;
    static int textCalls = 0;
    static int surfaceCalls = 0;

    static bool sawPrimary = false;
    static bool sawDestructive = false;
    static bool sawSecondary = false;

    buttonCalls = textCalls = surfaceCalls = 0;
    sawPrimary = sawDestructive = sawSecondary = false;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    ControlRenderers external{};

    external.paintDialogButton =
        +[](Painter& painter, const RectF& bounds,
            const DialogButtonRenderState& state,
            const ColorProvider&) {

            ++buttonCalls;

            sawPrimary |= state.primary;
            sawDestructive |=
                state.primary && state.destructive;

            sawSecondary |= !state.primary;

            painter.fillRoundedRect(
                bounds, 4., Color::rgb(0x7755AA));
        };

    external.dialogButtonTextStyle =
        +[](const DialogButtonRenderState&,
            const ColorProvider&) -> DialogButtonTextStyle {

            ++textCalls;

            return {Color::rgb(0xFFFFFF), false};
        };

    external.paintDialogSurface =
        +[](Painter& painter, const RectF& bounds,
            bool, const ColorProvider&) {

            ++surfaceCalls;

            painter.fillRoundedRect(
                bounds, 8., Color::rgb(0x332244));
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    EXPECT_EQ(
        controlRenderersFor(theme).paintPopup,
        original.paintPopup);

    EXPECT_EQ(
        controlRenderersFor(theme).dialogGlassMaterial,
        original.dialogGlassMaterial);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window parent;
    parent.resize({400., 300.});
    parent.setContentView(std::make_unique<Column>());
    parent.show();
    parent.grab();

    ConfirmDialog dialog(
        &parent, "Remove item", "Confirm removal.");

    dialog.setDestructive(true);
    dialog.show();

    ASSERT_NE(dialog.window(), nullptr);

    const auto image = dialog.window()->grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(buttonCalls, 0);
    EXPECT_GT(textCalls, 0);
    EXPECT_GT(surfaceCalls, 0);

    EXPECT_TRUE(sawPrimary);
    EXPECT_TRUE(sawDestructive);
    EXPECT_TRUE(sawSecondary);
}


TEST_F(NordAppearanceTest, ExternalWindowDecorationRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    static int controlCalls = 0;
    static int headerCalls = 0;

    static bool sawClose = false;
    static bool sawTile = false;
    static bool sawDark = false;
    static bool sawPressed = false;
    static bool sawGlyph = false;

    controlCalls = headerCalls = 0;
    sawClose = sawTile = sawDark = false;
    sawPressed = sawGlyph = false;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    ControlRenderers external{};

    external.paintWindowControl =
        +[](Painter& painter, const RectF& bounds,
            const window_controls::State& state,
            const ColorProvider& colors) {

            ++controlCalls;

            sawClose |= state.artwork == "close";
            sawTile |= state.artwork == "tile";
            sawDark |= colors.darkMode();
            sawPressed |= state.pressed;

            painter.fillRoundedRect(
                bounds, 4., Color::rgb(0x7755AA));
        };

    external.paintHeaderButton =
        +[](Painter& painter, const RectF& bounds,
            const HeaderButtonRenderState& state,
            const ColorProvider&) {

            ++headerCalls;

            sawGlyph |= state.glyph == "chevron-left";

            painter.fillRoundedRect(
                bounds, 4., Color::rgb(0x7755AA));
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    EXPECT_EQ(
        controlRenderersFor(theme).paintDialogButton,
        original.paintDialogButton);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    // The standalone decoration bitmap API.
    window_controls::State state;

    state.artwork = "close";
    state.dark = true;
    state.pressed = true;

    const auto bitmap = window_controls::render(state, 1.5);

    EXPECT_FALSE(bitmap.isNull());
    EXPECT_EQ(bitmap.width(), 33);

    // Native window controls and application header buttons.
    Window window;
    window.resize({320., 240.});

    auto content = std::make_unique<Column>();

    auto* controls = content->addChild<WindowControls>();
    controls->setTilingAction([] {});

    auto* back = content->addChild<HeaderButton>();
    back->setGlyph("chevron-left");

    window.setContentView(std::move(content));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(controlCalls, 1);
    EXPECT_GT(headerCalls, 0);

    EXPECT_TRUE(sawClose);
    EXPECT_TRUE(sawTile);
    EXPECT_TRUE(sawDark);
    EXPECT_TRUE(sawPressed);
    EXPECT_TRUE(sawGlyph);
}


TEST_F(NordAppearanceTest, ExternalMaterialRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    static int frostCalls = 0;
    static int paperCalls = 0;
    static int labelCalls = 0;

    static bool sawNavigation = false;
    static bool sawDrawing = false;

    frostCalls = paperCalls = labelCalls = 0;
    sawNavigation = sawDrawing = false;

    auto theme = makeBuiltinTheme(id, false);
    theme.reduceTransparency = false;

    const auto original = controlRenderersFor(theme);

    ControlRenderers external{};

    external.paintFrostedSurface =
        +[](Painter& painter, RectF bounds,
            double, FrostedRole role,
            double, bool, const Theme&) {

            ++frostCalls;

            sawNavigation |=
                role == FrostedRole::Navigation;

            painter.fillRoundedRect(
                bounds, 4.,
                Color::rgb(0x7755AA));
        };

    external.paintPaperSurface =
        +[](Painter& painter, RectF bounds,
            const PaperStyle& style,
            const Theme&) {

            ++paperCalls;

            sawDrawing |=
                style.stock == PaperStock::Drawing;

            painter.fillRoundedRect(
                bounds, 2.,
                style.color.value_or(
                    Color::rgb(0xDDCCBB)));
        };

    external.recessedLabelStyle =
        +[](const Theme& theme)
            -> std::optional<RecessedLabelStyle> {

            ++labelCalls;

            if (theme.reduceTransparency)
                return std::nullopt;

            return RecessedLabelStyle{
                Color::rgb(0xFFFFFF).withAlpha(.5),
                Color::rgb(0x000000).withAlpha(.5)
            };
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    EXPECT_EQ(
        controlRenderersFor(theme).paintHeaderButton,
        original.paintHeaderButton);

    EXPECT_EQ(
        controlRenderersFor(theme).paintDialogButton,
        original.paintDialogButton);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window window;
    window.resize({320., 280.});

    auto content = std::make_unique<Column>();

    auto* frost = content->addChild<FrostedSurface>(
        FrostedRole::Navigation);

    frost->setLayoutHints({
        .fillWidth = true,
        .preferredHeight = 60.
    });

    frost->addChild<Label>("Navigation");

    PaperStyle style;
    style.stock = PaperStock::Drawing;
    style.color = Color::rgb(0xDDCCBB);

    auto* paper = content->addChild<PaperSurface>(style);

    paper->setLayoutHints({
        .fillWidth = true,
        .preferredHeight = 80.
    });

    paper->addChild<Label>("Paper");

    class ProbeLabel : public Label
    {
    public:
        using Label::Label;
        using Label::usesSubpixel;
    };

    auto* engraving = content->addChild<ProbeLabel>(
        "Recessed text");

    engraving->setRecessed(true);
    engraving->setSubpixelAntialiasing(true);

    EXPECT_FALSE(engraving->usesSubpixel());

    window.setContentView(std::move(content));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(frostCalls, 0);
    EXPECT_GT(paperCalls, 0);
    EXPECT_GT(labelCalls, 0);

    EXPECT_TRUE(sawNavigation);
    EXPECT_TRUE(sawDrawing);

    auto accessible = theme;
    accessible.reduceTransparency = true;

    EXPECT_FALSE(
        controlRenderersFor(accessible)
            .recessedLabelStyle(accessible)
            .has_value());
}


TEST_F(NordAppearanceTest, ExternalSplitAndScrollViewStyles)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    static int dividerCalls = 0;
    static bool sawHover = false;

    dividerCalls = 0;
    sawHover = false;

    ControlRenderers invalid{};
    invalid.scrollViewStyle =
        ScrollViewStyle{-1., 0., false};

    EXPECT_FALSE(
        registerControlRenderers(id, invalid));

    ControlRenderers external{};

    external.paintSplitDivider =
        +[](Painter& painter, const RectF& bounds,
            const SplitDividerRenderState& state,
            const Theme&) {

            ++dividerCalls;
            sawHover |= state.hovered;

            painter.fillRoundedRect(
                bounds, 2., Color::rgb(0x7755AA));
        };

    external.scrollViewStyle =
        ScrollViewStyle{11., 7., true};

    ASSERT_TRUE(registerControlRenderers(id, external));

    const auto& resolved = controlRenderersFor(theme);

    EXPECT_EQ(
        resolved.paintScrollBar,
        original.paintScrollBar);

    ASSERT_TRUE(resolved.scrollViewStyle.has_value());

    EXPECT_DOUBLE_EQ(
        resolved.scrollViewStyle->edgeInset, 11.);

    EXPECT_DOUBLE_EQ(
        resolved.scrollViewStyle->cornerGap, 7.);

    EXPECT_TRUE(
        resolved.scrollViewStyle->avoidCornerOverlap);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    {
        Window window;
        window.resize({520., 300.});

        auto split = std::make_unique<SplitView>();
        auto* view = split.get();

        view->setLeadingWidth(180.);

        window.setContentView(std::move(split));
        window.show();
        window.grab();

        const double boundary =
            view->leadingPane()->geometry().width;

        TestInput::movePointer(
            window,
            view->mapToWindow({boundary, 140.}));

        window.grab();

        EXPECT_GT(dividerCalls, 0);
        EXPECT_TRUE(sawHover);
    }

    {
        Window window;
        window.resize({320., 240.});

        auto scroll = std::make_unique<ScrollView>();
        auto* view = scroll.get();

        window.setContentView(std::move(scroll));
        window.show();
        window.grab();

        const double width =
            ScrollBar::preferredThickness();

        const double expected =
            view->localRect().width - width - 11.;

        bool found = false;

        for (const auto& child : view->children()) {
            const auto* bar =
                dynamic_cast<const ScrollBar*>(
                    child.get());

            if (!bar)
                continue;

            if (bar->geometry().width != width)
                continue;

            EXPECT_DOUBLE_EQ(
                bar->geometry().x, expected);

            EXPECT_DOUBLE_EQ(
                bar->geometry().y, 11.);

            found = true;
        }

        EXPECT_TRUE(found);
    }
}


TEST_F(NordAppearanceTest, ExternalTextAreaRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    static int frameCalls = 0;
    static int styleCalls = 0;
    static int selectionCalls = 0;

    frameCalls = styleCalls = selectionCalls = 0;

    const auto theme = makeBuiltinTheme(id, false);
    const auto original = controlRenderersFor(theme);

    ControlRenderers external{};

    external.paintTextArea =
        +[](Painter& painter, const RectF& bounds,
            const TextAreaRenderState& state,
            const ColorProvider&) {

            ++frameCalls;

            EXPECT_TRUE(state.enabled);

            painter.fillRoundedRect(
                bounds, 4.,
                Color::rgb(0xEEEEEE));
        };

    external.textAreaSelectionStyle =
        +[](const ColorProvider&)
            -> TextAreaSelectionStyle {

            ++styleCalls;

            return {true, .50};
        };

    external.paintTextAreaSelection =
        +[](SkCanvas&, const SkRect&, double scale,
            Color pigment, double radius,
            const ColorProvider&) {

            ++selectionCalls;

            EXPECT_GT(scale, 0.);
            EXPECT_DOUBLE_EQ(radius, 8.);

            EXPECT_EQ(
                pigment,
                Color::rgb(0x7755AA));
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    EXPECT_EQ(
        controlRenderersFor(theme).paintInput,
        original.paintInput);

    EXPECT_EQ(
        controlRenderersFor(theme).paintSelection,
        original.paintSelection);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    Window window;
    window.resize({400., 260.});

    auto area = std::make_unique<TextArea>();

    auto* editor = area.get();

    editor->setFrameVisible(true);
    editor->setPersistentSelection(true);
    editor->setLineHeightMultiplier(1.5);
    editor->setSelectionCornerRadius(8.);

    editor->setSelectionColors(
        Color::rgb(0x7755AA),
        Color::rgb(0xFFFFFF));

    editor->setText("First line\nSecond line");
    editor->selectAll();

    window.setContentView(std::move(area));
    window.show();

    const auto image = window.grab();

    EXPECT_GT(image.width(), 0);
    EXPECT_GT(frameCalls, 0);
    EXPECT_GT(styleCalls, 0);
    EXPECT_GE(selectionCalls, 2);
}


TEST_F(NordAppearanceTest, ExternalFloatingPanelAndPerimeterRenderers)
{
    constexpr auto id = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();
        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);
            Theme::setApplicationPaletteOverride(palette);
        }
    } restore;

    static int shadowCalls = 0;
    static int perimeterCalls = 0;

    shadowCalls = perimeterCalls = 0;

    auto theme = makeBuiltinTheme(id, false);
    theme.reduceTransparency = false;

    const auto original = controlRenderersFor(theme);

    ControlRenderers invalid{};

    invalid.floatingPanelBackdropStyle =
        FloatingPanelBackdropStyle{
            true, 24., -1.
        };

    EXPECT_FALSE(
        registerControlRenderers(id, invalid));

    ControlRenderers external{};

    external.paintFloatingPanelShadow =
        +[](Painter& painter, const RectF& bounds,
            const Theme&) {

            ++shadowCalls;

            painter.fillRoundedRect(
                bounds, 4.,
                Color::rgb(0x7755AA));
        };

    external.floatingPanelBackdropStyle =
        FloatingPanelBackdropStyle{
            false, 16., 4.
        };

    external.paintWindowPerimeter =
        +[](Painter& painter, RectF bounds,
            double radius, bool,
            const WindowStates& states,
            const Theme&) {

            ++perimeterCalls;

            EXPECT_DOUBLE_EQ(radius, 14.);

            if (!states.maximized &&
                !states.fullScreen &&
                !states.tiled) {

                painter.strokeRoundedRect(
                    bounds, radius,
                    Color::rgb(0x7755AA));
            }
        };

    ASSERT_TRUE(registerControlRenderers(id, external));

    const auto& resolved = controlRenderersFor(theme);

    EXPECT_EQ(
        resolved.paintTextArea,
        original.paintTextArea);

    EXPECT_EQ(
        resolved.paintFrostedSurface,
        original.paintFrostedSurface);

    ASSERT_TRUE(
        resolved.floatingPanelBackdropStyle.has_value());

    EXPECT_FALSE(
        resolved.floatingPanelBackdropStyle->enabled);

    EXPECT_DOUBLE_EQ(
        resolved.floatingPanelBackdropStyle->padding,
        16.);

    EXPECT_DOUBLE_EQ(
        resolved.floatingPanelBackdropStyle->blurSigma,
        4.);

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(theme);

    {
        Window window;
        window.resize({640., 420.});

        auto canvas =
            std::make_unique<FloatingCanvas>();

        auto* panel = canvas->addPanel(
            FloatingAnchor::TopRight);

        panel->addChild<Label>("Floating panel");

        window.setContentView(std::move(canvas));
        window.show();

        const auto image = window.grab();

        EXPECT_GT(image.width(), 0);
        EXPECT_GT(shadowCalls, 0);
    }

    {
        Window window;
        window.resize({320., 240.});

        window.setContentView(
            std::make_unique<WindowPerimeter>());

        window.show();

        const auto image = window.grab();

        EXPECT_GT(image.width(), 0);
        EXPECT_GT(perimeterCalls, 0);
    }
}


TEST_F(NordAppearanceTest, IndependentNamedThemeIdentities)
{
    NamedThemeDefinition one;

    one.id = "test.independent-one";
    one.name = "Independent One";

    one.light = makeBuiltinTheme(
        BuiltinThemeId::Cutefish, false);

    one.dark = makeBuiltinTheme(
        BuiltinThemeId::Cutefish, true);

    one.light.background = Color::rgb(0xF4E8DC);
    one.dark.background = Color::rgb(0x29243A);

    one.light.highlight = Color::rgb(0x7755AA);
    one.dark.highlight = Color::rgb(0xAA88DD);

    one.light.fontFamily = "Test Typeface";

    auto two = one;

    two.id = "test.independent-two";
    two.name = "Independent Two";

    two.light.background = Color::rgb(0xDCE8F4);

    ASSERT_TRUE(registerNamedTheme(one));
    ASSERT_TRUE(registerNamedTheme(two));

    EXPECT_FALSE(registerNamedTheme(one));

    auto invalid = one;

    invalid.id = "cutefish";
    EXPECT_FALSE(registerNamedTheme(invalid));

    invalid.id = "Invalid Theme ID";
    EXPECT_FALSE(registerNamedTheme(invalid));

    invalid.id = "test.invalid-parent";
    invalid.rendererBase = BuiltinThemeId::Arctic;

    EXPECT_FALSE(registerNamedTheme(invalid));

    const auto first = makeTheme(one.id, false);
    const auto second = makeTheme(two.id, false);
    const auto night = makeTheme(one.id, true);

    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    ASSERT_TRUE(night.has_value());

    EXPECT_EQ(themeIdentity(*first), one.id);
    EXPECT_EQ(themeIdentity(*second), two.id);
    EXPECT_EQ(themeIdentity(*night), one.id);

    EXPECT_EQ(first->palette, second->palette);
    EXPECT_FALSE(first->palette.has_value());

    EXPECT_NE(first->background, second->background);

    EXPECT_EQ(
        first->background,
        Color::rgb(0xF4E8DC));

    EXPECT_EQ(
        night->background,
        Color::rgb(0x29243A));

    EXPECT_EQ(first->fontFamily, "Test Typeface");

    EXPECT_FALSE(first->darkMode);
    EXPECT_TRUE(night->darkMode);

    EXPECT_FALSE(
        makeTheme("test.nonexistent", false)
            .has_value());

    const auto builtin = makeTheme("Boreal", false);

    ASSERT_TRUE(builtin.has_value());

    EXPECT_EQ(themeIdentity(*builtin), "boreal");

    const auto switched = applyBuiltinTheme(
        *first, BuiltinThemeId::Arctic, false);

    EXPECT_EQ(themeIdentity(switched), "arctic");
    EXPECT_TRUE(switched.themeId.empty());
}

TEST_F(NordAppearanceTest, NamedThemeColorProviderModes)
{
    struct Restore {
        Theme previous = Theme::baseTheme();

        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            Theme::setCurrent(previous);

            Theme::setApplicationPaletteOverride(
                palette);
        }
    } restore;

    NamedThemeDefinition definition;

    definition.id = "test.mode-provider";
    definition.name = "Mode Provider";

    definition.light = makeBuiltinTheme(
        BuiltinThemeId::Cutefish, false);

    definition.dark = makeBuiltinTheme(
        BuiltinThemeId::Cutefish, true);

    definition.light.background =
        Color::rgb(0xFFEEDD);

    definition.dark.background =
        Color::rgb(0x221133);

    definition.dark.text =
        Color::rgb(0xDDEEFF);

    ASSERT_TRUE(registerNamedTheme(definition));

    const auto appearance =
        makeTheme(definition.id, false);

    ASSERT_TRUE(appearance.has_value());

    Theme::setApplicationPaletteOverride(std::nullopt);
    Theme::setCurrent(*appearance);

    const auto& light =
        ColorProvider::forMode(false).theme();

    const auto& dark =
        ColorProvider::forMode(true).theme();

    EXPECT_EQ(themeIdentity(light), definition.id);
    EXPECT_EQ(themeIdentity(dark), definition.id);

    EXPECT_EQ(
        light.background,
        Color::rgb(0xFFEEDD));

    EXPECT_EQ(
        dark.background,
        Color::rgb(0x221133));

    EXPECT_EQ(dark.text, Color::rgb(0xDDEEFF));

    EXPECT_FALSE(light.darkMode);
    EXPECT_TRUE(dark.darkMode);

    // An explicit legacy palette override must not
    // accidentally continue identifying as a named theme.
    Theme::setApplicationPaletteOverride(
        SoftGlassPalette::Arctic);

    EXPECT_EQ(
        themeIdentity(Theme::current()),
        "arctic");

    EXPECT_EQ(
        themeIdentity(Theme::baseTheme()),
        definition.id);

    Theme::setApplicationPaletteOverride(std::nullopt);

    EXPECT_EQ(
        themeIdentity(Theme::current()),
        definition.id);
}


TEST_F(NordAppearanceTest, IndependentNamedRendererRegistration)
{
    constexpr auto builtinId = BuiltinThemeId::Cutefish;

    struct Restore {
        Theme previous = Theme::baseTheme();

        std::optional<SoftGlassPalette> palette =
            Theme::applicationPaletteOverride();

        ~Restore()
        {
            unregisterControlRenderers(
                "test.renderer-one");

            unregisterControlRenderers(
                "test.renderer-two");

            unregisterControlRenderers(
                BuiltinThemeId::Cutefish);

            Theme::setCurrent(previous);

            Theme::setApplicationPaletteOverride(
                palette);
        }
    } restore;

    NamedThemeDefinition one;

    one.id = "test.renderer-one";
    one.name = "Renderer One";

    one.light = makeBuiltinTheme(
        builtinId, false);

    one.dark = makeBuiltinTheme(
        builtinId, true);

    auto two = one;

    two.id = "test.renderer-two";
    two.name = "Renderer Two";

    ASSERT_TRUE(registerNamedTheme(one));
    ASSERT_TRUE(registerNamedTheme(two));

    const auto first = makeTheme(one.id, false);
    const auto second = makeTheme(two.id, false);
    const auto night = makeTheme(one.id, true);

    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    ASSERT_TRUE(night.has_value());

    const auto classic =
        makeBuiltinTheme(builtinId, false);

    const auto original =
        controlRenderersFor(classic);

    static int firstCalls = 0;
    static int secondCalls = 0;

    firstCalls = secondCalls = 0;

    ControlRenderers firstRenderers{};

    firstRenderers.paintButton =
        +[](Painter& painter, const RectF& bounds,
            const ButtonRenderState&,
            const ColorProvider& colors) {

            ++firstCalls;

            EXPECT_EQ(
                themeIdentity(colors.theme()),
                "test.renderer-one");

            painter.fillRoundedRect(
                bounds, 4.,
                Color::rgb(0x7755AA));
        };

    ControlRenderers secondRenderers{};

    secondRenderers.paintButton =
        +[](Painter& painter, const RectF& bounds,
            const ButtonRenderState&,
            const ColorProvider& colors) {

            ++secondCalls;

            EXPECT_EQ(
                themeIdentity(colors.theme()),
                "test.renderer-two");

            painter.fillRoundedRect(
                bounds, 8.,
                Color::rgb(0x448866));
        };

    EXPECT_FALSE(
        registerControlRenderers(
            "test.unknown-theme",
            firstRenderers));

    EXPECT_FALSE(
        registerControlRenderers(
            one.id, ControlRenderers{}));

    ControlRenderers invalid{};

    invalid.scrollBarThickness = -1.;

    EXPECT_FALSE(
        registerControlRenderers(
            one.id, invalid));

    ASSERT_TRUE(
        registerControlRenderers(
            one.id, firstRenderers));

    EXPECT_FALSE(
        registerControlRenderers(
            one.id, firstRenderers));

    // Themes sharing identical palette data must
    // still resolve to independent renderers.

    EXPECT_EQ(
        controlRenderersFor(*first).paintButton,
        firstRenderers.paintButton);

    EXPECT_EQ(
        controlRenderersFor(*night).paintButton,
        firstRenderers.paintButton);

    EXPECT_EQ(
        controlRenderersFor(*second).paintButton,
        original.paintButton);

    EXPECT_EQ(
        controlRenderersFor(classic).paintButton,
        original.paintButton);

    ASSERT_TRUE(
        registerControlRenderers(
            two.id, secondRenderers));

    EXPECT_EQ(
        controlRenderersFor(*second).paintButton,
        secondRenderers.paintButton);

    EXPECT_EQ(
        controlRenderersFor(*first).paintCheckBox,
        original.paintCheckBox);

    EXPECT_EQ(
        controlRenderersFor(*second).paintTextArea,
        original.paintTextArea);

    // A built-in override must remain isolated
    // from independently named themes.

    ControlRenderers builtinOverride{};

    builtinOverride.paintButton =
        +[](Painter&, const RectF&,
            const ButtonRenderState&,
            const ColorProvider&) {};

    ASSERT_TRUE(
        registerControlRenderers(
            "cutefish", builtinOverride));

    EXPECT_EQ(
        controlRenderersFor(classic).paintButton,
        builtinOverride.paintButton);

    EXPECT_EQ(
        controlRenderersFor(*first).paintButton,
        firstRenderers.paintButton);

    EXPECT_EQ(
        controlRenderersFor(*second).paintButton,
        secondRenderers.paintButton);

    // Exercise actual toolkit controls.

    Theme::setApplicationPaletteOverride(std::nullopt);

    const auto paintWindow = [](const Theme& theme) {
        Theme::setCurrent(theme);

        Window window;
        window.resize({320., 220.});

        auto content = std::make_unique<Column>();

        content->addChild<Button>("Independent theme");

        window.setContentView(std::move(content));
        window.show();

        const auto image = window.grab();

        EXPECT_GT(image.width(), 0);
    };

    paintWindow(*first);

    EXPECT_GT(firstCalls, 0);
    EXPECT_EQ(secondCalls, 0);

    paintWindow(*second);

    EXPECT_GT(secondCalls, 0);

    const int previousCalls = firstCalls;

    paintWindow(*night);

    EXPECT_GT(firstCalls, previousCalls);

    // Removing an override restores the immutable
    // inherited renderer, not another theme's override.

    ASSERT_TRUE(
        unregisterControlRenderers(one.id));

    EXPECT_EQ(
        controlRenderersFor(*first).paintButton,
        original.paintButton);

    EXPECT_EQ(
        controlRenderersFor(*second).paintButton,
        secondRenderers.paintButton);

    EXPECT_EQ(
        controlRenderersFor(classic).paintButton,
        builtinOverride.paintButton);

    EXPECT_FALSE(
        unregisterControlRenderers(one.id));

    ASSERT_TRUE(
        unregisterControlRenderers("cutefish"));

    EXPECT_EQ(
        controlRenderersFor(classic).paintButton,
        original.paintButton);
}


TEST_F(NordAppearanceTest, SavesNativeThemePreference)
{
    ASSERT_TRUE(saveNordAppearanceTheme(
        BuiltinThemeId::Arctic, config()));

    EXPECT_EQ(
        builtinThemeId(loadNordAppearance(config())),
        BuiltinThemeId::Arctic);

    ASSERT_TRUE(saveNordAppearanceTheme(
        BuiltinThemeId::Tundra, config()));

    EXPECT_EQ(
        builtinThemeId(loadNordAppearance(config())),
        BuiltinThemeId::Tundra);
}

TEST_F(NordAppearanceTest, SavesNativeModePreference)
{
    ASSERT_TRUE(saveNordAppearanceMode(true, config()));
    EXPECT_TRUE(loadNordAppearance(config()).darkMode);

    ASSERT_TRUE(saveNordAppearanceMode(false, config()));
    EXPECT_FALSE(loadNordAppearance(config()).darkMode);
}

TEST_F(NordAppearanceTest, SavingPreservesOtherPreferences)
{
    {
        nord::base::Settings settings(config());
        settings.setValue("FontFamily", "Liberation Sans");
        settings.setValue("FontPointSize", 14.);
        settings.setValue("ReduceMotion", true);
        settings.setValue("ReduceTransparency", true);
        settings.setValue("FuturePreference", "Retained");
        ASSERT_TRUE(settings.sync());
    }

    ASSERT_TRUE(saveNordAppearanceTheme(
        BuiltinThemeId::Tundra, config()));

    ASSERT_TRUE(saveNordAppearanceMode(true, config()));

    const auto theme = loadNordAppearance(config());

    EXPECT_EQ(theme.palette, SoftGlassPalette::Tundra);
    EXPECT_TRUE(theme.darkMode);
    EXPECT_EQ(theme.fontFamily, "Liberation Sans");
    EXPECT_DOUBLE_EQ(theme.fontPointSize, 14.);
    EXPECT_TRUE(theme.reduceMotion);
    EXPECT_TRUE(theme.reduceTransparency);

    const nord::base::Settings settings(config());

    EXPECT_EQ(
        settings.stringValue("FuturePreference"),
        "Retained");
}

TEST_F(NordAppearanceTest, CreatesConfigurationDirectory)
{
    const auto nested =
        (directory / "nordos" / "appearance.conf").string();

    ASSERT_TRUE(saveNordAppearanceTheme(
        BuiltinThemeId::Arctic, nested));

    EXPECT_TRUE(std::filesystem::exists(nested));

    EXPECT_EQ(
        loadNordAppearance(nested).palette,
        SoftGlassPalette::Arctic);
}

TEST_F(NordAppearanceTest, ReportsUnwritableConfiguration)
{
    const auto invalid =
        (directory / "missing-parent" / "appearance.conf").string();

    // A regular file cannot serve as the configuration directory.
    {
        nord::base::Settings blocker(
            (directory / "missing-parent").string());

        blocker.setValue("Blocker", true);
        ASSERT_TRUE(blocker.sync());
    }

    EXPECT_FALSE(saveNordAppearanceMode(true, invalid));
}


TEST_F(NordAppearanceTest, NativeTypographyPersistence)
{
    ASSERT_TRUE(saveNordAppearanceFontFamily(
        "Liberation Sans", config()));

    ASSERT_TRUE(saveNordAppearanceFixedFontFamily(
        "Liberation Mono", config()));

    ASSERT_TRUE(saveNordAppearanceFontPointSize(
        12.5, config()));

    const auto theme = loadNordAppearance(config());

    EXPECT_EQ(theme.fontFamily, "Liberation Sans");
    EXPECT_EQ(theme.fixedFontFamily, "Liberation Mono");
    EXPECT_DOUBLE_EQ(theme.fontPointSize, 12.5);
}

TEST_F(NordAppearanceTest, RestoresThemeDefaultTypeface)
{
    ASSERT_TRUE(saveNordAppearanceFontFamily(
        "Liberation Sans", config()));

    ASSERT_TRUE(saveNordAppearanceFontFamily(
        "", config()));

    EXPECT_EQ(loadNordAppearance(config()).fontFamily,
              "Lora");

    ASSERT_TRUE(saveNordAppearanceTheme(
        BuiltinThemeId::Cutefish, config()));

    EXPECT_TRUE(
        loadNordAppearance(config()).fontFamily.empty());
}

TEST_F(NordAppearanceTest, RestoresDefaultFixedTypeface)
{
    ASSERT_TRUE(saveNordAppearanceFixedFontFamily(
        "Liberation Mono", config()));

    ASSERT_TRUE(saveNordAppearanceFixedFontFamily(
        "", config()));

    EXPECT_TRUE(
        loadNordAppearance(config()).fixedFontFamily.empty());
}

TEST_F(NordAppearanceTest, RejectsInvalidNativeFontSizes)
{
    ASSERT_TRUE(saveNordAppearanceFontPointSize(
        12., config()));

    EXPECT_FALSE(saveNordAppearanceFontPointSize(
        6., config()));

    EXPECT_FALSE(saveNordAppearanceFontPointSize(
        41., config()));

    EXPECT_DOUBLE_EQ(
        loadNordAppearance(config()).fontPointSize, 12.);
}

TEST_F(NordAppearanceTest, TypographyPreservesTheme)
{
    ASSERT_TRUE(saveNordAppearanceTheme(
        BuiltinThemeId::Arctic, config()));

    ASSERT_TRUE(saveNordAppearanceMode(true, config()));

    ASSERT_TRUE(saveNordAppearanceFontFamily(
        "Liberation Sans", config()));

    const auto theme = loadNordAppearance(config());

    EXPECT_EQ(theme.palette, SoftGlassPalette::Arctic);
    EXPECT_TRUE(theme.darkMode);
    EXPECT_EQ(theme.fontFamily, "Liberation Sans");
}


TEST_F(NordAppearanceTest, FontRenderingDefaultsAreInherited)
{
    const auto theme = loadNordAppearance(config());

    EXPECT_FALSE(theme.fontAntialias.has_value());
    EXPECT_FALSE(theme.fontHinting.has_value());
}

TEST_F(NordAppearanceTest, PersistsFontRenderingPreferences)
{
    ASSERT_TRUE(saveNordAppearanceAntialias(
        false, config()));

    ASSERT_TRUE(saveNordAppearanceHinting(
        FontHinting::Full, config()));

    const auto theme = loadNordAppearance(config());

    ASSERT_TRUE(theme.fontAntialias.has_value());
    EXPECT_FALSE(*theme.fontAntialias);

    EXPECT_EQ(theme.fontHinting, FontHinting::Full);
}

TEST_F(NordAppearanceTest, RestoresFontRenderingDefaults)
{
    ASSERT_TRUE(saveNordAppearanceAntialias(
        false, config()));

    ASSERT_TRUE(saveNordAppearanceHinting(
        FontHinting::Full, config()));

    ASSERT_TRUE(saveNordAppearanceAntialias(
        std::nullopt, config()));

    ASSERT_TRUE(saveNordAppearanceHinting(
        std::nullopt, config()));

    const auto theme = loadNordAppearance(config());

    EXPECT_FALSE(theme.fontAntialias.has_value());
    EXPECT_FALSE(theme.fontHinting.has_value());
}


TEST_F(NordAppearanceTest, AutoRetainsCurrentAppearance)
{
    ASSERT_TRUE(saveNordAppearanceMode(true, config()));

    ASSERT_TRUE(saveNordAppearanceMode(
        NordAppearanceMode::Auto, config()));

    EXPECT_EQ(loadNordAppearanceMode(config()),
              NordAppearanceMode::Auto);

    EXPECT_TRUE(loadNordAppearance(config()).darkMode);
}

TEST_F(NordAppearanceTest, AutoFollowsEffectiveMode)
{
    ASSERT_TRUE(saveNordAppearanceMode(
        NordAppearanceMode::Auto, config()));

    for (bool dark : {true, false}) {
        nord::base::Settings settings(config());

        settings.setValue(
            "EffectiveMode", dark ? "Dark" : "Light");

        ASSERT_TRUE(settings.sync());

        EXPECT_EQ(loadNordAppearance(config()).darkMode,
                  dark);

        EXPECT_EQ(loadNordAppearanceMode(config()),
                  NordAppearanceMode::Auto);
    }
}

TEST_F(NordAppearanceTest, ManualModeOverridesSchedule)
{
    ASSERT_TRUE(saveNordAppearanceMode(
        NordAppearanceMode::Auto, config()));

    ASSERT_TRUE(saveNordAppearanceMode(false, config()));

    nord::base::Settings settings(config());

    // A delayed scheduler update must not override
    // an explicit manual appearance preference.
    settings.setValue("EffectiveMode", "Dark");
    ASSERT_TRUE(settings.sync());

    EXPECT_FALSE(loadNordAppearance(config()).darkMode);

    EXPECT_EQ(loadNordAppearanceMode(config()),
              NordAppearanceMode::Light);
}

TEST_F(NordAppearanceTest, ThemeSelectionPreservesAuto)
{
    ASSERT_TRUE(saveNordAppearanceMode(
        NordAppearanceMode::Auto, config()));

    ASSERT_TRUE(saveNordAppearanceTheme(
        BuiltinThemeId::Tundra, config()));

    EXPECT_EQ(loadNordAppearanceMode(config()),
              NordAppearanceMode::Auto);

    EXPECT_EQ(loadNordAppearance(config()).palette,
              SoftGlassPalette::Tundra);
}


TEST_F(NordAppearanceTest, SidebarHeaderMovesWindow)
{
    Window window;
    window.resize({640., 400.});

    auto split = std::make_unique<SplitView>();
    auto* layout = split.get();

    layout->setLeadingWidth(220.);

    auto* sidebar =
        layout->leadingPane()->addChild<Sidebar>();

    sidebar->setMargins({12., 50., 12., 12.});
    sidebar->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    layout->topLeadingControls()
          ->addChild<WindowControls>();

    auto* action = sidebar->addChild<Button>("Action");

    int activations = 0;
    action->onClicked = [&] { ++activations; };

    window.setContentView(std::move(split));
    window.show();
    window.grab();

    const int before = TestInput::moveRequests(window);

    const auto point =
        sidebar->mapToWindow({190., 20.});

    TestInput::click(window, point);

    EXPECT_EQ(TestInput::moveRequests(window), before + 1);

    TestInput::click(window, point, MouseButton::Right);

    EXPECT_EQ(TestInput::moveRequests(window), before + 1);

    const auto bounds = action->localRect();

    TestInput::click(
        window,
        action->mapToWindow({
            bounds.width / 2.,
            bounds.height / 2.
        }));

    EXPECT_EQ(activations, 1);
    EXPECT_EQ(TestInput::moveRequests(window), before + 1);

    layout->setCollapsed(true);
    window.grab();

    TestInput::click(window, {190., 20.});

    EXPECT_EQ(TestInput::moveRequests(window), before + 1);
}

TEST_F(NordAppearanceTest, SidebarUsesCompositorBackdrop)
{
    struct RestoreAppearance
    {
        Theme original;
        std::optional<SoftGlassPalette> override;

        ~RestoreAppearance()
        {
            TestInput::setGlassAvailable(false);
            Theme::setApplicationPaletteOverride(override);
            Theme::setCurrent(original);
        }
    } restore{
        Theme::baseTheme(),
        Theme::applicationPaletteOverride()
    };

    Theme::setApplicationPaletteOverride(std::nullopt);

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        TestInput::setGlassAvailable(true);

        auto theme =
            softGlassTheme(Theme::light(), palette, false);

        theme.reduceTransparency = false;
        Theme::setCurrent(theme);

        Window window;
        window.resize({640., 400.});
        window.setScale(1.);
        window.setBackgroundColor(Color::rgb(0xCCCCCC));

        auto split = std::make_unique<SplitView>();
        auto* layout = split.get();

        layout->setLeadingWidth(220.);

        auto* sidebar =
            layout->leadingPane()->addChild<Sidebar>();

        sidebar->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        window.setContentView(std::move(split));
        window.show();

        window.setBackgroundBlur({}, 0.);

        const auto translucent = window.grab();

        EXPECT_GT(translucent.pixel(100, 200).a, 0);
        EXPECT_LT(translucent.pixel(100, 200).a, 255);

        EXPECT_EQ(translucent.pixel(400, 200).a, 255);

        theme.reduceTransparency = true;
        Theme::setCurrent(theme);

        const auto accessible = window.grab();
        EXPECT_EQ(accessible.pixel(100, 200).a, 255);

        theme.reduceTransparency = false;
        Theme::setCurrent(theme);

        TestInput::setGlassAvailable(false);

        const auto fallback = window.grab();
        EXPECT_EQ(fallback.pixel(100, 200).a, 255);

        TestInput::setGlassAvailable(true);

        layout->setCollapsed(true);

        const auto collapsed = window.grab();
        EXPECT_EQ(collapsed.pixel(100, 200).a, 255);

        layout->setCollapsed(false);

        const auto expanded = window.grab();
        EXPECT_LT(expanded.pixel(100, 200).a, 255);
    }
}
