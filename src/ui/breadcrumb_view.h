#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ui/view.h"
#include "ui/menu.h"

namespace nord::ui {

struct BreadcrumbChoice
{
    std::string id;
    std::string label;
    std::vector<BreadcrumbChoice> children;
};

struct BreadcrumbItem
{
    std::string id;
    std::string label;
    std::vector<BreadcrumbChoice> siblings;
};

class Label;

class BreadcrumbView : public View
{
public:
    BreadcrumbView();

    void setPath(std::vector<BreadcrumbItem> path);

    const std::vector<BreadcrumbItem>& path() const
    {
        return m_path;
    }

    // The application owns navigation and updates the path.
    std::function<void(size_t, const std::string&)> onNavigate;

    // Receives the selected branch and every nested destination.
    std::function<void(
        size_t, const std::vector<BreadcrumbItem>&)> onNavigatePath;

    SizeF sizeHint() const override;

protected:
    void layout() override;

private:
    class SegmentButton;

    struct Slot
    {
        SegmentButton* button = nullptr;
        SegmentButton* dropdown = nullptr;
        Label* separator = nullptr;
    };

    void appendSlot();
    void navigate(size_t index, std::string id);
    void navigatePath(
        size_t index, std::vector<BreadcrumbItem> path);
    void appendChoices(
        Menu& menu,
        size_t index,
        const std::vector<BreadcrumbChoice>& choices,
        std::vector<BreadcrumbItem> prefix);
    void showOverflow();
    void showSiblings(size_t index);

    double slotWidth(int index) const;
    double pathWidth(const std::vector<int>& indices) const;

    std::vector<BreadcrumbItem> m_path;
    std::vector<Slot> m_slots;
    std::vector<size_t> m_hidden;

    Slot m_overflow;
    Menu m_menu;
};

} // namespace nord::ui
