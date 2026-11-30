// SPDX-License-Identifier: BSD-3-Clause

#include "ui/image_selector.h"

#include <algorithm>
#include <utility>

#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/image_view.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"

namespace nord::ui {

class ImageSelectorGloss : public View
{
public:
    bool acceptsPointer() const override { return false; }

    void setState(const ToggleRenderState& state)
    {
        m_state = state;
        requestPaint();
    }

protected:
    void paint(Painter& painter) override
    {
        paintImageSelectorGloss(
            painter,
            localRect(),
            m_state,
            ColorProvider::current());
    }

private:
    ToggleRenderState m_state{};
};

ImageSelector::ImageSelector(std::string path,
                             std::string text,
                             SizeF previewSize)
    : ImageSelector(std::make_unique<ImageView>(std::move(path)),
                    std::move(text), previewSize, 3)
{
    m_fillPreview = true;
    static_cast<ImageView*>(m_preview)->setFillMode(
        ImageView::FillMode::PreserveAspectFit);
}

ImageSelector::ImageSelector(std::unique_ptr<View> preview,
                             std::string text,
                             SizeF previewSize,
                             double previewInset)
    : m_previewSize(previewSize)
    , m_previewInset(std::max(0.0, previewInset))
{
    m_preview = preview.get();

    if (preview)
        addChild(std::move(preview));

    m_gloss = addChild<ImageSelectorGloss>();
    m_gloss->setVisible(m_preview != nullptr);

    m_label = addChild<Label>(std::move(text));
    m_label->setVisible(!m_label->text().empty());
    m_label->setVerticallyCentered(true);
    m_label->setTextAlignment(Label::TextAlignment::Center);
    m_label->setFadesWhenDisabled(false);
}

void ImageSelector::setChecked(bool checked)
{
    if (m_checked == checked)
        return;

    m_checked = checked;
    requestLayout();
    updateAppearance();
}

SizeF ImageSelector::sizeHint() const
{
    const Theme& theme = Theme::current();

    const SizeF label = m_label->isVisible()
        ? m_label->sizeHint()
        : SizeF{0, 0};

    const double spacing = m_label->isVisible()
        ? theme.smallSpacing
        : 0;

    return {
        std::max(m_previewSize.width,
                 label.width + 2 * theme.smallSpacing),

        m_previewSize.height + spacing + label.height
            + theme.smallSpacing
    };
}

void ImageSelector::layout()
{
    const Theme& theme = Theme::current();
    const RectF bounds = localRect();

    const double labelHeight = m_label->isVisible()
        ? m_label->sizeHint().height
        : 0;

    const double spacing = m_label->isVisible()
        ? theme.smallSpacing
        : 0;

    const double previewWidth = std::max(
        0.0, std::min(m_previewSize.width, bounds.width));

    const double previewHeight = std::max(
        0.0, std::min(m_previewSize.height,
                      bounds.height - labelHeight - spacing
                          - theme.smallSpacing));

    m_previewRect = {
        (bounds.width - previewWidth) / 2,
        0,
        previewWidth,
        previewHeight
    };

    if (m_preview) {
        const ToggleRenderState state{
            .enabled = isEnabled(),
            .hovered = m_hovered,
            .pressed = m_pressed,
            .focused = hasFocus(),
            .checked = m_checked
        };

        const RectF face = imageSelectorFaceRect(
            m_previewRect, state,
            ColorProvider::current());

        m_gloss->setGeometry(face);

        const double inset = std::max(0.0, std::min({
            m_previewInset,
            face.width / 2,
            face.height / 2
        }));

        const RectF available = face.shrunk(
            Margins::all(inset));

        if (m_fillPreview) {
            auto* image = static_cast<ImageView*>(m_preview);
            image->setCornerRadius(theme.smallRadius);
            image->setGeometry(available);
        } else {
            const SizeF hint = m_preview->sizeHint();

            const double width = std::min(
                hint.width, available.width);

            const double height = std::min(
                hint.height, available.height);

            m_preview->setGeometry({
                available.x + (available.width - width) / 2,
                available.y + (available.height - height) / 2,
                width,
                height
            });
        }
    }

    m_label->setGeometry({
        theme.smallSpacing,
        previewHeight + spacing,
        std::max(0.0, bounds.width - 2 * theme.smallSpacing),
        labelHeight
    });

    updateAppearance();
}

void ImageSelector::paint(Painter& painter)
{
    const auto& colors = ColorProvider::current();

    const ToggleRenderState state{
        .enabled = isEnabled(),
        .hovered = m_hovered,
        .pressed = m_pressed,
        .focused = hasFocus(),
        .checked = m_checked
    };

    paintImageSelector(painter, m_previewRect, state, colors);
}

void ImageSelector::updateAppearance()
{
    const Theme& theme = Theme::current();

    m_label->setColor(
        isEnabled()
            ? theme.text
            : theme.disabledText);

    m_gloss->setState({
        .enabled = isEnabled(),
        .hovered = m_hovered,
        .pressed = m_pressed,
        .focused = hasFocus(),
        .checked = m_checked
    });

    if (m_preview)
        m_preview->setOpacity(isEnabled() ? 1.0 : 0.5);

    requestPaint();
}

void ImageSelector::activate()
{
    if (isEnabled() && onClicked)
        onClicked();
}

void ImageSelector::enabledChanged()
{
    if (!isEnabled()) {
        m_pressed = false;
        m_keyboardPressed = false;
    }

    requestLayout();
    updateAppearance();
}

void ImageSelector::pointerEnter()
{
    m_hovered = true;
    updateAppearance();
}

void ImageSelector::pointerLeave()
{
    m_hovered = false;
    updateAppearance();
}

void ImageSelector::pointerPress(const PointerEvent& event)
{
    if (!isEnabled() || event.button != MouseButton::Left)
        return;

    setFocus(FocusReason::Mouse);
    m_pressed = true;
    m_keyboardPressed = false;
    requestLayout();
    updateAppearance();
}

void ImageSelector::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed || m_keyboardPressed)
        return;

    m_pressed = false;
    requestLayout();
    updateAppearance();

    if (localRect().contains(event.position))
        activate();
}

static bool activationKey(const KeyEvent& event)
{
    return event.key == key::Space
        || event.key == key::Return
        || event.key == key::KeypadEnter;
}

bool ImageSelector::keyPress(const KeyEvent& event)
{
    if (!isEnabled() || event.modifiers != NoModifier
        || !activationKey(event))
        return false;

    m_keyboardPressed = true;
    m_pressed = true;
    requestLayout();
    updateAppearance();

    return true;
}

bool ImageSelector::keyRelease(const KeyEvent& event)
{
    if (!m_keyboardPressed || !activationKey(event))
        return false;

    m_keyboardPressed = false;
    m_pressed = false;
    requestLayout();
    updateAppearance();

    activate();
    return true;
}

void ImageSelector::focusIn(FocusReason)
{
    requestPaint();
}

void ImageSelector::focusOut()
{
    m_pressed = false;
    m_keyboardPressed = false;
    requestLayout();
    updateAppearance();
}

} // namespace nord::ui
