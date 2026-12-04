// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/softglass_material.h"
#include "ui/dialog_window.h"

#include <algorithm>
#include <cmath>

#include "base/event_loop.h"
#include "ui/application.h"
#include "ui/header_button.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/translation.h"
#include "ui/window.h"
#include "ui/window_controls.h"
#include "ui/window_header.h"
#include <optional>


namespace nord::ui {

// The dialog's metrics.
static constexpr double kHeaderHeight = 44;
static constexpr double kButtonMargin = 8;
static constexpr double kButton = 32;
// With the window controls, the header is a title bar: 32 high, the controls'
// first centre 16 in from the top and the start, the title centred on the
// window in a smaller size.
static constexpr double kControlsMargin = 0;
static constexpr double kControlsHeaderHeight = 32;
static constexpr double kControlsTitleSize = 12;
// The content sits a little under the title bar.
static constexpr double kControlsContentGap = 4;
// The three window controls, inset in the buttons' line as one control in a
// 32-pixel slot.
static constexpr double kControlsWidth = window_controls::kRowWidth + (kButton - window_controls::kButton);
static constexpr double kContentPadding = 16;
static constexpr double kTitleSize = 14;
static constexpr double kConfirmMinimumWidth = 336;
// The keyboard focus ring outside a dialog button.
static constexpr double kFocusRing = 3;

// Destroys the window from the event loop, after the event being handled.
static void release(std::unique_ptr<Window>& window)
{
    if (!window)
        return;
    std::shared_ptr<Window> doomed(std::move(window));
    Application::instance()->loop().post([doomed] {});
}

namespace {

class DialogFrost
{
public:
    void update(Window* window, RectF bounds)
    {
        if (!window)
            return;

        const auto& theme = Theme::current();

        const auto& renderers =
            controlRenderersFor(theme);

        const bool available =
            renderers.dialogGlassEnabled.value_or(false) &&
            !theme.reduceTransparency &&
            window->backgroundGlassAvailable();

        if (available != m_available) {
            m_available = available;

            if (available) {
                window->setBackgroundColor(
                    Color::rgb(0x000000).withAlpha(0));

                window->setTranslucentSubpixelText(false);
            } else {
                window->setBackgroundGlass(std::nullopt);
                window->setBackgroundColor(
                    ColorId::SecondBackground);

                window->setTranslucentSubpixelText(true);

                m_bounds.reset();
                m_glass.reset();
            }
        }

        if (!available ||
            bounds.width <= 0 ||
            bounds.height <= 0)
            return;

        const auto glass =
            renderers.dialogGlassMaterial(
                ColorProvider::current());

        if (!m_glass || *m_glass != glass) {
            window->setBackgroundGlass(glass);
            m_glass = glass;
        }

        if (!m_bounds || *m_bounds != bounds) {
            window->setBackgroundBlur(bounds, 14.);
            m_bounds = bounds;
        }
    }

    void paint(Painter& painter, RectF bounds)
    {
        const auto& colors = ColorProvider::current();

        controlRenderersFor(colors.theme())
            .paintDialogSurface(
                painter, bounds, m_available, colors);
    }

private:
    bool m_available = false;
    std::optional<RectF> m_bounds;
    std::optional<GlassMaterial> m_glass;
};

}

DialogButton::DialogButton(std::string text, bool primary)
    : m_label(addChild<Label>(std::move(text)))
    , m_primary(primary)
{
    m_label->setTextAlignment(Label::TextAlignment::Center);
    m_label->setVerticallyCentered(true);
    m_label->setWeight(500);
    m_label->setFontSize(12);
    if (primary)
        m_label->setColor(ColorId::DialogButtonProminentText);
}

void DialogButton::setText(std::string text)
{
    m_label->setText(std::move(text));
}

void DialogButton::setPrimary(bool primary)
{
    m_primary = primary;
    m_label->setColor(primary ? std::optional<ColorRecipe>(ColorId::DialogButtonProminentText) : std::nullopt);
    if (controlRenderersFor(Theme::current())
            .dynamicDialogButtons.value_or(false))
        requestLayout();
    requestPaint();
}

void DialogButton::setDestructive(bool destructive)
{
    m_destructive = destructive;
    if (controlRenderersFor(Theme::current())
            .dynamicDialogButtons.value_or(false))
        requestLayout();
    requestPaint();
}

RectF DialogButton::visualRect() const
{
    return localRect().adjusted(-kFocusRing, -kFocusRing, kFocusRing, kFocusRing);
}

SizeF DialogButton::sizeHint() const
{
    const SizeF text = m_label->sizeHint();
    return {std::max(64.0, text.width + 2 * Theme::current().largeSpacing), std::max(32.0, text.height)};
}

void DialogButton::layout()
{
    const auto& colors = ColorProvider::current();
    const auto& theme = colors.theme();

    const auto material =
        !isEnabled() ? SoftGlassMaterial::Disabled :
        m_pressed ? SoftGlassMaterial::Pressed :
        m_primary ? SoftGlassMaterial::Engaged :
        SoftGlassMaterial::Resin;

    const double dy = softGlassContentOffset(
        localRect(), 9., material, theme);

    m_label->setGeometry(
        localRect().adjusted(0, dy, 0, dy));

    const DialogButtonRenderState state{
        .enabled = isEnabled(),
        .primary = m_primary,
        .destructive = m_destructive,
        .hovered = m_hovered,
        .pressed = m_pressed,
        .focused = hasVisibleFocus()
    };

    const auto style =
        controlRenderersFor(colors.theme())
            .dialogButtonTextStyle(state, colors);

    m_label->setColor(style.color);
    m_label->setRecessed(style.recessed);
}

Color DialogButton::actionColor() const
{
    return color(m_destructive ? ColorId::DestructiveAction : ColorId::Highlight);
}

void DialogButton::paint(Painter& painter)
{
    const auto& colors = ColorProvider::current();

    const DialogButtonRenderState state{
        .enabled = isEnabled(),
        .primary = m_primary,
        .destructive = m_destructive,
        .hovered = m_hovered,
        .pressed = m_pressed,
        .focused = hasVisibleFocus()
    };

    controlRenderersFor(colors.theme())
        .paintDialogButton(
            painter, localRect(), state, colors);
}

// A dialog button fades as a whole when disabled.
void DialogButton::enabledChanged()
{
    if (controlRenderersFor(Theme::current())
            .dynamicDialogButtons.value_or(false)) {
        m_pressed = false;
        setOpacity(1.);
        requestLayout();
        requestPaint();
    } else {
        setOpacity(isEnabled() ? 1 : 0.5);
    }
}

void DialogButton::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void DialogButton::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void DialogButton::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    m_pressed = true;
    if (controlRenderersFor(Theme::current())
            .dynamicDialogButtons.value_or(false))
        requestLayout();
    requestPaint();
}

void DialogButton::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    if (controlRenderersFor(Theme::current())
            .dynamicDialogButtons.value_or(false))
        requestLayout();
    requestPaint();
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

// Space presses it and the release clicks; Return is left to the dialog.
bool DialogButton::keyPress(const KeyEvent& event)
{
    if (event.key != key::Space || event.modifiers != NoModifier)
        return false;
    m_pressed = true;
    if (controlRenderersFor(Theme::current())
            .dynamicDialogButtons.value_or(false))
        requestLayout();
    requestPaint();
    return true;
}

bool DialogButton::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || !m_pressed)
        return false;
    m_pressed = false;
    if (controlRenderersFor(Theme::current())
            .dynamicDialogButtons.value_or(false))
        requestLayout();
    requestPaint();
    if (onClicked)
        onClicked();
    return true;
}

// The dialog's view: the header line with the title and buttons, the
// content below with the dialog's padding.
class DialogWindow::Root : public View
{
public:
    explicit Root(DialogWindow* dialog, std::string title)
        : m_dialog(dialog)
        , m_header(addChild<WindowHeader>(kHeaderHeight))
        , m_back(addChild<HeaderButton>(std::string(), kButton))
        , m_title(addChild<Label>(std::move(title)))
    {
        m_header->setButtonMargin(kControlsMargin);
        m_header->setMinimizeEnabled(false);
        m_header->setMaximizeEnabled(false);
        m_title->setFontSize(kControlsTitleSize);
        m_title->setTextAlignment(Label::TextAlignment::Center);
        m_title->setVerticallyCentered(true);
        m_back->setGlyph("chevron-left");
        m_back->setVisible(false);
        m_back->onClicked = [this] {
            if (m_dialog->onBack)
                m_dialog->onBack();
        };
    }

    Label* title() const { return m_title; }
    HeaderButton* back() const { return m_back; }
    void setControlsVisible(bool visible)
    {
        m_header->setCloseVisible(visible);
        m_header->setMinimizeVisible(visible);
        m_header->setMaximizeVisible(visible);
        m_controlsVisible = visible;
        m_title->setFontSize(visible ? kControlsTitleSize : kTitleSize);
        m_title->setTextAlignment(visible ? Label::TextAlignment::Center : Label::TextAlignment::Left);
        requestLayout();
    }
    View* content() const { return m_content; }

    void setHeight(double height)
    {
        m_height = height;
        requestLayout();
    }

    void setEdgeToEdge(bool edgeToEdge)
    {
        m_edgeToEdge = edgeToEdge;
        requestLayout();
    }

    void setContent(std::unique_ptr<View> view)
    {
        if (m_content)
            takeChild(m_content);
        m_content = view.get();
        addChild(std::move(view));
    }

    double heightForWidth(double width) const override
    {
        if (m_height > 0)
            return m_height;
        const double padding = contentPadding();
        const double content = m_content ? m_content->heightForWidth(width - 2 * padding) : 0;
        return contentTop() + content + padding;
    }

    bool acceptsPointer() const override { return true; }

protected:
    void paint(Painter& painter) override
    {
        m_frost.paint(painter, localRect());
    }

    void layout() override
    {
        m_frost.update(window(), localRect());

        const double width = geometry().width;
        // The title is centred on the buttons' line.
        const double header = headerHeight();
        const double line = m_controlsVisible ? (header - kButton) / 2 : kButtonMargin;
        double x = kButtonMargin;
        double left = kContentPadding;
        m_header->setGeometry({0, 0, width, header});
        if (m_controlsVisible) {
            x = kControlsMargin + kControlsWidth + Theme::current().smallSpacing;
            left = x;
        }
        if (m_back->isVisible()) {
            m_back->setGeometry({x, line, kButton, kButton});
            x += kButton + Theme::current().smallSpacing;
            left = x;
        }
        // Centred on the window: as far from the end as the buttons take at the start.
        const double right = m_controlsVisible ? left : kButtonMargin;
        m_title->setGeometry({left, line, std::max(0.0, width - left - right), kButton});
        if (m_content) {
            const double top = contentTop();
            const double padding = contentPadding();
            m_content->setGeometry({padding, top, width - 2 * padding,
                                    std::max(0.0, geometry().height - top - padding)});
        }
    }

    // The empty parts of the window move it.
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left && window())
            window()->startMove();
    }

private:
    DialogFrost m_frost;

    double contentPadding() const
    {
        return m_edgeToEdge ? 0.0 : kContentPadding;
    }

    double headerHeight() const { return m_controlsVisible ? kControlsHeaderHeight : kHeaderHeight; }
    double contentTop() const { return m_controlsVisible ? kControlsHeaderHeight + kControlsContentGap : kHeaderHeight; }

    DialogWindow* m_dialog;
    WindowHeader* m_header;
    HeaderButton* m_back;
    Label* m_title;
    View* m_content = nullptr;
    bool m_controlsVisible = true;
    double m_height = 0;
    bool m_edgeToEdge = false;
};

DialogWindow::DialogWindow(Window* parent, std::string title, double width)
    : m_parent(parent)
    , m_width(width)
    , m_window(std::make_unique<Window>())
{
    auto root = std::make_unique<Root>(this, std::move(title));
    m_root = root.get();
    m_window->setContentView(std::move(root));
    m_window->setTransientParent(parent, true);
    m_window->onCloseRequested = [this] { close(); };
}

DialogWindow::~DialogWindow() = default;

void DialogWindow::setTitle(std::string title)
{
    m_root->title()->setText(title);
    if (m_window)
        m_window->setTitle(title);
}

void DialogWindow::setContentView(std::unique_ptr<View> view)
{
    m_root->setContent(std::move(view));
}

void DialogWindow::setBackVisible(bool visible)
{
    m_root->back()->setVisible(visible);
}

void DialogWindow::setCloseVisible(bool visible)
{
    m_root->setControlsVisible(visible);
}

void DialogWindow::setHeight(double height)
{
    m_root->setHeight(height);
}

void DialogWindow::setEdgeToEdge(bool edgeToEdge)
{
    m_root->setEdgeToEdge(edgeToEdge);
}

void DialogWindow::show()
{
    if (!m_window)
        return;
    m_window->setTitle(m_root->title()->text());
    m_window->resize({m_width, 0});
    m_window->setFitsContentHeight(true);
    m_window->show();
}

void DialogWindow::close()
{
    release(m_window);
    if (onClosed)
        onClosed();
}

ConfirmDialog::ConfirmDialog(Window* parent, std::string title, std::string text)
    : m_parent(parent)
    , m_title(std::move(title))
    , m_text(std::move(text))
    , m_confirm(tr("Confirm"))
    , m_cancel(tr("Cancel"))
{
    m_languageChanged = Application::instance()->languageChanged.connect([this] {
        setButtonTexts(m_defaultConfirm ? tr("Confirm") : m_confirm, m_defaultCancel ? tr("Cancel") : m_cancel);
    });
}

ConfirmDialog::~ConfirmDialog() = default;

void ConfirmDialog::setConfirmText(std::string text)
{
    m_defaultConfirm = false;
    setButtonTexts(std::move(text), m_cancel);
}

void ConfirmDialog::setCancelText(std::string text)
{
    m_defaultCancel = false;
    setButtonTexts(m_confirm, std::move(text));
}

void ConfirmDialog::setButtonTexts(std::string confirm, std::string cancel)
{
    m_confirm = std::move(confirm);
    m_cancel = std::move(cancel);
    if (!m_window)
        return;
    m_confirmButton->setText(m_confirm);
    if (m_cancelButton)
        m_cancelButton->setText(m_cancel);
    m_window->resize({std::max(kConfirmMinimumWidth, m_actions->sizeHint().width + 2 * kContentPadding), 0});
}

void ConfirmDialog::setDestructive(bool destructive)
{
    m_destructive = destructive;
}

void ConfirmDialog::setCancelVisible(bool visible)
{
    m_cancelVisible = visible;
}

void ConfirmDialog::setTitle(std::string title)
{
    m_title = std::move(title);
    if (m_window) {
        m_window->setTitle(m_title);
        m_titleLabel->setText(m_title);
    }
}

void ConfirmDialog::setText(std::string text)
{
    m_text = std::move(text);
    if (m_window) {
        m_textLabel->setText(m_text);
        m_textLabel->setVisible(!m_text.empty());
    }
}

// The dialog's content, with the window controls over its corner when
// there is no Cancel button to do their work.
class ConfirmContent final : public View
{
public:
    ConfirmContent(std::unique_ptr<View> content, bool controls)
        : m_content(content.get())
    {
        addChild(std::move(content));
        if (controls) {
            m_header = addChild<WindowHeader>(kControlsHeaderHeight);
            m_header->setButtonMargin(kControlsMargin);
            m_header->setMinimizeEnabled(false);
            m_header->setMaximizeEnabled(false);
        }
    }

    SizeF sizeHint() const override { return m_content->sizeHint(); }
    double heightForWidth(double width) const override { return m_content->heightForWidth(width); }
    bool acceptsPointer() const override { return true; }

protected:
    void paint(Painter& painter) override
    {
        m_frost.paint(painter, localRect());
    }

    void layout() override
    {
        m_frost.update(window(), localRect());

        const RectF bounds = localRect();
        m_content->setGeometry(bounds);
        if (m_header)
            m_header->setGeometry({0, 0, bounds.width, kControlsHeaderHeight});
    }

    // The empty parts of the window move it.
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left && window())
            window()->startMove();
    }

private:
    DialogFrost m_frost;

    View* m_content;
    WindowHeader* m_header = nullptr;
};

void ConfirmDialog::show()
{
    m_window = std::make_unique<Window>();
    m_window->setBackgroundColor(ColorId::SecondBackground);
    m_window->setTransientParent(m_parent, true);
    m_window->setTitle(m_title);
    m_window->onCloseRequested = [this] { finish(false); };

    auto column = std::make_unique<Column>();
    // Under the window controls' line when they show.
    column->setMargins({kContentPadding, m_cancelVisible ? kContentPadding : kControlsHeaderHeight, kContentPadding, 12});
    column->setSpacing(kContentPadding);

    auto* texts = column->addChild<Column>();
    texts->setSpacing(4);
    texts->setLayoutHints({.fillWidth = true});
    Label* title = texts->addChild<Label>(m_title);
    m_titleLabel = title;
    title->setFontSize(kTitleSize);
    title->setWeight(600);
    title->setWrap(true);
    title->setLayoutHints({.fillWidth = true});
    // Kept when empty, so a text set while shown has its place.
    Label* text = texts->addChild<Label>(m_text);
    text->setFontSize(kTitleSize);
    text->setColor(ColorId::DisabledText);
    text->setWrap(true);
    text->setLayoutHints({.fillWidth = true});
    text->setVisible(!m_text.empty());
    m_textLabel = text;

    auto* actions = column->addChild<Row>();
    actions->setSpacing(8);
    actions->setLayoutHints({.alignment = Alignment::End});
    DialogButton* cancel = nullptr;
    if (m_cancelVisible) {
        cancel = actions->addChild<DialogButton>(m_cancel);
        cancel->onClicked = [this] { finish(false); };
    }
    DialogButton* confirm = actions->addChild<DialogButton>(m_confirm, true);
    m_actions = actions;
    m_confirmButton = confirm;
    m_cancelButton = cancel;
    confirm->setDestructive(m_destructive);
    confirm->onClicked = [this] { finish(true); };

    // Escape cancels; Return confirms even while Cancel has the focus.
    m_window->addShortcut(NoModifier, key::Escape, [this] { finish(false); });
    m_window->addShortcut(NoModifier, key::Return, [this] { finish(true); });
    m_window->addShortcut(NoModifier, key::KeypadEnter, [this] { finish(true); });
    // Measured as the window will lay the buttons out, before they are in it.
    column->setTextLayoutMode(m_window->textLayoutMode());
    const double width = std::max(kConfirmMinimumWidth, actions->sizeHint().width + 2 * kContentPadding);
    m_window->setContentView(std::make_unique<ConfirmContent>(std::move(column), !m_cancelVisible));
    m_window->resize({width, 0});
    m_window->setFitsContentHeight(true);
    // A destructive action waits for a deliberate choice.
    (m_destructive && cancel ? static_cast<View*>(cancel) : static_cast<View*>(confirm))->setFocus();
    m_window->show();
}

void ConfirmDialog::finish(bool accepted)
{
    release(m_window);
    if (accepted && onAccepted)
        onAccepted();
    else if (!accepted && onRejected)
        onRejected();
}

} // namespace nord::ui
