#pragma once

#include "ui/frosted_surface.h"
#include <optional>
#include <string>

namespace nord::ui {


class Button;
class ScrollView;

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

    // Enable automatic sizing and scrollable content.
    // Dimensions are preferred limits in logical pixels.
    void enableAdaptiveContent(
        double maximumWidth = 320.,
        double maximumHeight = 420.);

    bool hasAdaptiveContent() const
    {
        return m_viewport != nullptr;
    }

    FlowLayout* addControlGroup();

    ScrollView* contentViewport() const
    {
        return m_viewport;
    }

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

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
    void layout() override;
    void paint(Painter& painter) override;

private:

    friend class FloatingCanvas;

    double minimumAdaptiveWidth() const;
    double minimumAdaptiveHeight(double width) const;

    void configureCollapse(std::string label);
    void setPlacement(std::optional<RectF> bounds);

    bool m_collapsed = false;
    bool m_suppressed = false;

    BoxLayout* m_expanded = nullptr;
    Row* m_header = nullptr;
    std::string m_panelLabel;
    Column* m_body = nullptr;
    ScrollView* m_viewport = nullptr;

    double m_maximumWidth = 320.;
    double m_maximumHeight = 420.;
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
