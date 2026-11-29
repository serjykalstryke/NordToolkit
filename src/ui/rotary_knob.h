#pragma once

#include <functional>

#include "ui/view.h"

namespace nord::ui {

class RotaryKnob : public View
{
public:
    double value() const { return m_value; }
    void setValue(double value);

    SizeF sizeHint() const override { return {80, 80}; }

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void(double)> onMoved;

protected:
    void paint(Painter& painter) override;

    void pointerPress(const PointerEvent& event) override;
    void pointerMove(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;
    bool keyPress(const KeyEvent& event) override;

    void enabledChanged() override { requestPaint(); }
    void focusIn(FocusReason) override { requestPaint(); }
    void focusOut() override { requestPaint(); }

private:
    void moveTo(double value);

    double m_value = 0.;
    bool m_pressed = false;
    double m_grabY = 0.;
    double m_grabValue = 0.;
};

} // namespace nord::ui
