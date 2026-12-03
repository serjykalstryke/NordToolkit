// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>
#include <functional>

#include "ui/bitmap.h"
#include "ui/geometry.h"
#include "ui/layout.h"

namespace nord::ui {

class Painter;

// The close, minimize and maximize controls at a window's start, for the
// toolkit's headers and for frames drawn outside a toolkit window.
namespace window_controls {

inline constexpr double kButton = 22;
inline constexpr double kSpacing = 1;
inline constexpr double kDialogCloseInset = 10;
inline constexpr double kDialogHeaderHeight =
    2 * kDialogCloseInset + kButton;
inline constexpr double kRowWidth = 3 * kButton + 2 * kSpacing;

struct State
{
    // "close", "minimize", "maximize" or "restore".
    std::string artwork;
    // The header's mode.
    bool dark = false;
    bool active = false;
    bool enabled = true;
    // The pointer over the control or over the row it sits in.
    bool hovered = false;
    bool pressed = false;
};

void paint(Painter& painter, const RectF& bounds, const State& state);

// A control `kButton` logical pixels square, `scale` device pixels to one,
// rendered on its own into a bitmap of round(kButton * scale) pixels.
Bitmap render(const State& state, double scale, Bitmap::Format format = Bitmap::Format::Argb32Premultiplied);

} // namespace window_controls

class HeaderButton;

// Independent window controls, with no surrounding title bar.
class WindowControls : public Row
{
public:
    WindowControls();

    void setCloseVisible(bool visible);
    void setMinimizeVisible(bool visible);
    void setMaximizeVisible(bool visible);

    void setMinimizeEnabled(bool enabled);
    void setMaximizeEnabled(bool enabled);

    // Tiling is supplied by the window-management integration.
    // Until an action is installed, the tiling button stays hidden.
    void setTilingAction(std::function<void()> action);

private:
    HeaderButton* m_close;
    HeaderButton* m_minimize;
    HeaderButton* m_maximize;
    HeaderButton* m_tile;
    View* m_tileGap;
};

// A transparent, explicitly designated window dragging surface.
class WindowDragRegion : public View
{
public:
    bool acceptsPointer() const override { return true; }

protected:
    void pointerPress(const PointerEvent& event) override;
};


} // namespace nord::ui
