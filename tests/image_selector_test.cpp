// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include "ui/image_selector.h"
#include "ui/label.h"

using namespace nord::ui;

TEST(ImageSelectorTest, SelectionIsControlledByTheModel)
{
    ImageSelector selector(
        std::make_unique<Label>("Preview"),
        "Example", SizeF{120, 80});

    int activations = 0;
    selector.onClicked = [&] { ++activations; };

    EXPECT_FALSE(selector.isChecked());

    selector.setChecked(true);
    EXPECT_TRUE(selector.isChecked());

    selector.setChecked(false);
    EXPECT_FALSE(selector.isChecked());

    EXPECT_EQ(activations, 0);
}

TEST(ImageSelectorTest, AcceptsCustomPreviewContent)
{
    auto preview = std::make_unique<Label>("Preview");
    auto* original = preview.get();

    ImageSelector selector(
        std::move(preview), "Example",
        SizeF{120, 80});

    EXPECT_EQ(selector.preview(), original);
    EXPECT_GE(selector.sizeHint().width, 120);
    EXPECT_GT(selector.sizeHint().height, 80);
    EXPECT_TRUE(selector.acceptsPointer());
    EXPECT_TRUE(selector.acceptsFocus());
}


#include "ui/window.h"
#include "ui/test_input.h"

TEST(ImageSelectorTest, AcceptedSelectionRetainsPressedGeometry)
{
    Window window;

    auto content = std::make_unique<ImageSelector>(
        std::string{}, "Example", SizeF{120, 80});

    auto* selector = content.get();

    selector->onClicked = [selector] {
        selector->setChecked(true);
    };

    window.resize({180, 120});
    window.setContentView(std::move(content));
    window.show();
    window.grab();

    const PointF point = selector->mapToWindow({
        selector->geometry().width / 2, 20
    });

    TestInput::press(window, point);
    window.grab();

    const RectF pressed = selector->preview()->geometry();

    TestInput::release(window, point);
    window.grab();

    EXPECT_TRUE(selector->isChecked());

    const RectF selected = selector->preview()->geometry();

    EXPECT_DOUBLE_EQ(pressed.x, selected.x);
    EXPECT_DOUBLE_EQ(pressed.y, selected.y);
    EXPECT_DOUBLE_EQ(pressed.width, selected.width);
    EXPECT_DOUBLE_EQ(pressed.height, selected.height);
}
