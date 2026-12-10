#include "ui/content_tile.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/softglass_material.h"
#include "ui/theme.h"

namespace nord::ui {

ContentTile::ContentTile(
    std::unique_ptr<View> preview,
    std::string title,
    std::string subtitle,
    double aspectRatio)
    : m_aspectRatio(
        std::isfinite(aspectRatio) && aspectRatio > 0
            ? aspectRatio
            : 1.0)
{
    if (preview) {
        m_preview = preview.get();
        addChild(std::move(preview));
    }

    m_title = addChild<Label>(std::move(title));
    m_title->setTextAlignment(Label::TextAlignment::Center);
    m_title->setWeight(500);
    m_title->setElide(Label::Elide::Right);

    m_subtitle = addChild<Label>(std::move(subtitle));
    m_subtitle->setTextAlignment(Label::TextAlignment::Center);
    m_subtitle->setFontSize(Theme::current().smallFontSize());
    m_subtitle->setElide(Label::Elide::Right);
    m_subtitle->setVisible(!m_subtitle->text().empty());

    setClipsChildren(true);
}

void ContentTile::setTitle(std::string title)
{
    m_title->setText(std::move(title));
    requestLayout();
}

void ContentTile::setSubtitle(std::string subtitle)
{
    m_subtitle->setText(std::move(subtitle));
    m_subtitle->setVisible(!m_subtitle->text().empty());
    requestLayout();
}

void ContentTile::setSelected(bool selected)
{
    if (m_selected == selected)
        return;

    m_selected = selected;
    requestLayout();
    requestPaint();
}

SizeF ContentTile::sizeHint() const
{
    const auto& theme = Theme::current();

    const SizeF preview = m_preview
        ? m_preview->sizeHint()
        : SizeF{};

    double previewWidth = std::max(
        preview.width,
        preview.height * m_aspectRatio);

    if (previewWidth <= 0)
        previewWidth = 96.0;

    const double width =
        previewWidth + 2 * theme.smallSpacing;

    return {width, heightForWidth(width)};
}

double ContentTile::heightForWidth(double width) const
{
    const auto& theme = Theme::current();

    const double contentWidth = std::max(
        0.0, width - 2 * theme.smallSpacing);

    double height =
        2 * theme.smallSpacing
        + contentWidth / m_aspectRatio
        + theme.smallSpacing
        + m_title->sizeHint().height;

    if (m_subtitle->isVisible()) {
        height += theme.smallSpacing / 2
            + m_subtitle->sizeHint().height;
    }

    return height;
}

void ContentTile::layout()
{
    const auto& theme = Theme::current();

    m_subtitle->setFontSize(theme.smallFontSize());

    const double padding = theme.smallSpacing;
    const double spacing = theme.smallSpacing;

    const double width = std::max(
        0.0, localRect().width - 2 * padding);

    const double height = std::max(
        0.0, localRect().height - 2 * padding);

    const double titleHeight = m_title->sizeHint().height;

    const bool hasSubtitle = m_subtitle->isVisible();

    const double subtitleHeight = hasSubtitle
        ? m_subtitle->sizeHint().height
        : 0.0;

    const double textHeight = titleHeight
        + (hasSubtitle
            ? spacing / 2 + subtitleHeight
            : 0.0);

    const double previewHeight = std::min(
        width / m_aspectRatio,
        std::max(0.0, height - textHeight - spacing));

    const double previewWidth =
        previewHeight * m_aspectRatio;

    auto material = SoftGlassMaterial::Resin;

    if (!isEnabled())
        material = SoftGlassMaterial::Disabled;
    else if ((m_pointerPressed && m_hovered) || m_keyPressed)
        material = SoftGlassMaterial::Pressed;
    else if (m_selected)
        material = SoftGlassMaterial::Engaged;
    else if (m_hovered)
        material = SoftGlassMaterial::Hovered;

    m_previewBounds = {
        padding + (width - previewWidth) / 2.,
        padding,
        previewWidth,
        previewHeight
    };

    const double radius =
        std::min(previewWidth, previewHeight) * .22;

    const double contentOffset =
        softGlassContentOffset(
            m_previewBounds,
            radius,
            material,
            theme);

    if (m_preview) {
        auto artworkBounds = m_previewBounds;
        artworkBounds.y += contentOffset;

        m_preview->setGeometry(artworkBounds);
    }

    double y = padding;

    y += previewHeight + spacing;

    m_title->setGeometry({
        padding,
        y,
        width,
        titleHeight
    });

    y += titleHeight;

    if (hasSubtitle) {
        y += spacing / 2;

        m_subtitle->setGeometry({
            padding,
            y,
            width,
            subtitleHeight
        });
    }
}

void ContentTile::paint(Painter& painter)
{
    const auto& colors = ColorProvider::current();

    const ContentTileRenderState state{
        .enabled = isEnabled(),
        .hovered = m_hovered,
        .pressed = (m_pointerPressed && m_hovered) || m_keyPressed,
        .focused = hasVisibleFocus(),
        .selected = m_selected,
        .pigment = m_previewPigment
    };

    controlRenderersFor(colors.theme()).paintContentTile(
        painter, m_previewBounds, state, colors);
}

void ContentTile::pointerEnter()
{
    m_hovered = true;
    requestLayout();
    requestPaint();
}

void ContentTile::pointerLeave()
{
    m_hovered = false;
    requestLayout();
    requestPaint();
}

void ContentTile::pointerPress(const PointerEvent& event)
{
    if (!isEnabled() || event.button != MouseButton::Left)
        return;

    m_pointerPressed = true;
    requestLayout();
    requestPaint();
}

void ContentTile::pointerRelease(const PointerEvent& event)
{
    if (event.button != MouseButton::Left || !m_pointerPressed)
        return;

    m_pointerPressed = false;
    requestLayout();
    requestPaint();

    if (isEnabled() && localRect().contains(event.position)) {
        if (auto activate = onActivated)
            activate();
    }
}

void ContentTile::focusIn(FocusReason)
{
    requestLayout();
    requestPaint();
}

void ContentTile::focusOut()
{
    m_keyPressed = false;
    requestLayout();
    requestPaint();
}

void ContentTile::enabledChanged()
{
    if (!isEnabled()) {
        m_pointerPressed = false;
        m_keyPressed = false;
        m_hovered = false;
    }

    requestLayout();
    requestPaint();
}

bool ContentTile::keyPress(const KeyEvent& event)
{
    if (!isEnabled() || event.modifiers != NoModifier)
        return false;

    if (event.key == key::Space) {
        m_keyPressed = true;
        requestLayout();
        requestPaint();
        return true;
    }

    if (event.key == key::Return ||
        event.key == key::KeypadEnter) {
        if (auto activate = onActivated)
            activate();

        return true;
    }

    return false;
}

bool ContentTile::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || !m_keyPressed)
        return false;

    m_keyPressed = false;
    requestLayout();
    requestPaint();

    if (isEnabled() && hasFocus()) {
        if (auto activate = onActivated)
            activate();
    }

    return true;
}

} // namespace nord::ui
