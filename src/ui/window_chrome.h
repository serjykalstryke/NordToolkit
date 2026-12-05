#pragma once

#include <optional>

#include "ui/sidebar.h"
#include "ui/split_view.h"
#include "ui/window.h"

namespace nord::ui {

// Continuous SoftGlass housing surrounding an inset working surface.
class WindowChrome : public SplitView
{
public:
    WindowChrome();

    Sidebar* sidebar() const { return m_sidebar; }

protected:
    void layout() override;
    void paint(Painter& painter) override;

private:
    Sidebar* m_sidebar = nullptr;
    bool m_glassActive = false;

    std::optional<GlassMaterial> m_lastGlass;
    std::optional<RectF> m_lastBounds;
    std::optional<RectF> m_lastContentBounds;
};

} // namespace nord::ui
