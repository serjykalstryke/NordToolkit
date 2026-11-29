#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ui/layout.h"

namespace nord::ui {

class Label;
class Icon;

class NavigationItem : public View
{
public:
    explicit NavigationItem(
        std::string text,
        std::string icon = {});

    void setCompact(bool compact);
    void setSelected(bool selected);
    bool isSelected() const { return m_selected; }

    SizeF sizeHint() const override;

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void()> onActivated;

protected:
    void layout() override;
    void paint(Painter& painter) override;
    void enabledChanged() override;

    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const PointerEvent&) override;
    void pointerRelease(const PointerEvent&) override;

    void focusIn(FocusReason) override;
    void focusOut() override;

    bool keyPress(const KeyEvent&) override;
    bool keyRelease(const KeyEvent&) override;

private:
    void updateColors();
    void setPressed(bool pressed);
    void activate();

    Label* m_label;
    Icon* m_icon;

    bool m_compact = false;
    bool m_selected = false;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_keyboardPressed = false;
};

class Sidebar : public Column
{
public:
    Sidebar();

    void setCompact(bool compact);
    bool isCompact() const { return m_compact; }

    NavigationItem* addDestination(
        std::string text,
        std::string icon = {});

    void setCurrentIndex(int index);
    int currentIndex() const { return m_current; }

    std::function<void(int)> onCurrentChanged;

protected:
    void paint(Painter& painter) override;

private:
    std::vector<NavigationItem*> m_items;
    int m_current = -1;
    bool m_compact = false;
};

} // namespace nord::ui
