#pragma once

#include "ui/view.h"
#include "ui/theme.h"

namespace nord::ui {

struct WindowStates;

void paintWindowPerimeter(
    Painter& painter,
    RectF bounds,
    double radius,
    bool active,
    const WindowStates& states,
    const Theme& theme = Theme::current());

class WindowPerimeter : public View
{
public:
    explicit WindowPerimeter(double radius = 14.);

    bool acceptsPointer() const override
    {
        return false;
    }

    bool acceptsFocus() const override
    {
        return false;
    }

protected:
    void paint(Painter& painter) override;

private:
    double m_radius;
};

} // namespace nord::ui
