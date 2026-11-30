// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <memory>
#include <string>

#include "ui/view.h"

namespace nord::ui {

class Label;
class ImageSelectorGloss;

// A selectable visual preview. Selection is controlled by
// the application's model, independently of user activation.
class ImageSelector : public View
{
public:
    ImageSelector(std::string path, std::string text,
                  SizeF previewSize);

    ImageSelector(std::unique_ptr<View> preview,
                  std::string text, SizeF previewSize,
                  double previewInset = 4);

    void setChecked(bool checked);
    bool isChecked() const { return m_checked; }

    View* preview() const { return m_preview; }

    SizeF sizeHint() const override;

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(Painter& painter) override;
    void enabledChanged() override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;
    bool keyPress(const KeyEvent& event) override;
    bool keyRelease(const KeyEvent& event) override;
    void focusIn(FocusReason reason) override;
    void focusOut() override;

private:
    void activate();
    void updateAppearance();

    View* m_preview = nullptr;
    ImageSelectorGloss* m_gloss = nullptr;
    Label* m_label = nullptr;

    RectF m_previewRect;
    SizeF m_previewSize;
    double m_previewInset;

    bool m_fillPreview = false;
    bool m_checked = false;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_keyboardPressed = false;
};

} // namespace nord::ui
