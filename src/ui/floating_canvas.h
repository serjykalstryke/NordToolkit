#pragma once

#include "ui/frosted_surface.h"

namespace nord::ui {

enum class FloatingAnchor {
    TopLeft,
    TopCenter,
    TopRight,
    BottomLeft,
    BottomCenter,
    BottomRight
};

class FloatingPanel : public FrostedSurface
{
public:
    explicit FloatingPanel(FloatingAnchor anchor);
    ~FloatingPanel() override;

    FloatingAnchor anchor() const
    {
        return m_anchor;
    }

    void setAnchor(FloatingAnchor anchor);

    bool acceptsPointer() const override
    {
        return true;
    }

    RectF visualRect() const override;

protected:
    void paint(Painter& painter) override;

private:
    bool paintBackdrop(Painter& painter);
    void stopWatching();

    Window* m_watchedWindow = nullptr;
    FloatingAnchor m_anchor;
};

class FloatingCanvas : public View
{
public:
    FloatingCanvas();

    Column* content() const { return m_content; }

    FloatingPanel* addPanel(FloatingAnchor anchor);

    void setTopInset(double inset);

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void layout() override;

private:
    Column* m_content;
    double m_topInset = 12.;
};

} // namespace nord::ui
