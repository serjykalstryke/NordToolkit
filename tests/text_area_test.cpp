// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <chrono>

#include <gtest/gtest.h>

#include "base/event_loop.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/keys.h"
#include "ui/layout.h"
#include "ui/button.h"
#include "ui/scroll_view.h"
#include "ui/test_input.h"
#include "ui/text_area.h"
#include "ui/window.h"

using namespace nord::ui;

namespace {

struct Hosted
{
    Window window;
    TextArea* area = nullptr;

    explicit Hosted(double scale = 1.5, double width = 200)
    {
        auto root = std::make_unique<Column>();
        area = root->addChild<TextArea>();
        area->setLayoutHints({.preferredWidth = width});
        window.setContentView(std::move(root));
        window.resize({300, 300});
        window.setScale(scale);
        window.show();
        window.grab();
        TestInput::setKeyboardFocus(window, true);
        area->setFocus();
    }
};

// An area as tall as its text, in a scroll view of 100 by 100.
struct Scrolled
{
    Window window;
    ScrollView* scroll = nullptr;
    TextArea* area = nullptr;

    explicit Scrolled(bool readOnly)
    {
        auto root = std::make_unique<Column>();
        scroll = root->addChild<ScrollView>();
        scroll->setLayoutHints({.preferredWidth = 100, .preferredHeight = 100});
        scroll->setScrollDirections(true, true);
        area = scroll->setContent<TextArea>();
        area->setReadOnly(readOnly);
        area->setWrapMode(TextArea::WrapMode::NoWrap);
        std::string text;
        for (int i = 0; i < 40; ++i)
            text += "Line " + std::to_string(i) + " with enough words to run past the right edge\n";
        area->setText(text);
        area->setCursorPosition(0);
        window.setContentView(std::move(root));
        window.resize({300, 300});
        window.setScale(1.5);
        window.show();
        window.grab();
        TestInput::setKeyboardFocus(window, true);
        area->setFocus();
    }
};

} // namespace

TEST(TextAreaTest, TypesLinesAndGrows)
{
    Hosted hosted;
    const double oneLine = hosted.area->geometry().height;
    TestInput::typeText(hosted.window, "First line");
    TestInput::typeKey(hosted.window, key::Return);
    TestInput::typeText(hosted.window, "Second");
    EXPECT_EQ(hosted.area->text(), "First line\nSecond");
    hosted.window.grab();
    EXPECT_GT(hosted.area->geometry().height, oneLine);
    // The padding of 6 around two lines.
    EXPECT_DOUBLE_EQ(hosted.area->geometry().height, 2 * (oneLine - 12) + 12);
}

TEST(TextAreaTest, UpAndDownKeepTheColumn)
{
    Hosted hosted;
    hosted.area->setText("abcdef\nabcdef\nab");
    hosted.window.grab();
    hosted.area->setCursorPosition(4);
    TestInput::typeKey(hosted.window, key::Down);
    EXPECT_EQ(hosted.area->cursorPosition(), 11u);
    TestInput::typeKey(hosted.window, key::Down);
    // The last line is shorter; the caret goes to its end and comes back.
    EXPECT_EQ(hosted.area->cursorPosition(), 16u);
    TestInput::typeKey(hosted.window, key::Up);
    EXPECT_EQ(hosted.area->cursorPosition(), 11u);
    TestInput::typeKey(hosted.window, key::Up, ShiftModifier);
    EXPECT_EQ(hosted.area->selectedText(), "ef\nabcd");
}

TEST(TextAreaTest, WrapsAnywhereWhenAsked)
{
    Hosted hosted(1.5, 120);
    const std::string command = "/usr/lib/x86_64-linux-gnu/libexec/some-long-helper --option=value";
    hosted.area->setText(command);
    hosted.window.grab();
    const double words = hosted.area->geometry().height;
    hosted.area->setWrapMode(TextArea::WrapMode::WrapAnywhere);
    hosted.window.grab();
    const double anywhere = hosted.area->geometry().height;
    hosted.area->setWrapMode(TextArea::WrapMode::NoWrap);
    hosted.window.grab();
    const double single = hosted.area->geometry().height;
    EXPECT_LT(single, words);
    EXPECT_LE(anywhere, words);
    EXPECT_EQ(hosted.area->text(), command);
}

TEST(TextAreaTest, ReadOnlyTextSelectsButDoesNotChange)
{
    Hosted hosted;
    hosted.area->setText("Read only");
    hosted.area->setReadOnly(true);
    hosted.window.grab();
    TestInput::typeText(hosted.window, "x");
    TestInput::typeKey(hosted.window, key::BackSpace);
    EXPECT_EQ(hosted.area->text(), "Read only");
    TestInput::typeKey(hosted.window, key::letter('a'), ControlModifier);
    EXPECT_EQ(hosted.area->selectedText(), "Read only");
    // A double click selects a word.
    const RectF box = hosted.area->geometry();
    TestInput::click(hosted.window, {box.x + 10, box.y + 10});
    TestInput::click(hosted.window, {box.x + 10, box.y + 10});
    EXPECT_EQ(hosted.area->selectedText(), "Read");
}

TEST(TextAreaTest, InputMethodsComposeInPlace)
{
    Hosted hosted;
    TestInput::typeText(hosted.window, "ab");
    TestInput::inputMethod(hosted.window, {.preedit = "xy", .preeditCursorBegin = 2});
    EXPECT_EQ(hosted.area->preedit(), "xy");
    EXPECT_EQ(hosted.area->text(), "ab");
    hosted.window.grab();
    TestInput::inputMethod(hosted.window, {.commit = "XY"});
    EXPECT_EQ(hosted.area->text(), "abXY");
    EXPECT_TRUE(hosted.area->preedit().empty());
}

// Keys that delete nothing and composing alone change no text, and say so.
TEST(TextAreaTest, ReportsOnlyEditsThatChangeTheText)
{
    Hosted hosted;
    int changes = 0;
    hosted.area->onTextChanged = [&changes] { ++changes; };
    TestInput::typeKey(hosted.window, key::BackSpace);
    TestInput::typeKey(hosted.window, key::Delete);
    TestInput::inputMethod(hosted.window, {.preedit = "xy", .preeditCursorBegin = 2});
    EXPECT_EQ(changes, 0);
    TestInput::inputMethod(hosted.window, {.commit = "XY"});
    EXPECT_EQ(hosted.area->text(), "XY");
    EXPECT_EQ(changes, 1);
}

TEST(TextAreaTest, MiddleClickPastesThePrimarySelectionWhereItLands)
{
    Hosted hosted(1.0);
    hosted.area->setText("one two");
    hosted.window.grab();
    // Select "one" by double click: it becomes the primary selection.
    TestInput::click(hosted.window, {8, 10});
    TestInput::click(hosted.window, {8, 10});
    std::string selected;
    Clipboard::requestText([&](std::string text) { selected = std::move(text); }, ClipboardMode::Selection);
    EXPECT_EQ(selected, "one");
    // A middle click at the start inserts it there.
    TestInput::click(hosted.window, {1, 10}, MouseButton::Middle);
    EXPECT_EQ(hosted.area->text(), "oneone two");
}

TEST(TextAreaTest, CentresTextForAnInlineEditor)
{
    Window window;
    auto view = std::make_unique<TextArea>("name.txt");
    TextArea* area = view.get();
    area->setFrameVisible(false);
    area->setPadding(Margins::all(4));
    area->setWrapMode(TextArea::WrapMode::Wrap);
    area->setHorizontalAlignment(TextArea::HorizontalAlignment::Center);
    area->setVerticallyCentered(true);
    area->setFont({}, 13, 600);
    area->setTextColor(Color::rgb(0x000000));
    area->setSelectionColors(Color::rgb(0x2050E0), Color::rgb(0xFFFFFF));
    area->setPersistentSelection(true);
    window.resize({200, 60});
    window.setBackgroundColor(Color::rgb(0xFFFFFF));
    window.setContentView(std::move(view));
    window.show();
    area->selectAll();
    const Image image = window.grab();
    // The selection's blue, centred both ways, though the area has no focus.
    int left = image.width();
    int right = -1;
    int top = image.height();
    int bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const Color c = image.pixel(x, y);
            if (c.b > 180 && c.r < 80) {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    ASSERT_GE(right, 0);
    EXPECT_NEAR((left + right) / 2.0, 100, 2);
    EXPECT_NEAR((top + bottom) / 2.0, 30, 2);
    // Grows with the text: the height for a width includes the padding.
    EXPECT_GT(area->heightForWidth(40), area->heightForWidth(200));
}

TEST(TextAreaTest, SelectingPastAnEdgeKeepsScrolling)
{
    Scrolled scrolled(true);
    const RectF box = scrolled.scroll->geometry();
    TestInput::press(scrolled.window, {box.x + 10, box.y + 10});
    TestInput::movePointer(scrolled.window, {box.right() + 40, box.y + 10});
    const double first = scrolled.scroll->scrollPosition().x;
    nord::base::EventLoop& loop = Application::instance()->loop();
    loop.startTimer(std::chrono::milliseconds(200), false, [&loop] { loop.quit(); });
    loop.run();
    // The pointer stood still; the view went on towards it.
    EXPECT_GT(scrolled.scroll->scrollPosition().x, first);
    EXPECT_EQ(scrolled.scroll->scrollPosition().y, 0);
    EXPECT_GT(scrolled.area->selectedText().size(), 20u);
    TestInput::release(scrolled.window, {box.right() + 40, box.y + 10});
    const double stopped = scrolled.scroll->scrollPosition().x;
    loop.startTimer(std::chrono::milliseconds(100), false, [&loop] { loop.quit(); });
    loop.run();
    EXPECT_EQ(scrolled.scroll->scrollPosition().x, stopped);
}

TEST(TextAreaTest, ConfigurableLineHeight)
{
    Hosted hosted;

    hosted.area->setText(
        "First line\nSecond line\nThird line");

    hosted.window.grab();

    const double original =
        hosted.area->heightForWidth(200);

    hosted.area->setLineHeightMultiplier(1.35);

    hosted.window.grab();

    const double expanded =
        hosted.area->heightForWidth(200);

    EXPECT_GT(expanded, original);

    EXPECT_NEAR(
        expanded - 12.,
        (original - 12.) * 1.35,
        1.);

    hosted.area->setLineHeightMultiplier(1.);

    hosted.window.grab();

    EXPECT_DOUBLE_EQ(
        hosted.area->heightForWidth(200),
        original);
}

TEST(TextAreaTest, ExpandedLinesPreserveNavigation)
{
    Hosted hosted;

    hosted.area->setText(
        "abcdef\nabcdef\nabcdef");

    hosted.area->setLineHeightMultiplier(1.35);
    hosted.area->setCaretWidth(2.);

    hosted.window.grab();

    hosted.area->setCursorPosition(2);

    const auto first =
        hosted.area->caretRectangle();

    TestInput::typeKey(
        hosted.window, key::Down);

    const auto second =
        hosted.area->caretRectangle();

    EXPECT_EQ(hosted.area->cursorPosition(), 9u);
    EXPECT_GT(second.y, first.y);
    EXPECT_NEAR(second.x, first.x, 0.001);
    EXPECT_DOUBLE_EQ(second.width, 2.);

    TestInput::typeKey(
        hosted.window, key::Up);

    EXPECT_EQ(hosted.area->cursorPosition(), 2u);

    EXPECT_EQ(
        hosted.area->text(),
        "abcdef\nabcdef\nabcdef");
}

TEST(TextAreaTest, HighlighterPreservesSelection)
{
    Hosted hosted;

    hosted.area->setText("A handwritten manuscript");

    hosted.area->setSelectionCornerRadius(3.);

    hosted.area->setSelectionColors(
        Color::rgb(0xD8BD63).withAlpha(.45),
        Color::rgb(0x242424));

    hosted.area->select(2, 13);

    hosted.window.grab();

    EXPECT_EQ(
        hosted.area->selectedText(),
        "handwritten");
}


TEST(TextAreaTest, ParagraphSpacingRespectsExplicitBreaks)
{
    Hosted hosted;

    hosted.area->setFont(
        "Liberation Serif", 20., 400);

    hosted.area->setText(
        "First\nSecond\nThird");

    const double original =
        hosted.area->heightForWidth(200.);

    hosted.area->setParagraphSpacing(.5);

    EXPECT_NEAR(
        hosted.area->heightForWidth(200.) - original,
        20., .1);

    hosted.area->setText(
        "One long sentence with enough words "
        "to wrap across several lines.");

    const double spaced =
        hosted.area->heightForWidth(100.);

    hosted.area->setParagraphSpacing(0.);

    EXPECT_NEAR(
        hosted.area->heightForWidth(100.),
        spaced, .1);
}


#include "ui/label.h"

TEST(TextAreaTest, ReadingAndWritingShareTypography)
{
    Hosted hosted;

    const std::string text =
        "A winter morning\nA quiet afternoon";

    hosted.area->setPadding({});
    hosted.area->setText(text);
    hosted.area->setFont("Liberation Serif", 20., 400);
    hosted.area->setLineHeightMultiplier(1.35);
    hosted.area->setParagraphSpacing(.5);

    auto root = std::make_unique<Column>();
    auto* reader = root->addChild<Label>(text);

    reader->setFontFamily("Liberation Serif");
    reader->setFontSize(20.);
    reader->setWrap(true);
    reader->setLineHeightMultiplier(1.35);
    reader->setParagraphSpacing(.5);

    Window window;
    window.setScale(1.5);
    window.resize({300, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    EXPECT_NEAR(
        reader->heightForWidth(250.),
        hosted.area->heightForWidth(250.),
        1.);
}


TEST(TextAreaTest, InlineBoldUsesBoldMetrics)
{
    Hosted hosted;

    hosted.area->setFont("Lora", 22., 400);
    hosted.area->setText("A winter morning");

    hosted.area->setStyleProvider(
        [](std::string_view text) {
            return std::vector<TextArea::StyleSpan>{
                {0, text.size(), 700, false}
            };
        });

    const double inlineWidth =
        hosted.area->sizeHint().width;

    hosted.area->setStyleProvider({});
    hosted.area->setFont("Lora", 22., 700);

    EXPECT_NEAR(
        hosted.area->sizeHint().width,
        inlineWidth, .1);
}

TEST(TextAreaTest, InlineFormattingPreservesSource)
{
    Hosted hosted;

    hosted.area->setText("**Hello** world");

    hosted.area->setStyleProvider(
        [](std::string_view) {
            return std::vector<TextArea::StyleSpan>{
                {2, 7, 700, false}
            };
        });

    hosted.window.grab();

    hosted.area->select(2, 7);

    EXPECT_EQ(hosted.area->selectedText(), "Hello");
    EXPECT_EQ(hosted.area->text(), "**Hello** world");

    hosted.area->undo();
}



TEST(TextAreaTest, ConcealedMarkersPreserveSource)
{
    Hosted hosted;

    const std::string source =
        "**A beautiful winter morning**\nShort";

    hosted.area->setFont("Lora", 22., 400);
    hosted.area->setText(source);

    hosted.area->setStyleProvider(
        [](std::string_view text) {
            const size_t close = text.find("**", 2);

            return std::vector<TextArea::StyleSpan>{
                {0, 2, 0, false, true},
                {2, close, 700, false, false},
                {close, close + 2, 0, false, true}
            };
        });

    hosted.area->setCursorPosition(source.size());

    const double concealed =
        hosted.area->sizeHint().width;

    hosted.area->setCursorPosition(5);

    const double revealed =
        hosted.area->sizeHint().width;

    EXPECT_GT(revealed, concealed);
    EXPECT_EQ(hosted.area->text(), source);

    hosted.area->select(2, 13);

    EXPECT_EQ(hosted.area->selectedText(), "A beautiful");

    hosted.area->selectAll();

    EXPECT_EQ(hosted.area->selectedText(), source);

    hosted.area->setCursorPosition(source.size());

    EXPECT_NEAR(
        hosted.area->sizeHint().width,
        concealed, .1);

    EXPECT_EQ(hosted.area->text(), source);
}


TEST(TextAreaTest, LargerRunsExpandLineMetrics)
{
    Hosted hosted;

    hosted.area->setFont("Lora", 22., 400);
    hosted.area->setText("Chapter One\nBody text");

    const double original =
        hosted.area->heightForWidth(250.);

    hosted.area->setStyleProvider(
        [](std::string_view) {
            return std::vector<TextArea::StyleSpan>{
                {0, 11, 700, false, false, 1.45}
            };
        });

    EXPECT_GT(
        hosted.area->heightForWidth(250.),
        original);

    hosted.window.grab();

    hosted.area->select(0, 11);

    EXPECT_EQ(
        hosted.area->selectedText(),
        "Chapter One");

    EXPECT_EQ(
        hosted.area->text(),
        "Chapter One\nBody text");

    hosted.area->setStyleProvider({});

    EXPECT_NEAR(
        hosted.area->heightForWidth(250.),
        original, .1);
}

TEST(TextAreaTest, RenderedHeadingsExpandLineMetrics)
{
    Hosted hosted;

    auto root = std::make_unique<Column>();
    auto* label = root->addChild<Label>();

    label->setFontFamily("Lora");
    label->setFontSize(22.);
    label->setWrap(true);
    label->setText("Chapter One\nBody text");

    Window window;
    window.resize({300, 300});
    window.setContentView(std::move(root));
    window.show();
    window.grab();

    const double original =
        label->heightForWidth(250.);

    Label::Span heading{};
    heading.text = "Chapter One";
    heading.weight = 700;
    heading.fontScale = 1.45;

    Label::Span body{};
    body.text = "\nBody text";

    label->setSpans({heading, body});

    EXPECT_GT(
        label->heightForWidth(250.),
        original);
}


TEST(TextAreaTest, ReadOnlyProjectionSkipsMarkers)
{
    Hosted hosted;

    hosted.area->setText("**abc**\nxy");

    hosted.area->setStyleProvider(
        [](std::string_view) {
            return std::vector<TextArea::StyleSpan>{
                {0, 2, 0, false, true},
                {2, 5, 700, false, false},
                {5, 7, 0, false, true}
            };
        });

    hosted.area->setReadOnly(true);

    hosted.area->setProjectionMode(
        TextArea::ProjectionMode::ConcealAllReadOnly);

    hosted.area->setCursorPosition(0);

    hosted.window.grab();

    // Two concealed asterisks and the first
    // visible character in one navigation step.
    TestInput::typeKey(hosted.window, key::Right);
    EXPECT_EQ(hosted.area->cursorPosition(), 3u);

    TestInput::typeKey(hosted.window, key::Right);
    EXPECT_EQ(hosted.area->cursorPosition(), 4u);

    TestInput::typeKey(hosted.window, key::Right);
    EXPECT_EQ(hosted.area->cursorPosition(), 5u);

    // Skip the closing markers and cross the newline.
    TestInput::typeKey(hosted.window, key::Right);
    EXPECT_EQ(hosted.area->cursorPosition(), 8u);

    TestInput::typeKey(hosted.window, key::Left);
    EXPECT_EQ(hosted.area->cursorPosition(), 7u);

    TestInput::typeKey(hosted.window, key::Left);
    EXPECT_EQ(hosted.area->cursorPosition(), 4u);

    EXPECT_EQ(hosted.area->text(), "**abc**\nxy");

    hosted.area->selectAll();

    EXPECT_EQ(
        hosted.area->selectedText(),
        "**abc**\nxy");
}

TEST(TextAreaTest, SourceReplacementIsUndoable)
{
    Hosted hosted;

    hosted.area->setText("A quiet morning");

    hosted.area->replaceSourceRange(
        2, 7, "**quiet**");

    EXPECT_EQ(
        hosted.area->text(),
        "A **quiet** morning");

    hosted.area->undo();

    EXPECT_EQ(
        hosted.area->text(),
        "A quiet morning");

    hosted.area->redo();

    EXPECT_EQ(
        hosted.area->text(),
        "A **quiet** morning");

    hosted.area->setReadOnly(true);

    hosted.area->replaceSourceRange(
        0, 1, "The");

    EXPECT_EQ(
        hosted.area->text(),
        "A **quiet** morning");
}

TEST(TextAreaTest, ConcealAllPreservesEditableFallback)
{
    Hosted hosted;
    hosted.area->setFrameVisible(false);
    hosted.area->setPadding({});

    hosted.area->setFont("Lora", 22., 400);
    hosted.area->setText("**abc**");

    hosted.area->setStyleProvider(
        [](std::string_view) {
            return std::vector<TextArea::StyleSpan>{
                {0, 2, 0, false, true},
                {2, 5, 700, false, false},
                {5, 7, 0, false, true}
            };
        });

    hosted.area->setProjectionMode(
        TextArea::ProjectionMode::ConcealAllReadOnly);

    hosted.area->setCursorPosition(3);
    hosted.area->setReadOnly(true);

    const double concealed =
        hosted.area->sizeHint().width;

    hosted.area->setReadOnly(false);

    const double editable =
        hosted.area->sizeHint().width;

    EXPECT_GT(editable, concealed);

    EXPECT_EQ(hosted.area->text(), "**abc**");
}


TEST(TextAreaTest, ToolbarPreservesSelection)
{
    Window window;

    auto root = std::make_unique<Column>();

    auto* area = root->addChild<TextArea>();

    area->setPersistentSelection(true);
    area->setText("A quiet morning");

    auto* button =
        root->addChild<Button>("Format");

    bool clicked = false;

    button->onClicked = [&] {
        clicked = true;

        EXPECT_TRUE(area->hasSelection());

        EXPECT_EQ(
            area->selectedText(), "quiet");

        const auto [start, end] =
            area->selectionRange();

        area->replaceSourceRange(
            start, end, "**quiet**");

        area->setFocus();
    };

    window.setContentView(std::move(root));
    window.resize({300, 300});
    window.show();
    window.grab();

    TestInput::setKeyboardFocus(window, true);

    area->setFocus();
    area->select(2, 7);

    const auto point =
        button->mapToWindow({10., 10.});

    TestInput::click(window, point);

    EXPECT_TRUE(clicked);

    EXPECT_EQ(
        area->text(), "A **quiet** morning");

    EXPECT_TRUE(area->hasFocus());
}

TEST(TextAreaTest, PersistentSelectionSurvivesFocusChange)
{
    Window window;

    auto root = std::make_unique<Column>();

    auto* area = root->addChild<TextArea>();
    auto* button = root->addChild<Button>("Format");

    area->setText("A quiet morning");
    area->setPersistentSelection(true);

    window.setContentView(std::move(root));
    window.resize({300, 300});
    window.show();
    window.grab();

    area->setFocus();
    area->select(2, 7);

    button->setFocus(FocusReason::Keyboard);

    EXPECT_TRUE(area->hasSelection());
    EXPECT_EQ(area->selectedText(), "quiet");

    area->setFocus();

    EXPECT_TRUE(area->hasSelection());

    // Ordinary text areas retain their
    // previous non-persistent behavior.

    area->setPersistentSelection(false);

    button->setFocus();

    EXPECT_FALSE(area->hasSelection());
}


TEST(TextAreaTest, BaselineShiftPreservesText)
{
    Hosted hosted;

    hosted.area->setFont("Lora", 22., 400);
    hosted.area->setText("H2O");
    hosted.area->setReadOnly(true);
    hosted.area->setFrameVisible(false);

    const auto apply = [&](double shift) {
        hosted.area->setStyleProvider(
            [shift](std::string_view) {
                TextArea::StyleSpan span{};
                span.start = 1;
                span.end = 2;
                span.fontScale = .7;
                span.baselineShift = shift;

                return std::vector<
                    TextArea::StyleSpan>{span};
            });
    };

    apply(0.);

    const auto normalSize =
        hosted.area->sizeHint();

    const Image normal =
        hosted.window.grab();

    apply(-.45);

    const Image raised =
        hosted.window.grab();

    EXPECT_DOUBLE_EQ(
        hosted.area->sizeHint().width,
        normalSize.width);

    apply(.30);

    const Image lowered =
        hosted.window.grab();

    ASSERT_EQ(raised.width(), lowered.width());
    ASSERT_EQ(raised.height(), lowered.height());

    EXPECT_FALSE(std::equal(
        raised.bits(),
        raised.bits() +
            size_t(raised.width()) * raised.height(),
        lowered.bits()));

    EXPECT_FALSE(std::equal(
        normal.bits(),
        normal.bits() +
            size_t(normal.width()) * normal.height(),
        raised.bits()));

    EXPECT_EQ(hosted.area->text(), "H2O");

    hosted.area->select(1, 2);

    EXPECT_EQ(
        hosted.area->selectedText(), "2");
}

TEST(TextAreaTest, RaisedGlyphsExpandLineMetrics)
{
    Hosted hosted;

    hosted.area->setFont("Lora", 22., 400);
    hosted.area->setText("H2O\nNext line");

    const double normal =
        hosted.area->heightForWidth(200.);

    hosted.area->setStyleProvider(
        [](std::string_view) {
            TextArea::StyleSpan span{};
            span.start = 1;
            span.end = 2;
            span.baselineShift = -1.;

            return std::vector<
                TextArea::StyleSpan>{span};
        });

    EXPECT_GT(
        hosted.area->heightForWidth(200.),
        normal);

    EXPECT_EQ(
        hosted.area->text(),
        "H2O\nNext line");
}
