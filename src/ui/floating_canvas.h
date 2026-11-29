#pragma once

#include "ui/frosted_surface.h"
#include <optional>
#include <string>

namespace nord::ui {


class Button;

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

    void setCollapsed(bool collapsed);
    bool isCollapsed() const { return m_collapsed; }

    Column* expandedContent() const { return m_body; }

    void setRequestedVisible(bool visible);

    bool requestedVisible() const
    {
        return isVisible() || m_suppressed;
    }

    bool isSuppressed() const
    {
        return m_suppressed;
    }


    bool acceptsPointer() const override
    {
        return true;
    }

    RectF visualRect() const override;

protected:
    void paint(Painter& painter) override;

private:

    friend class FloatingCanvas;

    void configureCollapse(std::string label);
    void setPlacement(std::optional<RectF> bounds);

    bool m_collapsed = false;
    bool m_suppressed = false;

    Row* m_expanded = nullptr;
    Column* m_body = nullptr;
    Button* m_expandButton = nullptr;
    Button* m_collapseButton = nullptr;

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

    FloatingPanel* addCollapsiblePanel(
        FloatingAnchor anchor,
        std::string label);

    void setProtectedRect(std::optional<RectF> rect);


    void setTopInset(double inset);

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void layout() override;

private:
    Column* m_content;

    double m_topInset = 12.;
    std::optional<RectF> m_protectedRect;

};

} // namespace nord::ui
