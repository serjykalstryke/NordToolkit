#include <gtest/gtest.h>

#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"
#include "ui/image.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "ui/label.h"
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

TEST(SoftGlassMaterialTest, IlluminationFollowsState)
{
    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        const auto theme =
            softGlassTheme(Theme::light(), palette, true);

        const auto brightness = [](Color c) {
            return .2126 * c.r +
                   .7152 * c.g +
                   .0722 * c.b;
        };

        const auto resting = render(
            theme, SoftGlassMaterial::Resin);

        const auto hovered = render(
            theme, SoftGlassMaterial::Hovered);

        const auto selected = render(
            theme, SoftGlassMaterial::Engaged);

        EXPECT_GT(
            brightness(hovered.pixel(50, 30)),
            brightness(resting.pixel(50, 30)));

        EXPECT_GT(
            brightness(selected.pixel(50, 30)),
            brightness(hovered.pixel(50, 30)));
    }
}

TEST(SoftGlassMaterialTest, RestingResinHasBaseIllumination)
{
    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        auto theme =
            softGlassTheme(Theme::light(), palette, true);

        auto brightness = [](Color c) {
            return .2126 * c.r +
                   .7152 * c.g +
                   .0722 * c.b;
        };

        auto disabled = render(
            theme, SoftGlassMaterial::Disabled);

        auto resting = render(
            theme, SoftGlassMaterial::Resin);

        auto hovered = render(
            theme, SoftGlassMaterial::Hovered);

        auto engaged = render(
            theme, SoftGlassMaterial::Engaged);

        EXPECT_LT(brightness(disabled.pixel(50, 30)),
                  brightness(resting.pixel(50, 30)));

        EXPECT_LT(brightness(resting.pixel(50, 30)),
                  brightness(hovered.pixel(50, 30)));

        EXPECT_LT(brightness(hovered.pixel(50, 30)),
                  brightness(engaged.pixel(50, 30)));
    }
}

TEST(SoftGlassMaterialTest, DisabledResinRetainsDepth)
{
    const auto image = render(
        boreal(), SoftGlassMaterial::Disabled);

    const auto center = image.pixel(50, 30);

    bool hasOpticalVariation = false;

    for (int y = 15; y < 45; ++y) {
        for (int x = 25; x < 75; ++x) {
            if (image.pixel(x, y) != center)
                hasOpticalVariation = true;
        }
    }

    EXPECT_TRUE(hasOpticalVariation);

    // Disabled resin must still transmit its background.
    auto light = boreal();
    auto dark = light;

    light.background = Color::rgb(0xFFFFFF);
    dark.background = Color::rgb(0x000000);

    const auto a = render(
        light, SoftGlassMaterial::Disabled);
    const auto b = render(
        dark, SoftGlassMaterial::Disabled);

    EXPECT_GT(
        int(a.pixel(50, 30).r) -
        int(b.pixel(50, 30).r), 25);
}

#include "ui/button.h"
#include "ui/test_input.h"

TEST(SoftGlassMaterialTest, NativeButtonLightsWhenPressed)
{
    struct ThemeRestore {
        Theme original = Theme::current();
        ~ThemeRestore() { Theme::setCurrent(original); }
    } restore;

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        const auto theme =
            softGlassTheme(Theme::light(), palette, true);

        Theme::setCurrent(theme);

        Window window;
        window.setScale(1);
        window.resize({160, 100});
        window.setBackgroundColor(theme.background);

        auto root = std::make_unique<View>();
        auto* button = root->addChild<Button>("");
        button->setGeometry({20, 20, 100, 50});

        window.setContentView(std::move(root));
        window.show();
        window.grab();

        const auto brightness = [](Color c) {
            return .2126 * c.r +
                   .7152 * c.g +
                   .0722 * c.b;
        };

        TestInput::movePointer(window, {70, 45});

        const auto hovered = window.grab();

        TestInput::press(window, {70, 45});

        const auto pressed = window.grab();

        TestInput::release(window, {70, 45});

        const auto released = window.grab();

        EXPECT_GT(
            brightness(pressed.pixel(70, 45)),
            brightness(hovered.pixel(70, 45)) + 30);

        EXPECT_LT(
            brightness(released.pixel(70, 45)),
            brightness(pressed.pixel(70, 45)));
    }
}

#include "ui/check_box.h"
#include "ui/switch.h"

namespace {

template<typename Control>
void verifySoftGlassToggle(
    PointF sample, bool illuminatesOnPress = true)
{
    struct RestoreTheme {
        Theme original = Theme::current();
        ~RestoreTheme() { Theme::setCurrent(original); }
    } restore;

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        auto theme =
            softGlassTheme(Theme::light(), palette, true);

        // Static electrical-state assertions must not
        // depend on the progress of an animation.
        if (!illuminatesOnPress)
            theme.reduceMotion = true;

        Theme::setCurrent(theme);

        Window window;
        window.setScale(1);
        window.resize({160, 100});
        window.setBackgroundColor(theme.background);

        auto root = std::make_unique<View>();

        auto* control = root->addChild<Control>("");
        control->setGeometry({20, 20, 80, 40});

        int toggles = 0;

        control->onToggled = [&](bool) {
            ++toggles;
        };

        window.setContentView(std::move(root));
        window.show();
        window.grab();

        const auto brightness = [&](const Image& image) {
            const auto c = image.pixel(
                int(sample.x), int(sample.y));

            return .2126 * c.r +
                   .7152 * c.g +
                   .0722 * c.b;
        };

        TestInput::movePointer(window, sample);

        const auto hovered = window.grab();

        TestInput::press(window, sample);

        const auto pressed = window.grab();

        if (illuminatesOnPress) {
            EXPECT_GT(
                brightness(pressed),
                brightness(hovered));
        } else {
            EXPECT_NEAR(
                brightness(pressed),
                brightness(hovered), .01);
        }

        const auto controlBrightness = [](const Image& image) {
            double total = 0.;
            for (int y = 20; y < 60; ++y) {
                for (int x = 20; x < 100; ++x) {
                    const auto c = image.pixel(x, y);
                    total += .2126 * c.r +
                             .7152 * c.g +
                             .0722 * c.b;
                }
            }
            return total / 3200.;
        };

        EXPECT_FALSE(control->isChecked());

        TestInput::release(window, sample);

        EXPECT_TRUE(control->isChecked());
        EXPECT_EQ(toggles, 1);

        if (!illuminatesOnPress) {
            // Verify settled electrical states separately
            // from the animated user interaction.
            control->setChecked(false);
            const double off =
                controlBrightness(window.grab());

            control->setChecked(true);
            const double on =
                controlBrightness(window.grab());

            EXPECT_GT(on, off);

            control->setEnabled(false);

            const double disabled =
                controlBrightness(window.grab());

            EXPECT_LT(disabled, off);
        } else {
            control->setEnabled(false);
        }

        TestInput::click(window, sample);

        EXPECT_TRUE(control->isChecked());
        EXPECT_EQ(toggles, 1);
    }
}

}

TEST(SoftGlassMaterialTest, NativeCheckboxIlluminatesOnPress)
{
    verifySoftGlassToggle<CheckBox>({34, 40});
}

TEST(SoftGlassMaterialTest, NativeRadioIlluminatesOnPress)
{
    verifySoftGlassToggle<RadioButton>({34, 40});
}

TEST(SoftGlassMaterialTest, NativeSwitchIlluminationFollowsState)
{
    verifySoftGlassToggle<Switch>({70, 40}, false);
}

#include "ui/segmented_control.h"

namespace {

void verifySoftGlassSegments(SegmentedControl::Style style)
{
    struct RestoreTheme {
        Theme original = Theme::current();
        ~RestoreTheme() { Theme::setCurrent(original); }
    } restore;

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        const auto theme =
            softGlassTheme(Theme::light(), palette, true);

        Theme::setCurrent(theme);

        Window window;
        window.setScale(1);
        window.resize({220, 100});
        window.setBackgroundColor(theme.background);

        auto root = std::make_unique<View>();

        auto* control = root->addChild<SegmentedControl>(
            std::vector<std::string>{"", ""}, style);

        control->setGeometry({20, 20, 180, 40});

        int changes = 0;

        control->onCurrentChanged = [&](int) {
            ++changes;
        };

        window.setContentView(std::move(root));
        window.show();
        window.grab();

        const auto brightness = [](Color c) {
            return .2126 * c.r +
                   .7152 * c.g +
                   .0722 * c.b;
        };

        const PointF second{155, 40};

        TestInput::movePointer(window, second);

        const auto hovered = window.grab();

        TestInput::press(window, second);

        const auto pressed = window.grab();

        EXPECT_GT(
            brightness(pressed.pixel(155, 40)),
            brightness(hovered.pixel(155, 40)));

        EXPECT_EQ(control->currentIndex(), 0);
        EXPECT_EQ(changes, 0);

        TestInput::release(window, second);
        TestInput::movePointer(window, {210, 90});

        EXPECT_EQ(control->currentIndex(), 1);
        EXPECT_EQ(changes, 1);

        const auto selected = window.grab();

        EXPECT_GT(
            brightness(selected.pixel(155, 40)),
            brightness(selected.pixel(65, 40)));

        control->setEnabled(false);

        const auto disabled = window.grab();

        EXPECT_LT(
            brightness(disabled.pixel(155, 40)),
            brightness(selected.pixel(155, 40)));

        // Available, unselected segments must remain
        // brighter than their unpowered counterparts.
        EXPECT_GT(
            brightness(selected.pixel(65, 40)),
            brightness(disabled.pixel(65, 40)));

        TestInput::click(window, {65, 40});

        EXPECT_EQ(control->currentIndex(), 1);
        EXPECT_EQ(changes, 1);
    }
}

}

TEST(SoftGlassMaterialTest, SegmentedControlIllumination)
{
    verifySoftGlassSegments(
        SegmentedControl::Style::Segmented);
}

TEST(SoftGlassMaterialTest, TabBarIllumination)
{
    verifySoftGlassSegments(
        SegmentedControl::Style::Tabs);
}

#include "ui/slider.h"
#include "ui/progress_bar.h"
#include "ui/rotary_knob.h"

namespace {

template<typename Control>
void verifyContinuousIllumination(
    RectF geometry, PointF sample)
{
    struct RestoreTheme {
        Theme original = Theme::current();
        ~RestoreTheme() { Theme::setCurrent(original); }
    } restore;

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        const auto theme =
            softGlassTheme(Theme::light(), palette, true);

        Theme::setCurrent(theme);

        Window window;
        window.setScale(1);
        window.resize({240, 140});
        window.setBackgroundColor(theme.background);

        auto root = std::make_unique<View>();
        auto* control = root->addChild<Control>();
        control->setGeometry(geometry);

        window.setContentView(std::move(root));
        window.show();

        const auto brightness = [&]() {
            const auto image = window.grab();

            const auto c = image.pixel(
                int(sample.x), int(sample.y));

            return .2126 * c.r +
                   .7152 * c.g +
                   .0722 * c.b;
        };

        control->setValue(0.);
        const auto zero = brightness();

        control->setValue(.25);
        const auto quarter = brightness();

        control->setValue(.50);
        const auto half = brightness();

        control->setValue(1.);
        const auto full = brightness();

        EXPECT_LT(zero, quarter);
        EXPECT_LT(quarter, half);
        EXPECT_LT(half, full);

        control->setEnabled(false);

        EXPECT_LT(brightness(), full);
    }
}

}

TEST(SoftGlassMaterialTest, SliderProportionalIllumination)
{
    verifyContinuousIllumination<Slider>(
        {20, 20, 160, 40}, {40, 40});
}

TEST(SoftGlassMaterialTest, ProgressProportionalIllumination)
{
    verifyContinuousIllumination<ProgressBar>(
        {20, 20, 160, 16}, {40, 28});
}

TEST(SoftGlassMaterialTest, RotaryProportionalIllumination)
{
    verifyContinuousIllumination<RotaryKnob>(
        {20, 20, 80, 80}, {25, 60});
}

TEST(SoftGlassMaterialTest, DewdropPreservesTextSurface)
{
    class DewdropView : public View
    {
    public:
        explicit DewdropView(Theme theme)
            : m_theme(std::move(theme)) {}

        void setIllumination(double value)
        {
            m_illumination = value;
            requestPaint();
        }

    protected:
        void paint(Painter& painter) override
        {
            paintSoftGlassDewdrop(
                painter, {10, 10, 140, 36},
                18, m_illumination, m_theme);
        }

    private:
        Theme m_theme;
        double m_illumination = 0.;
    };

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        for (bool dark : {false, true}) {
            const auto theme = softGlassTheme(
                Theme::light(), palette, dark);

            Window window;
            window.setScale(1);
            window.resize({160, 60});
            window.setBackgroundColor(theme.background);

            auto view =
                std::make_unique<DewdropView>(theme);

            auto* field = view.get();

            window.setContentView(std::move(view));
            window.show();

            const auto disabled = window.grab();

            field->setIllumination(.32);
            const auto resting = window.grab();

            field->setIllumination(1.);
            const auto active = window.grab();

            // The text-bearing centre must not change.
            for (int x = 35; x < 125; ++x) {
                EXPECT_EQ(
                    disabled.pixel(x, 28),
                    resting.pixel(x, 28));

                EXPECT_EQ(
                    resting.pixel(x, 28),
                    active.pixel(x, 28));
            }

            // Activation must visibly change the rim.
            EXPECT_NE(
                disabled.pixel(80, 10),
                resting.pixel(80, 10));

            EXPECT_NE(
                resting.pixel(80, 10),
                active.pixel(80, 10));
        }
    }
}

#include "ui/scroll_bar.h"

TEST(SoftGlassMaterialTest, DewdropScrollbarIllumination)
{
    struct RestoreTheme {
        Theme original = Theme::current();
        ~RestoreTheme() { Theme::setCurrent(original); }
    } restore;

    for (auto palette : {
        SoftGlassPalette::Boreal,
        SoftGlassPalette::Arctic,
        SoftGlassPalette::Tundra
    }) {
        const auto theme =
            softGlassTheme(Theme::light(), palette, true);

        Theme::setCurrent(theme);

        for (bool vertical : {false, true}) {
            Window window;
            window.setScale(1);
            window.resize({200, 200});
            window.setBackgroundColor(theme.background);

            auto root = std::make_unique<View>();

            auto* bar = root->addChild<ScrollBar>(
                vertical
                    ? ScrollBar::Orientation::Vertical
                    : ScrollBar::Orientation::Horizontal);

            bar->setGeometry(vertical
                ? RectF{20, 20, 14, 140}
                : RectF{20, 20, 140, 14});

            bar->setAlwaysShown(true);
            bar->setPadding(0, 0);
            bar->setRange(50, 100, 0);

            double position = 0;

            bar->onPositionRequested = [&](double value) {
                position = value;
                bar->setRange(50, 100, value);
            };

            window.setContentView(std::move(root));
            window.show();
            window.grab();

            TestInput::movePointer(window, {190, 190});

            const auto brightness = [&](int along) {
                const auto image = window.grab();

                double total = 0;

                for (int cross = 1; cross < 13; ++cross) {
                    const auto c = vertical
                        ? image.pixel(20 + cross, along)
                        : image.pixel(along, 20 + cross);

                    total += .2126 * c.r +
                             .7152 * c.g +
                             .0722 * c.b;
                }

                return total / 12.;
            };

            const double resting = brightness(55);

            // Position must not influence illumination.
            bar->setRange(50, 100, 50);

            EXPECT_NEAR(
                resting, brightness(125), 2.);

            bar->setRange(50, 100, 0);

            const PointF grab = vertical
                ? PointF{27, 55}
                : PointF{55, 27};

            TestInput::movePointer(window, grab);

            const double hovered = brightness(55);

            TestInput::press(window, grab);

            const double dragging = brightness(55);

            EXPECT_GT(hovered, resting);
            EXPECT_GT(dragging, hovered);

            const PointF destination = vertical
                ? PointF{27, 125}
                : PointF{125, 27};

            TestInput::movePointer(window, destination);
            TestInput::release(window, destination);

            EXPECT_NEAR(position, 50., .01);

            bar->setEnabled(false);

            EXPECT_LT(brightness(125), resting);
        }
    }
}

#include "ui/sidebar.h"
#include "ui/keys.h"

TEST(SoftGlassMaterialTest, SidebarSelection)
{
    Sidebar sidebar;

    auto* first = sidebar.addDestination("Documents");
    auto* second = sidebar.addDestination("Projects");
    auto* disabled = sidebar.addDestination("Archive");

    disabled->setEnabled(false);

    int changes = 0;

    sidebar.onCurrentChanged = [&](int) {
        ++changes;
    };

    sidebar.setCurrentIndex(0);

    EXPECT_TRUE(first->isSelected());
    EXPECT_FALSE(second->isSelected());
    EXPECT_EQ(changes, 1);

    sidebar.setCurrentIndex(1);

    EXPECT_FALSE(first->isSelected());
    EXPECT_TRUE(second->isSelected());
    EXPECT_EQ(changes, 2);

    sidebar.setCurrentIndex(2);

    EXPECT_EQ(sidebar.currentIndex(), 1);
    EXPECT_FALSE(disabled->isSelected());

    sidebar.setCurrentIndex(1);
    EXPECT_EQ(changes, 2);

    sidebar.setCurrentIndex(-1);

    EXPECT_FALSE(second->isSelected());
    EXPECT_EQ(changes, 3);
}

TEST(SoftGlassMaterialTest, SidebarNativeInteraction)
{
    Window window;

    auto root = std::make_unique<View>();

    auto* sidebar = root->addChild<Sidebar>();
    sidebar->setGeometry({10, 10, 180, 240});

    auto* first = sidebar->addDestination("Documents");
    auto* second = sidebar->addDestination("Projects");
    auto* third = sidebar->addDestination("Archive");

    third->setEnabled(false);
    sidebar->setCurrentIndex(0);

    window.resize({400, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    TestInput::click(
        window, second->mapToWindow({50, 18}));

    EXPECT_EQ(sidebar->currentIndex(), 1);
    EXPECT_TRUE(second->isSelected());
    EXPECT_FALSE(first->isSelected());

    TestInput::click(
        window, third->mapToWindow({50, 18}));

    EXPECT_EQ(sidebar->currentIndex(), 1);

    TestInput::setKeyboardFocus(window, true);
    first->setFocus(FocusReason::Keyboard);

    TestInput::typeKey(window, key::Return);

    EXPECT_EQ(sidebar->currentIndex(), 0);
    EXPECT_TRUE(first->isSelected());
}

#include "ui/split_view.h"

TEST(SoftGlassMaterialTest, SplitViewResizeAndCollapse)
{
    Window window;

    auto root = std::make_unique<SplitView>();
    auto* split = root.get();

    window.resize({800, 500});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    EXPECT_DOUBLE_EQ(
        split->leadingPane()->geometry().width,
        180.);

    TestInput::press(window, {180, 250});
    TestInput::movePointer(window, {240, 250});
    TestInput::release(window, {240, 250});

    window.grab();

    EXPECT_DOUBLE_EQ(split->leadingWidth(), 240.);
    EXPECT_DOUBLE_EQ(
        split->leadingPane()->geometry().width,
        240.);

    split->setCollapsed(true);
    window.grab();

    EXPECT_TRUE(split->isCollapsed());
    EXPECT_FALSE(split->leadingPane()->isVisible());

    EXPECT_DOUBLE_EQ(
        split->leadingPane()->geometry().width,
        0.);

    EXPECT_DOUBLE_EQ(
        split->contentPane()->geometry().width,
        800.);

    split->setCollapsed(false);
    window.grab();

    EXPECT_DOUBLE_EQ(
        split->leadingPane()->geometry().width,
        240.);

    split->setLeadingWidth(1000.);
    window.grab();

    EXPECT_DOUBLE_EQ(split->leadingWidth(), 400.);

    split->setLeadingWidth(0.);
    window.grab();

    EXPECT_DOUBLE_EQ(split->leadingWidth(), 144.);
}

TEST(SoftGlassMaterialTest, SplitViewPreservesContentSpace)
{
    Window window;

    auto root = std::make_unique<SplitView>();
    auto* split = root.get();

    split->setLeadingWidth(300.);

    window.resize({500, 400});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    EXPECT_DOUBLE_EQ(
        split->contentPane()->geometry().width,
        240.);

    EXPECT_DOUBLE_EQ(split->leadingWidth(), 300.);

    window.resize({800, 400});
    window.grab();

    EXPECT_DOUBLE_EQ(
        split->leadingPane()->geometry().width,
        300.);
}

TEST(SoftGlassMaterialTest, SidebarCompactPreservesSelection)
{
    Sidebar sidebar;

    auto* first =
        sidebar.addDestination("Documents", "folder");

    auto* second =
        sidebar.addDestination("About", "info");

    sidebar.setCurrentIndex(1);

    sidebar.setCompact(true);

    EXPECT_TRUE(sidebar.isCompact());
    EXPECT_FALSE(first->isSelected());
    EXPECT_TRUE(second->isSelected());

    sidebar.setCompact(false);

    EXPECT_FALSE(sidebar.isCompact());
    EXPECT_EQ(sidebar.currentIndex(), 1);
    EXPECT_TRUE(second->isSelected());
}

#include "ui/window_controls.h"


TEST(SoftGlassMaterialTest, SplitViewFixedWindowControls)
{
    Window window;

    auto root = std::make_unique<SplitView>();
    auto* split = root.get();

    auto* controls =
        split->topLeadingControls()
             ->addChild<WindowControls>();

    window.resize({800, 500});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    const auto position =
        controls->mapToWindow({0, 0});

    EXPECT_DOUBLE_EQ(position.x, 12.);
    EXPECT_DOUBLE_EQ(position.y, 12.);

    split->setCollapsed(true);
    window.grab();

    EXPECT_TRUE(controls->isVisible());

    EXPECT_EQ(
        controls->mapToWindow({0, 0}),
        position);

    split->setCollapsed(false);
    window.grab();

    EXPECT_EQ(
        controls->mapToWindow({0, 0}),
        position);
}

TEST(SoftGlassMaterialTest, NestedNavigationSelection)
{
    Sidebar sidebar;

    auto* home = sidebar.addDestination("Home");
    auto* manuscript = sidebar.addGroup("Manuscript");
    auto* chapters = manuscript->addGroup("Chapters");

    auto* chapter = chapters->addDestination(
        "Chapter One");

    int changes = 0;

    sidebar.onCurrentChanged = [&](int) {
        ++changes;
    };

    sidebar.setCurrentIndex(1);

    EXPECT_TRUE(chapter->isSelected());
    EXPECT_FALSE(home->isSelected());

    EXPECT_TRUE(
        manuscript->containsCurrentDestination());

    EXPECT_TRUE(
        chapters->containsCurrentDestination());

    chapters->setExpanded(false);
    manuscript->setExpanded(false);

    EXPECT_TRUE(chapter->isSelected());
    EXPECT_EQ(sidebar.currentIndex(), 1);
    EXPECT_EQ(changes, 1);

    manuscript->setExpanded(true);

    EXPECT_FALSE(chapters->isExpanded());
    EXPECT_TRUE(chapter->isSelected());

    sidebar.setCurrentIndex(0);

    EXPECT_TRUE(home->isSelected());
    EXPECT_FALSE(chapter->isSelected());

    EXPECT_FALSE(
        manuscript->containsCurrentDestination());

    EXPECT_FALSE(
        chapters->containsCurrentDestination());

    manuscript->setExpanded(false);

    sidebar.setCurrentIndex(1);

    EXPECT_TRUE(manuscript->isExpanded());
    EXPECT_TRUE(chapters->isExpanded());
    EXPECT_TRUE(chapter->isSelected());

    EXPECT_EQ(changes, 3);
}

TEST(SoftGlassMaterialTest, NavigationGroupInteraction)
{
    Window window;

    auto root = std::make_unique<Sidebar>();
    auto* sidebar = root.get();

    sidebar->addDestination("Overview");

    auto* group =
        sidebar->addGroup("Manuscript");

    auto* chapter =
        group->addDestination("Chapter One");

    sidebar->setCurrentIndex(0);

    window.resize({240, 500});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    TestInput::click(
        window, chapter->mapToWindow({50, 18}));

    EXPECT_EQ(sidebar->currentIndex(), 1);
    EXPECT_TRUE(chapter->isSelected());

    TestInput::click(
        window,
        group->header()->mapToWindow({50, 18}));

    window.grab();

    EXPECT_FALSE(group->isExpanded());
    EXPECT_TRUE(chapter->isSelected());
    EXPECT_EQ(sidebar->currentIndex(), 1);

    TestInput::setKeyboardFocus(window, true);

    group->header()->setFocus(
        FocusReason::Keyboard);

    TestInput::typeKey(window, key::Right);

    EXPECT_TRUE(group->isExpanded());

    TestInput::typeKey(window, key::Left);

    EXPECT_FALSE(group->isExpanded());
    EXPECT_TRUE(chapter->isSelected());
}

#include "ui/frosted_surface.h"

namespace {

class FrostedTestView : public View
{
public:
    FrostedTestView(
        Theme theme,
        FrostedRole role,
        bool backdrop)
        : m_theme(std::move(theme))
        , m_role(role)
        , m_backdrop(backdrop)
    {}

protected:
    void paint(Painter& painter) override
    {
        paintFrostedSurface(
            painter, localRect(), 12.,
            m_role, .72, m_backdrop, m_theme);
    }

private:
    Theme m_theme;
    FrostedRole m_role;
    bool m_backdrop;
};

Image renderFrosted(
    Theme theme,
    Color background,
    bool backdrop,
    FrostedRole role = FrostedRole::Navigation)
{
    Window window;

    window.resize({160, 100});
    window.setBackgroundColor(background);

    window.setContentView(
        std::make_unique<FrostedTestView>(
            theme, role, backdrop));

    window.show();

    return window.grab();
}

}

TEST(SoftGlassMaterialTest, FrostedSurfaceTransmitsBackdrop)
{
    auto theme = softGlassTheme(
        Theme::dark(),
        SoftGlassPalette::Boreal,
        true);

    const auto light = Color::rgb(0xFFFFFF);
    const auto dark = Color::rgb(0x000000);

    auto a = renderFrosted(theme, light, true);
    auto b = renderFrosted(theme, dark, true);

    EXPECT_GT(
        int(a.pixel(80, 50).r) -
        int(b.pixel(80, 50).r),
        20);

    auto fallbackA =
        renderFrosted(theme, light, false);

    auto fallbackB =
        renderFrosted(theme, dark, false);

    EXPECT_EQ(
        fallbackA.pixel(80, 50),
        fallbackB.pixel(80, 50));

    theme.reduceTransparency = true;

    auto reducedA =
        renderFrosted(theme, light, true);

    auto reducedB =
        renderFrosted(theme, dark, true);

    EXPECT_EQ(
        reducedA.pixel(80, 50),
        reducedB.pixel(80, 50));
}

TEST(SoftGlassMaterialTest, FrostedSurfacePalettePigmentation)
{
    const auto background = Color::rgb(0x808080);

    const auto renderPalette = [&](SoftGlassPalette palette) {
        return renderFrosted(
            softGlassTheme(Theme::dark(), palette, true),
            background,
            true);
    };

    const auto boreal =
        renderPalette(SoftGlassPalette::Boreal);

    const auto arctic =
        renderPalette(SoftGlassPalette::Arctic);

    const auto tundra =
        renderPalette(SoftGlassPalette::Tundra);

    EXPECT_NE(boreal.pixel(80, 50), arctic.pixel(80, 50));
    EXPECT_NE(boreal.pixel(80, 50), tundra.pixel(80, 50));
    EXPECT_NE(arctic.pixel(80, 50), tundra.pixel(80, 50));
}

#include "ui/window_perimeter.h"

namespace {

class PerimeterTestView : public View
{
public:
    PerimeterTestView(bool active, WindowStates states)
        : m_active(active)
        , m_states(states)
    {}

protected:
    void paint(Painter& painter) override
    {
        paintWindowPerimeter(
            painter,
            localRect(),
            14.,
            m_active,
            m_states,
            softGlassTheme(
                Theme::dark(),
                SoftGlassPalette::Boreal,
                true));
    }

private:
    bool m_active;
    WindowStates m_states;
};

Image renderPerimeter(
    bool active,
    WindowStates states = {})
{
    Window window;

    window.resize({160, 100});
    window.setBackgroundColor(Color::rgb(0x202B25));

    window.setContentView(
        std::make_unique<PerimeterTestView>(
            active, states));

    window.show();

    return window.grab();
}

}

TEST(SoftGlassMaterialTest, WindowPerimeterActivation)
{
    const auto active = renderPerimeter(true);
    const auto inactive = renderPerimeter(false);

    EXPECT_EQ(
        active.pixel(80, 50),
        inactive.pixel(80, 50));

    EXPECT_NE(
        active.pixel(80, 2),
        inactive.pixel(80, 2));

    EXPECT_GT(
        active.pixel(80, 2).g,
        inactive.pixel(80, 2).g);
}

TEST(SoftGlassMaterialTest, WindowPerimeterConstrainedStates)
{
    for (const auto states : {
        WindowStates{.maximized = true},
        WindowStates{.fullScreen = true},
        WindowStates{.tiled = true}
    }) {
        const auto image =
            renderPerimeter(true, states);

        EXPECT_EQ(
            image.pixel(80, 2),
            image.pixel(80, 50));

        EXPECT_EQ(
            image.pixel(2, 50),
            image.pixel(80, 50));
    }
}

#include "ui/dialog_window.h"

TEST(SoftGlassMaterialTest, DialogActionMaterials)
{
    struct RestoreTheme {
        Theme original = Theme::current();

        ~RestoreTheme()
        {
            Theme::setCurrent(original);
        }
    } restore;

    Theme::setCurrent(
        softGlassTheme(
            Theme::dark(),
            SoftGlassPalette::Boreal,
            true));

    Window window;

    auto root = std::make_unique<Row>();
    root->setMargins(Margins::all(10));
    root->setSpacing(12);

    auto* secondary =
        root->addChild<DialogButton>("", false);

    auto* primary =
        root->addChild<DialogButton>("", true);

    auto* destructive =
        root->addChild<DialogButton>("", true);

    destructive->setDestructive(true);

    window.resize({300, 80});
    window.setContentView(std::move(root));
    window.show();

    const auto image = window.grab();

    const auto sample = [&](DialogButton* button) {
        const auto point = button->mapToWindow({
            button->geometry().width / 2.,
            button->geometry().height / 2.
        });

        return image.pixel(
            int(point.x), int(point.y));
    };

    EXPECT_NE(sample(primary), sample(secondary));

    const auto red = sample(destructive);

    EXPECT_GT(red.r, red.g);
    EXPECT_GT(red.r, red.b);
}

TEST(SoftGlassMaterialTest, DialogGlassAvailability)
{
    struct Restore {
        Theme original = Theme::current();

        ~Restore()
        {
            Theme::setCurrent(original);
            TestInput::setGlassAvailable(false);
        }
    } restore;

    TestInput::setGlassAvailable(true);

    auto theme = softGlassTheme(
        Theme::dark(),
        SoftGlassPalette::Boreal,
        true);

    Theme::setCurrent(theme);

    Window parent;
    parent.resize({600, 400});
    parent.show();

    {
        ConfirmDialog dialog(
            &parent, "Save changes?",
            "Your document has unsaved changes.");

        dialog.show();
        dialog.window()->grab();

        EXPECT_TRUE(
            TestInput::backgroundGlass(
                *dialog.window()).has_value());
    }

    theme.reduceTransparency = true;
    Theme::setCurrent(theme);

    {
        ConfirmDialog dialog(
            &parent, "Save changes?");

        dialog.show();
        dialog.window()->grab();

        EXPECT_FALSE(
            TestInput::backgroundGlass(
                *dialog.window()).has_value());
    }
}

#include "ui/floating_canvas.h"

TEST(SoftGlassMaterialTest, FloatingCanvasPreservesContent)
{
    Window window;

    auto root = std::make_unique<FloatingCanvas>();
    auto* canvas = root.get();

    auto* panel =
        canvas->addPanel(FloatingAnchor::TopCenter);

    panel->addChild<Label>("Floating toolbar");

    window.resize({400, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    EXPECT_EQ(
        canvas->content()->geometry(),
        canvas->localRect());

    const auto original =
        canvas->content()->geometry();

    panel->setAnchor(FloatingAnchor::BottomRight);

    window.grab();

    EXPECT_EQ(
        canvas->content()->geometry(),
        original);

    EXPECT_EQ(panel->geometry().right(), 388.);
    EXPECT_EQ(panel->geometry().bottom(), 288.);

    panel->setVisible(false);

    window.grab();

    EXPECT_EQ(
        canvas->content()->geometry(),
        original);
}

TEST(SoftGlassMaterialTest, FloatingCanvasPointerRouting)
{
    Window window;

    auto root = std::make_unique<FloatingCanvas>();

    auto* underlying =
        root->content()->addChild<Button>("Content");

    underlying->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    auto* panel =
        root->addPanel(FloatingAnchor::TopCenter);

    auto* floating =
        panel->addChild<Button>("Tool");

    int contentClicks = 0;
    int toolClicks = 0;

    underlying->onClicked = [&] {
        ++contentClicks;
    };

    floating->onClicked = [&] {
        ++toolClicks;
    };

    window.resize({400, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    TestInput::click(window, floating->mapToWindow({
        floating->geometry().width / 2.,
        floating->geometry().height / 2.
    }));

    EXPECT_EQ(toolClicks, 1);
    EXPECT_EQ(contentClicks, 0);

    TestInput::click(window, {200., 180.});

    EXPECT_EQ(contentClicks, 1);
    EXPECT_EQ(toolClicks, 1);
}


namespace {

class FloatingBackdropColor : public View
{
public:
    explicit FloatingBackdropColor(Color color)
        : m_color(color)
    {}

protected:
    void paint(Painter& painter) override
    {
        painter.fillRect(localRect(), m_color);
    }

private:
    Color m_color;
};

}

TEST(SoftGlassMaterialTest, FloatingGlassBackdrop)
{
    struct RestoreTheme {
        Theme original = Theme::current();

        ~RestoreTheme()
        {
            Theme::setCurrent(original);
        }
    } restore;

    auto theme = softGlassTheme(
        Theme::dark(),
        SoftGlassPalette::Boreal,
        true);

    const auto render = [&](Color color) {
        Window window;

        auto root = std::make_unique<FloatingCanvas>();

        auto* background =
            root->content()->addChild<FloatingBackdropColor>(
                color);

        background->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        auto* panel =
            root->addPanel(FloatingAnchor::TopCenter);

        panel->addChild<View>()->setLayoutHints({
            .preferredWidth = 120.,
            .preferredHeight = 32.
        });

        window.resize({400, 300});
        window.setContentView(std::move(root));
        window.show();

        const auto image = window.grab();
        const auto bounds = panel->geometry();

        return image.pixel(
            int(bounds.x + bounds.width / 2.),
            int(bounds.y + bounds.height / 2.));
    };

    Theme::setCurrent(theme);

    const auto light = Color::rgb(0xFFFFFF);
    const auto dark = Color::rgb(0x000000);

    EXPECT_GT(
        int(render(light).r) - int(render(dark).r),
        20);

    theme.reduceTransparency = true;
    Theme::setCurrent(theme);

    EXPECT_EQ(render(light), render(dark));
}


TEST(SoftGlassMaterialTest, FloatingPanelCollapse)
{
    Window window;

    auto root = std::make_unique<FloatingCanvas>();
    auto* canvas = root.get();

    auto* panel = canvas->addCollapsiblePanel(
        FloatingAnchor::TopCenter, "Tools");

    panel->expandedContent()->addChild<View>()
        ->setLayoutHints({
            .preferredWidth = 220.,
            .preferredHeight = 36.
        });

    window.resize({500, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    const auto expanded = panel->geometry();
    const auto content = canvas->content()->geometry();

    panel->setCollapsed(true);
    window.grab();

    ASSERT_TRUE(panel->isCollapsed());
    ASSERT_TRUE(panel->isVisible());

    EXPECT_LT(
        panel->geometry().width,
        expanded.width);

    EXPECT_EQ(panel->geometry().right(), 488.);
    EXPECT_EQ(canvas->content()->geometry(), content);

    EXPECT_EQ(
        panel->anchor(),
        FloatingAnchor::TopCenter);

    // Click the compact button to reopen the panel.
    TestInput::click(window, panel->mapToWindow({
        panel->geometry().width / 2.,
        panel->geometry().height / 2.
    }));

    window.grab();

    EXPECT_FALSE(panel->isCollapsed());
    EXPECT_EQ(panel->geometry(), expanded);
    EXPECT_EQ(canvas->content()->geometry(), content);
}

TEST(SoftGlassMaterialTest, CollapsedPanelCaretAvoidance)
{
    Window window;

    auto root = std::make_unique<FloatingCanvas>();
    auto* canvas = root.get();

    auto* panel = canvas->addCollapsiblePanel(
        FloatingAnchor::TopCenter, "Tools");

    panel->expandedContent()->addChild<Button>(
        "Formatting");

    panel->setCollapsed(true);

    window.resize({500, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    const auto original = panel->geometry();

    canvas->setProtectedRect(original);
    window.grab();

    ASSERT_TRUE(panel->isVisible());

    EXPECT_TRUE(panel->isCollapsed());

    EXPECT_EQ(
        panel->geometry().right(),
        original.right());

    EXPECT_NE(
        panel->geometry().y,
        original.y);

    EXPECT_GE(
        panel->geometry().y,
        original.bottom());

    canvas->setProtectedRect(std::nullopt);
    window.grab();

    EXPECT_EQ(panel->geometry(), original);
}


TEST(SoftGlassMaterialTest, FloatingPanelCollision)
{
    Window window;

    auto root = std::make_unique<FloatingCanvas>();
    auto* canvas = root.get();

    auto* first =
        canvas->addPanel(FloatingAnchor::TopCenter);

    auto* second =
        canvas->addPanel(FloatingAnchor::TopCenter);

    for (auto* panel : {first, second}) {
        panel->addChild<View>()->setLayoutHints({
            .preferredWidth = 140.,
            .preferredHeight = 36.
        });
    }

    window.resize({400, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    ASSERT_TRUE(first->isVisible());
    ASSERT_TRUE(second->isVisible());

    const auto a = first->geometry();
    const auto b = second->geometry();

    EXPECT_TRUE(
        a.right() <= b.x ||
        b.right() <= a.x ||
        a.bottom() <= b.y ||
        b.bottom() <= a.y);

    EXPECT_EQ(
        canvas->content()->geometry(),
        canvas->localRect());
}


TEST(SoftGlassMaterialTest, FloatingPanelProtectedRegion)
{
    Window window;

    auto root = std::make_unique<FloatingCanvas>();
    auto* canvas = root.get();

    auto* panel =
        canvas->addPanel(FloatingAnchor::TopCenter);

    panel->addChild<View>()->setLayoutHints({
        .preferredWidth = 140.,
        .preferredHeight = 36.
    });

    window.resize({400, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    const auto preferred = panel->geometry();

    canvas->setProtectedRect(preferred);
    window.grab();

    ASSERT_TRUE(panel->isVisible());

    const auto moved = panel->geometry();

    EXPECT_NE(preferred, moved);

    EXPECT_TRUE(
        preferred.right() <= moved.x ||
        moved.right() <= preferred.x ||
        preferred.bottom() <= moved.y ||
        moved.bottom() <= preferred.y);

    canvas->setProtectedRect(std::nullopt);
    window.grab();

    EXPECT_EQ(panel->geometry(), preferred);
}


TEST(SoftGlassMaterialTest, FloatingPanelSpaceRecovery)
{
    Window window;

    auto root = std::make_unique<FloatingCanvas>();

    auto* panel =
        root->addPanel(FloatingAnchor::TopCenter);

    panel->addChild<View>()->setLayoutHints({
        .preferredWidth = 200.,
        .preferredHeight = 36.
    });

    window.resize({160, 120});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    EXPECT_FALSE(panel->isVisible());
    EXPECT_TRUE(panel->isSuppressed());
    EXPECT_TRUE(panel->requestedVisible());

    window.resize({400, 300});
    window.grab();

    EXPECT_TRUE(panel->isVisible());
    EXPECT_FALSE(panel->isSuppressed());

    panel->setRequestedVisible(false);

    window.resize({500, 400});
    window.grab();

    EXPECT_FALSE(panel->isVisible());
    EXPECT_FALSE(panel->isSuppressed());
}


TEST(SoftGlassMaterialTest, SidebarSpaceSelectorActivation)
{
    Window window;
    auto root = std::make_unique<View>();

    auto* selector =
        root->addChild<SidebarSpaceSelector>();

    selector->setGeometry({10, 10, 220, 56});

    selector->setSpaces({
        {"novel", "Novel", "folder"},
        {"poetry", "Poetry", "list"},
        {"notes", "Notes", "grid"}
    });

    selector->setCurrentSpace("novel");

    std::string requested;

    selector->onSpaceActivated =
        [&](const std::string& id) {
            requested = id;
        };

    window.resize({400, 200});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    const auto& buttons =
        selector->contentView()->children();

    ASSERT_EQ(buttons.size(), 3u);

    auto* first =
        dynamic_cast<NavigationItem*>(buttons[0].get());

    auto* second =
        dynamic_cast<NavigationItem*>(buttons[1].get());

    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);

    EXPECT_TRUE(first->isSelected());
    EXPECT_FALSE(second->isSelected());

    TestInput::click(
        window, second->mapToWindow({18, 18}));

    EXPECT_EQ(requested, "poetry");

    // Activation is a request, not a confirmed switch.
    EXPECT_EQ(selector->currentSpace(), "novel");
    EXPECT_TRUE(first->isSelected());

    selector->setCurrentSpace(requested);

    EXPECT_FALSE(first->isSelected());
    EXPECT_TRUE(second->isSelected());

    TestInput::setKeyboardFocus(window, true);
    first->setFocus(FocusReason::Keyboard);
    TestInput::typeKey(window, key::Return);

    EXPECT_EQ(requested, "novel");
    EXPECT_EQ(selector->currentSpace(), "poetry");

    selector->setCurrentSpace(requested);

    EXPECT_TRUE(first->isSelected());
    EXPECT_FALSE(second->isSelected());
}

TEST(SoftGlassMaterialTest, SidebarSpaceSelectorUpdates)
{
    SidebarSpaceSelector selector;

    selector.setSpaces({
        {"one", "One", "folder"},
        {"two", "Two", "list"}
    });

    selector.setCurrentSpace("two");
    selector.setCurrentSpace("unknown");

    EXPECT_EQ(selector.currentSpace(), "two");

    selector.setSpaces({
        {"two", "Two", "list"},
        {"three", "Three", "grid"}
    });

    EXPECT_EQ(selector.currentSpace(), "two");

    selector.setSpaces({
        {"three", "Three", "grid"}
    });

    EXPECT_TRUE(selector.currentSpace().empty());

    selector.setCurrentSpace("three");
    EXPECT_EQ(selector.currentSpace(), "three");

    selector.setSpaces({});
    EXPECT_TRUE(selector.currentSpace().empty());
}


TEST(SoftGlassMaterialTest, ApplicationPaletteOverride)
{
    const auto original = Theme::baseTheme();
    const auto originalOverride =
        Theme::applicationPaletteOverride();

    Theme::setApplicationPaletteOverride(std::nullopt);

    auto base = softGlassTheme(
        Theme::light(),
        SoftGlassPalette::Boreal,
        false);

    base.reduceMotion = true;
    base.reduceTransparency = true;

    Theme::setCurrent(base);

    Theme::setApplicationPaletteOverride(
        SoftGlassPalette::Arctic);

    EXPECT_EQ(Theme::current().palette,
              SoftGlassPalette::Arctic);

    EXPECT_EQ(Theme::baseTheme().palette,
              SoftGlassPalette::Boreal);

    EXPECT_TRUE(Theme::current().reduceMotion);
    EXPECT_TRUE(Theme::current().reduceTransparency);
    EXPECT_FALSE(Theme::current().darkMode);

    // Underlying appearance changes must preserve
    // the active application palette.
    base = softGlassTheme(
        base, SoftGlassPalette::Tundra, true);

    Theme::setCurrent(base);

    EXPECT_EQ(Theme::current().palette,
              SoftGlassPalette::Arctic);

    EXPECT_TRUE(Theme::current().darkMode);

    // Removing the override restores the latest base.
    Theme::setApplicationPaletteOverride(std::nullopt);

    EXPECT_EQ(Theme::current().palette,
              SoftGlassPalette::Tundra);

    EXPECT_EQ(Theme::current().background,
              base.background);

    EXPECT_TRUE(Theme::current().darkMode);

    Theme::setCurrent(original);
    Theme::setApplicationPaletteOverride(
        originalOverride);
}
