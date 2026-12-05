#include "ui/breadcrumb_view.h"

#include <algorithm>
#include <utility>

#include "ui/button.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"

namespace nord::ui {

namespace {

constexpr double kSeparatorWidth = 16.;
constexpr double kDropdownWidth = 26.;

}

class BreadcrumbView::SegmentButton : public Button
{
public:
    explicit SegmentButton(
        std::string text = {},
        bool compact = false)
        : Button(std::move(text))
        , m_compact(compact)
    {
    }

    void setCurrent(bool current)
    {
        if (m_current == current)
            return;

        m_current = current;

        label()->setWeight(current ? 600 : 400);

        requestLayout();
        requestPaint();
    }

    SizeF sizeHint() const override
    {
        auto size = Button::sizeHint();

        if (m_compact)
            size.width = kDropdownWidth;

        return size;
    }

protected:
    void layout() override
    {
        Button::layout();

        if (m_compact) {
            label()->setGeometry(localRect().adjusted(
                3., 0., -3., 0.));
        }

        const auto& theme = Theme::current();

        if (m_current && theme.palette && isEnabled()) {
            const auto colors = softGlassColors(
                *theme.palette, theme.darkMode);

            label()->setColor(colors.engraved);
        }
    }

    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();

        if (!m_current || !theme.palette || !isEnabled()) {
            Button::paint(painter);
            return;
        }

        paintSoftGlassMaterial(
            painter,
            localRect(),
            theme.mediumRadius,
            SoftGlassMaterial::Engaged,
            theme);

        if (hasVisibleFocus()) {
            paintSoftGlassFocus(
                painter,
                localRect(),
                theme.mediumRadius,
                theme);
        }
    }

private:
    Label* label() const
    {
        return static_cast<Label*>(children().front().get());
    }

    bool m_compact = false;
    bool m_current = false;
};

BreadcrumbView::BreadcrumbView()
{
    setClipsChildren(true);

    // Keep the root first in keyboard traversal.
    appendSlot();

    m_overflow.separator = addChild<Label>("›");
    m_overflow.separator->setTextAlignment(
        Label::TextAlignment::Center);

    m_overflow.button = addChild<SegmentButton>("…", true);
    m_overflow.button->setName("Breadcrumb overflow");
    m_overflow.button->setToolTip("Show hidden locations");

    m_overflow.button->onClicked = [this] {
        showOverflow();
    };

    m_overflow.separator->setVisible(false);
    m_overflow.button->setVisible(false);
}

void BreadcrumbView::appendSlot()
{
    const size_t index = m_slots.size();

    Slot slot;

    slot.separator = addChild<Label>("›");
    slot.separator->setTextAlignment(
        Label::TextAlignment::Center);

    slot.button = addChild<SegmentButton>();

    slot.dropdown = addChild<SegmentButton>("⌄", true);
    slot.dropdown->setToolTip("Choose another location");

    slot.button->onClicked = [this, index] {
        if (index < m_path.size())
            navigate(index, m_path[index].id);
    };

    slot.dropdown->onClicked = [this, index] {
        showSiblings(index);
    };

    slot.separator->setVisible(false);
    slot.button->setVisible(false);
    slot.dropdown->setVisible(false);

    m_slots.push_back(slot);
}

void BreadcrumbView::setPath(
    std::vector<BreadcrumbItem> path)
{
    if (m_menu.isOpen())
        m_menu.close();

    m_path = std::move(path);

    while (m_slots.size() < m_path.size())
        appendSlot();

    for (size_t i = 0; i < m_path.size(); ++i) {
        auto& slot = m_slots[i];

        slot.button->setText(m_path[i].label);
        slot.button->setName(m_path[i].label);
        slot.button->setToolTip(m_path[i].label);

        slot.button->setCurrent(i + 1 == m_path.size());

        slot.dropdown->setName(
            "Alternatives to " + m_path[i].label);
    }

    requestLayout();
    requestPaint();
}

void BreadcrumbView::navigate(
    size_t index, std::string id)
{
    auto callback = onNavigate;

    if (callback)
        callback(index, id);
}

void BreadcrumbView::navigatePath(
    size_t index, std::vector<BreadcrumbItem> path)
{
    if (path.empty())
        return;

    auto callback = onNavigatePath;

    if (callback) {
        callback(index, path);
        return;
    }

    navigate(index, path.back().id);
}

void BreadcrumbView::appendChoices(
    Menu& menu,
    size_t index,
    const std::vector<BreadcrumbChoice>& choices,
    std::vector<BreadcrumbItem> prefix)
{
    for (const auto& choice : choices) {
        auto selectedPath = prefix;

        selectedPath.push_back({
            choice.id,
            choice.label,
            choices
        });

        const size_t pathIndex =
            index + selectedPath.size() - 1;

        const bool selected =
            pathIndex < m_path.size() &&
            m_path[pathIndex].id == choice.id;

        if (!choice.children.empty()) {
            auto* submenu = menu.addSubmenu(choice.label);

            const size_t openItem = submenu->addItem(
                "Open " + choice.label,
                [this, index, selectedPath] {
                    navigatePath(index, selectedPath);
                });

            submenu->setItemChecked(openItem, selected);

            appendChoices(
                *submenu,
                index,
                choice.children,
                std::move(selectedPath));
        } else {
            const size_t item = menu.addItem(
                choice.label,
                [this, index, selectedPath] {
                    navigatePath(index, selectedPath);
                });

            menu.setItemChecked(item, selected);
        }
    }
}

double BreadcrumbView::slotWidth(int index) const
{
    if (index < 0)
        return m_overflow.button->sizeHint().width;

    const auto& slot = m_slots[index];

    return slot.button->sizeHint().width +
        (m_path[index].siblings.empty()
            ? 0.
            : kDropdownWidth + 2.);
}

double BreadcrumbView::pathWidth(
    const std::vector<int>& indices) const
{
    double width = 0.;

    for (int index : indices)
        width += slotWidth(index);

    if (!indices.empty())
        width += kSeparatorWidth * (indices.size() - 1);

    return width;
}

SizeF BreadcrumbView::sizeHint() const
{
    std::vector<int> indices;

    double height = 32.;

    for (size_t i = 0; i < m_path.size(); ++i) {
        indices.push_back(static_cast<int>(i));

        height = std::max(
            height,
            m_slots[i].button->sizeHint().height);
    }

    return {pathWidth(indices), height};
}

void BreadcrumbView::layout()
{
    const auto bounds = localRect();
    const int count = static_cast<int>(m_path.size());

    std::vector<int> visible;

    for (int i = 0; i < count; ++i)
        visible.push_back(i);

    // Preserve the root and current location where possible.
    // Recover omitted ancestors through an overflow menu.
    if (count > 1 && pathWidth(visible) > bounds.width) {
        visible = count > 2
            ? std::vector<int>{0, -1, count - 1}
            : std::vector<int>{-1, count - 1};

        if (pathWidth(visible) > bounds.width)
            visible = {-1, count - 1};

        if (visible.front() == 0) {
            for (int i = count - 2; i >= 2; --i) {
                auto trial = visible;

                trial.insert(trial.begin() + 2, i);

                if (pathWidth(trial) > bounds.width)
                    break;

                visible = std::move(trial);
            }
        }
    }

    m_hidden.clear();

    for (size_t i = 0; i < m_slots.size(); ++i) {
        const bool shown =
            std::find(
                visible.begin(), visible.end(),
                static_cast<int>(i)) != visible.end();

        auto& slot = m_slots[i];

        if (!shown) {
            slot.button->setVisible(false);
            slot.separator->setVisible(false);
            slot.dropdown->setVisible(false);

            if (i < m_path.size())
                m_hidden.push_back(i);
        }
    }

    const bool overflow =
        std::find(visible.begin(), visible.end(), -1)
            != visible.end();

    if (!overflow) {
        m_overflow.button->setVisible(false);
        m_overflow.separator->setVisible(false);
    }

    double x = 0.;

    for (size_t position = 0;
         position < visible.size();
         ++position) {

        const int index = visible[position];

        auto& slot = index < 0
            ? m_overflow : m_slots[index];

        slot.separator->setVisible(position != 0);

        if (position != 0) {
            const double width = std::min(
                kSeparatorWidth,
                std::max(0., bounds.width - x) * .25);

            slot.separator->setGeometry({
                x, 0., width, bounds.height
            });

            x += width;
        }

        double available =
            std::max(0., bounds.width - x);

        if (index < 0)
            available = std::min(available, bounds.width / 2.);

        const bool hasSiblings =
            index >= 0 && !m_path[index].siblings.empty();

        const double reserved = hasSiblings
            ? kDropdownWidth + 2. : 0.;

        // Preserve the disclosure while the segment label compresses.
        const bool dropdown =
            hasSiblings && available >= reserved;

        const double width = std::min(
            slot.button->sizeHint().width,
            std::max(0., available - reserved));

        slot.button->setVisible(width > 0.);
        slot.button->setGeometry({
            x, 0., width, bounds.height
        });

        x += width;

        if (slot.dropdown) {
            slot.dropdown->setVisible(dropdown);

            if (dropdown) {
                x += 2.;

                slot.dropdown->setGeometry({
                    x, 0., kDropdownWidth, bounds.height
                });

                x += kDropdownWidth;
            }
        }
    }
}

void BreadcrumbView::showOverflow()
{
    if (!window())
        return;

    m_menu.close();
    m_menu.clear();

    for (size_t index : m_hidden) {
        const auto item = m_path[index];

        m_menu.addItem(item.label, [this, index, item] {
            navigatePath(index, {item});
        });
    }

    if (!m_hidden.empty())
        m_menu.popupFor(m_overflow.button);
}

void BreadcrumbView::showSiblings(size_t index)
{
    if (!window() ||
        index >= m_path.size() ||
        m_path[index].siblings.empty())
        return;

    m_menu.close();
    m_menu.clear();

    appendChoices(
        m_menu,
        index,
        m_path[index].siblings,
        {});

    m_menu.popupFor(m_slots[index].dropdown);
}

} // namespace nord::ui
