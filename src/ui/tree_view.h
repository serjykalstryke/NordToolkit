// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/view.h"
#include "ui/tree_model.h"

#include <functional>
#include <memory>
#include <set>
#include <vector>

namespace nord::ui {

class ListView;

class TreeView : public View
{
public:
    TreeView();
    ~TreeView() override;

    void setModel(std::shared_ptr<TreeModel> model);
    std::shared_ptr<TreeModel> model() const;

    void reload();

    bool setExpanded(
        const std::string& id, bool expanded);

    bool isExpanded(const std::string& id) const;

    bool setCurrentId(const std::string& id);

    const std::string& currentId() const
    {
        return current_;
    }

    std::size_t visibleNodeCount() const
    {
        return visible_.size();
    }

    SizeF sizeHint() const override;

    bool acceptsFocus() const override
    {
        return true;
    }

    std::function<void(const std::string&)>
        onNodeSelected;

    std::function<void(const std::string&)>
        onNodeActivated;

protected:
    void layout() override;
    bool keyPress(const KeyEvent& event) override;

private:
    class Item;

    struct VisibleNode
    {
        std::string id;
        std::size_t depth;
    };

    ListView* list_ = nullptr;

    std::shared_ptr<TreeModel> model_;

    std::set<std::string> expanded_;
    std::vector<VisibleNode> visible_;

    std::string current_;

    void activateCurrent();
};

} // namespace nord::ui
