#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ui/frosted_surface.h"
#include "ui/scroll_view.h"

namespace nord::ui {

class Label;
class Icon;
class Sidebar;
class NavigationGroup;

class NavigationItem : public View
{
public:
    explicit NavigationItem(
        std::string text,
        std::string icon = {});

    // Optional decorative leading artwork owned by this item.
    void setLeadingView(std::unique_ptr<View> view);

    void setCompact(bool compact);
    void setSelected(bool selected);

    void setPaletteOverride(
        std::optional<SoftGlassPalette> palette);

    std::optional<SoftGlassPalette> paletteOverride() const
    {
        return m_paletteOverride;
    }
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
    friend class NavigationGroup;

    void setBranchActive(bool active);
    void updateColors();
    void setPressed(bool pressed);
    void activate();

    Label* m_label;
    Icon* m_icon;
    View* m_leadingView = nullptr;

    std::optional<SoftGlassPalette> m_paletteOverride;

    bool m_compact = false;
    bool m_selected = false;
    bool m_branchActive = false;
    std::optional<bool> m_disclosureExpanded;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_keyboardPressed = false;
};

// A collapsible branch in the sidebar hierarchy.
class NavigationGroup : public Column
{
public:
    NavigationItem* addDestination(
        std::string text,
        std::string icon = {});

    NavigationGroup* addGroup(
        std::string text,
        bool expanded = true);

    void setExpanded(bool expanded);
    bool isExpanded() const { return m_expanded; }

    bool containsCurrentDestination() const
    {
        return m_containsSelection;
    }

    NavigationItem* header() const { return m_header; }

private:
    friend class Sidebar;

    NavigationGroup(Sidebar* sidebar, std::string text);

    void setContainsSelection(bool selected);

    Sidebar* m_sidebar;
    NavigationItem* m_header;
    Column* m_body;

    bool m_expanded = true;
    bool m_containsSelection = false;
};

class Sidebar : public FrostedSurface
{
public:
    Sidebar();

    // Unoccupied sidebar header space moves the window.
    bool isWindowDragPoint(PointF position) const
    {
        return localRect().contains(position) &&
               position.y < margins().top;
    }

    void setNavigationPalette(
        std::optional<SoftGlassPalette> palette);

    void setCompact(bool compact);
    bool isCompact() const { return m_compact; }

    NavigationItem* addDestination(
        std::string text,
        std::string icon = {});

    NavigationGroup* addGroup(
        std::string text,
        bool expanded = true);

    void setCurrentIndex(int index);
    int currentIndex() const { return m_current; }

    std::function<void(int)> onCurrentChanged;

private:
    friend class NavigationGroup;

    NavigationItem* addDestinationTo(
        Column* parent,
        std::string text,
        std::string icon);

    NavigationGroup* addGroupTo(
        Column* parent,
        std::string text,
        bool expanded);

    void refreshGroupIndicators();

    std::vector<NavigationGroup*> m_groups;
    std::vector<NavigationItem*> m_items;
    int m_current = -1;
    bool m_compact = false;
};

// Optional selector for application navigation spaces.
// The application owns the meaning and content of each space.
class SidebarSpaceSelector : public ScrollView
{
public:
    struct Space
    {
        std::string id;
        std::string title;
        std::string icon;

        std::optional<SoftGlassPalette> palette = std::nullopt;

        bool operator==(const Space&) const = default;
    };

    SidebarSpaceSelector();

    void setSpaces(std::vector<Space> spaces);

    void setCurrentSpace(const std::string& id);

    const std::string& currentSpace() const
    {
        return m_current;
    }

    SizeF sizeHint() const override
    {
        return {160., 56.};
    }

    // Requests a change. The application confirms the
    // selection through setCurrentSpace().
    std::function<void(const std::string&)> onSpaceActivated;

private:
    std::vector<Space> m_spaces;
    std::vector<NavigationItem*> m_buttons;
    std::string m_current;
};

} // namespace nord::ui
