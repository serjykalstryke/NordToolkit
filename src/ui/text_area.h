// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

#include "ui/view.h"

namespace nord::ui {

// A multi-line text area, laid out as Label lays out wrapped text;
// positions are UTF-8 byte offsets. Taller text than the area
// scrolls inside it. Read-only, the text can still be selected and copied.
class TextArea : public View
{
public:
    enum class WrapMode {
        NoWrap,
        // At word boundaries, as Text.WordWrap.
        WordWrap,
        // At any character, as Text.WrapAnywhere, for commands and paths.
        WrapAnywhere,
        // At word boundaries, inside a word that does not fit, as Text.Wrap.
        Wrap,
    };

    // Styles address UTF-8 byte ranges in the source.
    // Ranges must be sorted and non-overlapping.
    struct StyleSpan {
        size_t start = 0;
        size_t end = 0;
        int weight = 0;
        bool italic = false;

        // Omit this range from the visual projection
        // outside the active editing paragraphs.
        bool conceal = false;

        // Relative to the document's base font size.
        double fontScale = 1.;
        bool underline = false;
        bool strikethrough = false;

        // In em units of this run's actual font.
        // Negative raises; positive lowers.
        double baselineShift = 0.;
    };

    using StyleProvider = std::function<
        std::vector<StyleSpan>(std::string_view)>;

    void setStyleProvider(StyleProvider provider);

    enum class ProjectionMode {
        RevealActiveParagraph,
        ConcealAllReadOnly,
        ConcealAllEditable
    };

    void setProjectionMode(ProjectionMode mode);

    struct EditPlan {
        std::string source;
        size_t cursor = 0;
    };

    using EditHandler = std::function<
        std::optional<EditPlan>(
            std::string_view source,
            size_t start,
            size_t end,
            std::string_view replacement)>;

    void setEditHandler(EditHandler handler);

    std::function<void()> onEditRejected;

    // Source positions are UTF-8 byte offsets.
    std::pair<size_t, size_t> selectionRange() const;

    // Replace a source range as one undoable operation.
    void replaceSourceRange(
        size_t start, size_t end,
        std::string_view replacement);

    explicit TextArea(std::string text = {});
    ~TextArea() override;

    const std::string& text() const;
    // Moves the cursor to the end and clears the undo history.
    void setText(std::string text);
    void setPlaceholder(std::string placeholder);
    void setReadOnly(bool readOnly);
    bool isReadOnly() const;
    // WordWrap unless set.
    void setWrapMode(WrapMode mode);
    // Around the text; 6 on every side unless set.
    void setPadding(const Margins& padding);
    // The line under the text; off for an area inside a card.
    void setFrameVisible(bool visible);
    // Logical pixels; 0 follows the theme.
    void setFontSize(double size);
    // A family (empty for the theme's), a pixel size (0 for the theme's) and
    // a weight, as a label's font for an editor over it.
    void setFont(const std::string& family, double pixelSize, int weight);

    enum class HorizontalAlignment {
        Left,
        Center,
        Right,
    };
    // Each line placed in the width by its advance.
    void setHorizontalAlignment(HorizontalAlignment alignment);
    // Text shorter than the area sits in its middle.
    void setVerticallyCentered(bool centered);
    // The text and caret; unset follows the theme.
    void setTextColor(std::optional<Color> color);
    // The selection's background and text colours; unset, the theme's.
    void setSelectionColors(std::optional<Color> background, std::optional<Color> text);
    // The selection stays drawn without the focus.
    void setPersistentSelection(bool persistent);

    // Multiplicative spacing relative to natural font metrics.
    // 1.0 retains the standard text layout.
    void setLineHeightMultiplier(double multiplier);
    void setParagraphSpacing(double ems);

    // Logical pixels. Zero retains square selection corners.
    void setSelectionCornerRadius(double radius);

    // Logical pixels, at least one device pixel when painted.
    void setCaretWidth(double width);


    size_t cursorPosition() const;
    RectF caretRectangle() const;
    void setCursorPosition(size_t position);
    void select(size_t anchor, size_t cursor);
    void selectAll();
    bool hasSelection() const;
    std::string selectedText() const;
    // What the input method is composing, shown at the cursor.
    const std::string& preedit() const;

    void cut();
    void copy();
    void paste();
    void undo();
    void redo();

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }
    CursorShape cursorShape() const override { return CursorShape::Text; }


    std::function<void()> onTextChanged;
    std::function<void()> onCaretGeometryChanged;

protected:
    void paint(Painter& painter) override;
    void pointerPress(const PointerEvent& event) override;
    void pointerMove(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;
    void focusIn(FocusReason reason) override;
    void focusOut() override;
    bool keyPress(const KeyEvent& event) override;
    bool scroll(const ScrollEvent& event) override;
    bool acceptsTextInput() const override;
    TextInputState textInputState() const override;
    void textInput(const TextInputEvent& event) override;
    void layout() override;

private:
    struct Private;

    size_t offsetAt(PointF position) const;
    void showContextMenu(PointF position);
    void edited();

    bool requestEdit(
        size_t start, size_t end,
        std::string_view replacement,
        bool typing = false);

    void insertInput(
        std::string_view value,
        bool typing = false);

    std::string clipboardSelection() const;
    void extendSelection(PointF position);
    RectF visibleRect() const;
    void autoScroll();
    void stopAutoScroll();
    void moved();
    void startBlinking();

    std::unique_ptr<Private> d;
};

} // namespace nord::ui
