// SPDX-License-Identifier: BSD-3-Clause

#include "ui/tree_view.h"

#include <algorithm>

#include "ui/keys.h"
#include "ui/control_renderer.h"
#include "ui/label.h"
#include "ui/flush_key_content.h"
#include "ui/list_view.h"
#include "ui/painter.h"
#include "ui/softglass_material.h"
#include "ui/theme.h"
#include "ui/softglass_palette.h"

namespace nord::ui {

class TreeView::Item final : public View
{
public:
    explicit Item(TreeView* tree)
        : tree_(tree)
    {
        disclosure_ = addChild<FlushKeyContent<Label>>("");
        title_ = addChild<FlushKeyContent<Label>>("");

        disclosure_->setVerticallyCentered(true);
        title_->setVerticallyCentered(true);

        setClipsChildren(true);
        setTracksHover(true);
    }

    void bind(const VisibleNode& node)
    {
        id_ = node.id;
        depth_ = node.depth;

        const auto* record =
            tree_->model_->node(id_);

        title_->setText(
            record ? record->title : std::string{});

        disclosure_->setText(
            isBranch()
                ? tree_->isExpanded(id_) ? "▾" : "▸"
                : "");

        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override
    {
        return true;
    }

protected:
    void layout() override
    {
        const auto& theme = Theme::current();

        const auto face = softGlassFlushKeyFace(
            bodyRect(), false);

        disclosure_->setKeyFace(face, isLatched());
        title_->setKeyFace(face, isLatched());

        disclosure_->setGeometry({
            face.x + 4.,
            face.y,
            20.,
            face.height
        });

        title_->setGeometry({
            face.x + 26.,
            face.y,
            std::max(0., face.width - 34.),
            face.height
        });

        Color ink = theme.text;

        if (!isEnabled()) {
            ink = theme.disabledText;
        } else if (isSelected()) {
            ink = theme.palette &&
                  !theme.reduceTransparency
                ? theme.text
                : theme.highlightedText;
        }

        disclosure_->setColor(ink);
        title_->setColor(ink);
    }

    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();

        paintSoftGlassFlushKey(
            painter,
            bodyRect(),
            theme.smallRadius,
            isEnabled(),
            isHovered(),
            isLatched(),
            isSelected(),
            theme);
    }

    void hoverChanged() override
    {
        requestPaint();
    }

    void pointerPress(
        const PointerEvent& event) override
    {
        if (!isEnabled() ||
            event.button != MouseButton::Left ||
            !bodyRect().contains(event.position))
            return;

        const auto id = id_;
        auto* tree = tree_;

        const bool disclosure =
            disclosure_->geometry().contains(
                event.position);

        tree->setFocus(FocusReason::Mouse);

        if (disclosure && isBranch()) {
            if (event.clickCount == 1)
                tree->setExpanded(
                    id, !tree->isExpanded(id));

            return;
        }

        tree->setCurrentId(id);

        if (event.clickCount >= 2 &&
            tree->currentId() == id) {

            tree->activateCurrent();
        }
    }

private:
    bool isBranch() const
    {
        return tree_->model_ &&
            tree_->model_->hasChildren(id_);
    }

    bool isSelected() const
    {
        return tree_->currentId() == id_;
    }

    bool isLatched() const
    {
        // Branch depth communicates expansion.
        // Leaf depth communicates selection.
        return isBranch()
            ? tree_->isExpanded(id_)
            : isSelected();
    }

    RectF bodyRect() const
    {
        return localRect().adjusted(
            std::max(2., indent() - 4.),
            2., -2., -2.);
    }

    double indent() const
    {
        return std::min(
            8. + 18. * double(depth_),
            std::max(0., localRect().width - 50.));
    }

    TreeView* tree_;

    FlushKeyContent<Label>* disclosure_ = nullptr;
    FlushKeyContent<Label>* title_ = nullptr;

    std::string id_;
    std::size_t depth_ = 0;
};

TreeView::TreeView()
{
    setClipsChildren(true);

    list_ = addChild<ListView>();

    list_->setElastic(false);
    list_->setRowHeight(36.);
    list_->setMargins({4, 4, 4, 4});

    list_->createItem = [this] {
        return std::make_unique<Item>(this);
    };

    list_->bindItem = [this](
        View* view, std::size_t row) {

        static_cast<Item*>(view)->bind(
            visible_.at(row));
    };
}

TreeView::~TreeView() = default;

void TreeView::setModel(
    std::shared_ptr<TreeModel> model)
{
    model_ = std::move(model);

    current_.clear();
    expanded_.clear();

    list_->setScrollPosition({});

    reload();
}

std::shared_ptr<TreeModel> TreeView::model() const
{
    return model_;
}

SizeF TreeView::sizeHint() const
{
    return {300., 320.};
}

void TreeView::layout()
{
    list_->setGeometry(localRect());
}

void TreeView::reload()
{
    visible_.clear();

    // Iterative traversal avoids recursive stack limits.
    std::vector<VisibleNode> pending;

    if (model_) {
        const auto& roots = model_->children();

        for (auto it = roots.rbegin();
             it != roots.rend(); ++it) {

            pending.push_back({*it, 0});
        }
    }

    while (!pending.empty()) {
        auto entry = std::move(pending.back());
        pending.pop_back();

        visible_.push_back(entry);

        if (!expanded_.contains(entry.id))
            continue;

        const auto& children =
            model_->children(entry.id);

        for (auto it = children.rbegin();
             it != children.rend(); ++it) {

            pending.push_back({
                *it, entry.depth + 1
            });
        }
    }

    const auto previous = current_;

    // If a selected descendant becomes hidden,
    // select its nearest visible ancestor.
    while (!current_.empty()) {
        const bool visible = std::any_of(
            visible_.begin(),
            visible_.end(),
            [this](const VisibleNode& node) {
                return node.id == current_;
            });

        if (visible)
            break;

        const auto* node =
            model_ ? model_->node(current_) : nullptr;

        current_ = node
            ? node->parent : std::string{};
    }

    list_->setRowCount(visible_.size());

    requestPaint();

    if (previous != current_ && onNodeSelected) {
        const auto id = current_;
        onNodeSelected(id);
    }
}

bool TreeView::isExpanded(
    const std::string& id) const
{
    return expanded_.contains(id);
}

bool TreeView::setExpanded(
    const std::string& id, bool expanded)
{
    if (!model_ || !model_->hasChildren(id))
        return false;

    if (expanded == isExpanded(id))
        return true;

    if (expanded)
        expanded_.insert(id);
    else
        expanded_.erase(id);

    reload();

    return true;
}

bool TreeView::setCurrentId(
    const std::string& id)
{
    const auto it = std::find_if(
        visible_.begin(),
        visible_.end(),
        [&id](const VisibleNode& node) {
            return node.id == id;
        });

    if (it == visible_.end())
        return false;

    if (current_ == id)
        return true;

    current_ = id;

    list_->scrollToRow(
        std::size_t(it - visible_.begin()));

    list_->reload();

    if (onNodeSelected) {
        const auto selected = current_;
        onNodeSelected(selected);
    }

    return true;
}

void TreeView::activateCurrent()
{
    if (!model_ || current_.empty())
        return;

    const auto id = current_;

    if (onNodeActivated)
        onNodeActivated(id);
}

bool TreeView::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier ||
        visible_.empty())
        return false;

    const auto it = std::find_if(
        visible_.begin(),
        visible_.end(),
        [this](const VisibleNode& node) {
            return node.id == current_;
        });

    if (it == visible_.end()) {
        switch (event.key) {
        case key::Up:
        case key::Down:
        case key::Left:
        case key::Right:
        case key::Home:
        case key::Return:
        case key::KeypadEnter:
        case key::Space:
            return setCurrentId(visible_.front().id);

        case key::End:
            return setCurrentId(visible_.back().id);

        default:
            return false;
        }
    }

    const auto index =
        std::size_t(it - visible_.begin());

    const auto id = current_;

    switch (event.key) {
    case key::Up:
        if (index > 0)
            setCurrentId(visible_[index - 1].id);
        return true;

    case key::Down:
        if (index + 1 < visible_.size())
            setCurrentId(visible_[index + 1].id);
        return true;

    case key::Home:
        return setCurrentId(visible_.front().id);

    case key::End:
        return setCurrentId(visible_.back().id);

    case key::Right:
        if (model_->hasChildren(id)) {
            if (!isExpanded(id))
                setExpanded(id, true);
            else
                setCurrentId(
                    model_->children(id).front());
        }
        return true;

    case key::Left:
        if (isExpanded(id)) {
            setExpanded(id, false);
        } else {
            const auto* node = model_->node(id);

            if (node && !node->parent.empty())
                setCurrentId(node->parent);
        }
        return true;

    case key::Space:
        if (model_->hasChildren(id))
            setExpanded(id, !isExpanded(id));
        else
            activateCurrent();
        return true;

    case key::Return:
    case key::KeypadEnter:
        activateCurrent();
        return true;

    default:
        return false;
    }
}

} // namespace nord::ui
