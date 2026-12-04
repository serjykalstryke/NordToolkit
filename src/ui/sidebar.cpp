#include "ui/sidebar.h"

#include <algorithm>
#include <cstdlib>
#include "ui/flush_key_content.h"
#include <stdexcept>
#include <utility>

#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window.h"
#include "ui/control_renderer.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"

namespace nord::ui {

namespace {

bool sidebarFlushKeysEnabled()
{
    const char* value =
        std::getenv("NORD_SIDEBAR_FLUSH_KEYS");

    return !value || std::string(value) != "0";
}

} // namespace

NavigationItem::NavigationItem(
    std::string text, std::string icon)
    : m_label(addChild<FlushKeyContent<Label>>(
        std::move(text)))
    , m_icon(addChild<FlushKeyContent<Icon>>(
        std::move(icon), 16))
{
    m_label->setVerticallyCentered(true);
    m_label->setFadesWhenDisabled(false);
    m_label->setElide(Label::Elide::Right);

    m_icon->setVisible(!m_icon->iconName().empty());

    setLayoutHints({.fillWidth = true});
}

void NavigationItem::setLeadingView(std::unique_ptr<View> view)
{
    if (m_leadingView)
        takeChild(m_leadingView);

    m_leadingView = view.get();

    if (view)
        addChild(std::move(view));

    m_icon->setVisible(
        !m_leadingView && !m_icon->iconName().empty());

    m_label->setVisible(
        !m_compact || !(m_leadingView || m_icon->isVisible()));

    requestLayout();
    requestPaint();
}

SizeF NavigationItem::sizeHint() const
{
    return {
        std::max(
            120.,
            m_label->sizeHint().width +
                (m_leadingView ? 54. : (m_icon->isVisible() ? 50. : 30.))),
        36.
    };
}

void NavigationItem::setCompact(bool compact)
{
    if (m_compact == compact)
        return;

    m_compact = compact;

    m_label->setVisible(
        !compact || !(m_leadingView || m_icon->isVisible()));

    setToolTip(compact ? m_label->text() : "");

    requestLayout();
    requestPaint();
}

void NavigationItem::setBranchActive(bool active)
{
    if (m_branchActive == active)
        return;

    m_branchActive = active;
    updateColors();
    requestPaint();
}

void NavigationItem::setSelected(bool selected)
{
    if (selected == m_selected)
        return;

    m_selected = selected;
    requestLayout();

    updateColors();
    requestPaint();
}

void NavigationItem::layout()
{
    const auto bounds = localRect();

    const auto& base = Theme::current();

    const auto theme = m_paletteOverride
        ? softGlassTheme(
            base, *m_paletteOverride, base.darkMode)
        : base;

    const auto material =
        !isEnabled() ? SoftGlassMaterial::Disabled :
        m_pressed ? SoftGlassMaterial::Pressed :
        m_selected ? SoftGlassMaterial::NavEngaged :
        SoftGlassMaterial::Resin;

    double dy = softGlassContentOffset(
        bounds, 9., material, theme);

    bool pivoted = false;

    const auto face =
        softGlassFlushKeyFace(bounds, false);

    if (sidebarFlushKeysEnabled() &&
        usesBuiltinSoftGlassNavigation(theme) &&
        theme.palette && !m_compact) {

        pivoted =
            m_pressed ||
            m_disclosureExpanded.value_or(m_selected);

        // Content begins on the resting plane.
        // The shared matrix performs all movement.
        dy = 0.;
    }

    static_cast<FlushKeyContent<Label>*>(
        m_label)->setKeyFace(face, pivoted, true);

    static_cast<FlushKeyContent<Icon>*>(
        m_icon)->setKeyFace(face, pivoted, true);

    View* leading = m_leadingView
        ? m_leadingView
        : (m_icon->isVisible() ? m_icon : nullptr);

    if (leading) {
        const double size = std::min(
            m_leadingView ? 24. : (m_compact ? 18. : 16.),
            std::max(0., bounds.height));

        leading->setGeometry({
            m_compact ? (bounds.width - size) / 2
                      : (m_leadingView ? 10. : 14.),
            (bounds.height - size) / 2 + dy,
            size, size
        });

        if (m_compact) {
            updateColors();
            return;
        }
    }

    const double left =
        m_leadingView ? 44. : (leading ? 38. : 16.);

    m_label->setGeometry({
        left, dy,
        std::max(0., bounds.width - left - 10),
        bounds.height
    });

    updateColors();
}

void NavigationItem::setPaletteOverride(
    std::optional<SoftGlassPalette> palette)
{
    if (m_paletteOverride == palette)
        return;

    m_paletteOverride = palette;
    requestLayout();
    updateColors();
    requestPaint();
}

void NavigationItem::updateColors()
{
    const auto& base = Theme::current();

    const auto theme = m_paletteOverride
        ? softGlassTheme(
            base, *m_paletteOverride, base.darkMode)
        : base;

    const NavigationRenderState state{
        .enabled = isEnabled(),
        .selected = m_selected,
        .hovered = m_hovered,
        .pressed = m_pressed,
        .focused = hasVisibleFocus(),
        .branchActive = m_branchActive,
        .compact = m_compact
    };

    const auto style =
        controlRenderersFor(theme)
            .navigationTextStyle(state, theme);

    Color ink = style.ink;

    if (sidebarFlushKeysEnabled() &&
        usesBuiltinSoftGlassNavigation(theme) &&
        theme.palette && !m_compact) {

        ink = !isEnabled()
            ? theme.disabledText
            : (m_selected || m_branchActive)
                ? theme.reduceTransparency
                    ? theme.highlightedText
                    : theme.text
                : theme.text;
    }

    if (sidebarFlushKeysEnabled() &&
        usesBuiltinSoftGlassNavigation(theme) &&
        theme.palette &&
        !theme.reduceTransparency &&
        !m_compact) {

        const auto roles = softGlassColors(
            *theme.palette, theme.darkMode);

        ink =
            !isEnabled()
                ? roles.navMuted.withAlpha(.5)
            : (m_selected || m_branchActive)
                ? roles.engraved
                : roles.navText;
    }

    m_label->setColor(ink);
    m_icon->setColor(ink);
    m_label->setWeight(style.weight);
    m_label->setRecessed(style.recessed);
}

void NavigationItem::paint(Painter& painter)
{
    const auto& base = Theme::current();

    const auto theme = m_paletteOverride
        ? softGlassTheme(
            base, *m_paletteOverride, base.darkMode)
        : base;

    const NavigationRenderState state{
        .enabled = isEnabled(),
        .selected = m_selected,
        .hovered = m_hovered,
        .pressed = m_pressed,
        .focused = hasVisibleFocus(),
        .branchActive = m_branchActive,
        .compact = m_compact
    };

    if (sidebarFlushKeysEnabled() &&
        usesBuiltinSoftGlassNavigation(theme) &&
        theme.palette && !m_compact) {

        const bool latched =
            m_pressed ||
            m_disclosureExpanded.value_or(m_selected);

        paintSoftGlassFlushKey(
            painter,
            localRect(),
            9.,
            isEnabled(),
            m_hovered,
            latched,
            m_selected || m_branchActive,
            theme,
            true);

        if (hasVisibleFocus()) {
            painter.strokeRoundedRect(
                localRect(), 9., theme.highlight);
        }

        return;
    }

    controlRenderersFor(theme).paintNavigation(
        painter, localRect(), state, theme);
}

void NavigationItem::setPressed(bool pressed)
{
    if (pressed == m_pressed)
        return;

    m_pressed = pressed;
    requestLayout();
    updateColors();
    requestPaint();
}

void NavigationItem::activate()
{
    if (isEnabled() && onActivated)
        onActivated();
}

void NavigationItem::enabledChanged()
{
    m_keyboardPressed = false;
    m_pressed = false;
    m_hovered = false;

    requestLayout();
    updateColors();
    requestPaint();
}

void NavigationItem::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void NavigationItem::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void NavigationItem::pointerPress(
    const PointerEvent& event)
{
    if (event.button == MouseButton::Left &&
        isEnabled())
        setPressed(true);
}

void NavigationItem::pointerRelease(
    const PointerEvent& event)
{
    if (event.button != MouseButton::Left ||
        !m_pressed || m_keyboardPressed)
        return;

    setPressed(false);

    if (localRect().contains(event.position))
        activate();
}

void NavigationItem::focusIn(FocusReason)
{
    requestPaint();
}

void NavigationItem::focusOut()
{
    if (m_keyboardPressed) {
        m_keyboardPressed = false;
        setPressed(false);
    }

    requestPaint();
}

bool NavigationItem::keyPress(
    const KeyEvent& event)
{
    if (!isEnabled() ||
        event.modifiers != NoModifier)
        return false;

    if (event.key == key::Space) {
        m_keyboardPressed = true;
        setPressed(true);
        return true;
    }

    if (event.key == key::Return ||
        event.key == key::KeypadEnter) {
        activate();
        return true;
    }

    return false;
}

bool NavigationItem::keyRelease(
    const KeyEvent& event)
{
    if (event.key != key::Space ||
        !m_keyboardPressed)
        return false;

    m_keyboardPressed = false;
    setPressed(false);
    activate();

    return true;
}

namespace {

class DisclosureItem final : public NavigationItem
{
public:
    DisclosureItem(
        NavigationGroup* group,
        std::string text)
        : NavigationItem(
            std::move(text), "chevron-down")
        , m_group(group)
    {}

protected:
    bool keyPress(const KeyEvent& event) override
    {
        if (isEnabled() &&
            event.modifiers == NoModifier) {

            if (event.key == key::Left) {
                m_group->setExpanded(false);
                return true;
            }

            if (event.key == key::Right) {
                m_group->setExpanded(true);
                return true;
            }
        }

        return NavigationItem::keyPress(event);
    }

private:
    NavigationGroup* m_group;
};

}

NavigationGroup::NavigationGroup(
    Sidebar* sidebar, std::string text)
    : m_sidebar(sidebar)
    , m_header(addChild<DisclosureItem>(
        this, std::move(text)))
    , m_body(addChild<Column>())
{
    setSpacing(3);
    setLayoutHints({.fillWidth = true});

    m_body->setMargins({12, 0, 0, 0});
    m_body->setSpacing(3);
    m_body->setLayoutHints({.fillWidth = true});

    m_header->m_disclosureExpanded = m_expanded;

    m_header->onActivated = [this] {
        setExpanded(!m_expanded);
    };
}

NavigationItem* NavigationGroup::addDestination(
    std::string text, std::string icon)
{
    return m_sidebar->addDestinationTo(
        m_body, std::move(text), std::move(icon));
}

NavigationGroup* NavigationGroup::addGroup(
    std::string text, bool expanded)
{
    return m_sidebar->addGroupTo(
        m_body, std::move(text), expanded);
}

void NavigationGroup::setExpanded(bool expanded)
{
    if (expanded == m_expanded)
        return;

    // Restore keyboard focus to the disclosure control
    // if a focused descendant is about to be hidden.
    if (!expanded && window()) {
        for (auto* view = window()->focusView();
             view; view = view->parent()) {

            if (view == m_body) {
                m_header->setFocus(
                    FocusReason::Keyboard);
                break;
            }
        }
    }

    m_expanded = expanded;
    m_body->setVisible(expanded);

    m_header->m_disclosureExpanded = expanded;
    m_header->requestLayout();
    m_header->requestPaint();

    m_header->m_icon->setIconName(
        expanded ? "chevron-down"
                 : "chevron-right");

    m_header->setBranchActive(
        !expanded && m_containsSelection);

    requestLayout();
    requestPaint();
}

void NavigationGroup::setContainsSelection(
    bool selected)
{
    m_containsSelection = selected;

    m_header->setBranchActive(
        !m_expanded && selected);
}

Sidebar::Sidebar()
    : FrostedSurface(FrostedRole::Navigation)
{
    const char* transparent =
        std::getenv("NORD_SIDEBAR_MORE_TRANSPARENT");

    if (!transparent || std::string(transparent) != "0")
        setDensity(.48);

    setMargins(Margins::all(12));
    setSpacing(5);
}

NavigationItem* Sidebar::addDestination(
    std::string text, std::string icon)
{
    return addDestinationTo(
        this, std::move(text), std::move(icon));
}

NavigationItem* Sidebar::addDestinationTo(
    Column* parent,
    std::string text,
    std::string icon)
{
    const int index = int(m_items.size());

    auto* item = parent->addChild<NavigationItem>(
        std::move(text), std::move(icon));

    m_items.push_back(item);
    item->setCompact(m_compact);
    item->setPaletteOverride(paletteOverride());

    item->onActivated = [this, index] {
        setCurrentIndex(index);
    };

    return item;
}

NavigationGroup* Sidebar::addGroup(
    std::string text, bool expanded)
{
    return addGroupTo(
        this, std::move(text), expanded);
}

NavigationGroup* Sidebar::addGroupTo(
    Column* parent,
    std::string text,
    bool expanded)
{
    auto group = std::unique_ptr<NavigationGroup>(
        new NavigationGroup(this, std::move(text)));

    auto* result = group.get();

    parent->addChild(std::move(group));
    m_groups.push_back(result);

    result->header()->setPaletteOverride(paletteOverride());
    result->setExpanded(expanded);

    return result;
}

void Sidebar::refreshGroupIndicators()
{
    for (auto* group : m_groups) {
        bool containsSelection = false;

        if (m_current >= 0) {
            for (View* view = m_items[m_current];
                 view; view = view->parent()) {

                if (view == group) {
                    containsSelection = true;
                    break;
                }
            }
        }

        group->setContainsSelection(
            containsSelection);
    }
}

void Sidebar::setNavigationPalette(
    std::optional<SoftGlassPalette> palette)
{
    setPaletteOverride(palette);

    for (auto* item : m_items)
        item->setPaletteOverride(palette);

    for (auto* group : m_groups)
        group->header()->setPaletteOverride(palette);
}

void Sidebar::setCompact(bool compact)
{
    if (compact == m_compact)
        return;

    m_compact = compact;

    for (auto* item : m_items)
        item->setCompact(compact);

    requestLayout();
}

void Sidebar::setCurrentIndex(int index)
{
    if (index < -1 ||
        index >= int(m_items.size()) ||
        index == m_current)
        return;

    if (index >= 0 &&
        !m_items[index]->isEnabled())
        return;

    if (m_current >= 0)
        m_items[m_current]->setSelected(false);

    m_current = index;

    if (m_current >= 0) {
        auto* item = m_items[m_current];

        item->setSelected(true);

        // Programmatic selection reveals the
        // destination's ancestor groups.
        for (View* view = item->parent();
             view; view = view->parent()) {

            if (auto* group =
                    dynamic_cast<NavigationGroup*>(view))
                group->setExpanded(true);
        }
    }

    refreshGroupIndicators();

    if (onCurrentChanged)
        onCurrentChanged(m_current);
}



namespace {

class SpaceButton final : public NavigationItem
{
public:
    SpaceButton(const std::string& title,
                const std::string& icon)
        : NavigationItem(title, icon)
    {
        setCompact(true);
        setName(title);
        setToolTip(title);

        setLayoutHints({
            .preferredWidth = 36.,
            .preferredHeight = 36.
        });
    }

    SizeF sizeHint() const override
    {
        return {36., 36.};
    }
};

} // namespace

SidebarSpaceSelector::SidebarSpaceSelector()
{
    setScrollDirections(true, false);
    setElastic(false);

    setLayoutHints({
        .fillWidth = true,
        .preferredHeight = 56.
    });
}

void SidebarSpaceSelector::setSpaces(
    std::vector<Space> spaces)
{
    if (spaces == m_spaces)
        return;

    for (size_t i = 0; i < spaces.size(); ++i) {
        if (spaces[i].id.empty())
            throw std::invalid_argument("Empty space ID");

        for (size_t j = 0; j < i; ++j) {
            if (spaces[i].id == spaces[j].id)
                throw std::invalid_argument(
                    "Duplicate space ID");
        }
    }

    auto row = std::make_unique<Row>();
    row->setSpacing(6.);
    row->setMargins({0., 0., 0., 20.});

    std::vector<NavigationItem*> buttons;

    for (const auto& space : spaces) {
        auto* button = row->addChild<SpaceButton>(
            space.title,
            space.icon.empty() ? "folder" : space.icon);

        button->setPaletteOverride(space.palette);

        button->onActivated = [this, id = space.id] {
            if (id != m_current && onSpaceActivated)
                onSpaceActivated(id);
        };

        buttons.push_back(button);
    }

    setContentView(std::move(row));

    m_spaces = std::move(spaces);
    m_buttons = std::move(buttons);

    const auto current = m_current;

    m_current.clear();

    setCurrentSpace(current);
}

void SidebarSpaceSelector::setCurrentSpace(
    const std::string& id)
{
    if (!id.empty()) {
        const auto found = std::find_if(
            m_spaces.begin(), m_spaces.end(),
            [&](const Space& space) {
                return space.id == id;
            });

        if (found == m_spaces.end())
            return;
    }

    m_current = id;

    for (size_t i = 0; i < m_spaces.size(); ++i)
        m_buttons[i]->setSelected(
            m_spaces[i].id == m_current);

    requestPaint();
}

} // namespace nord::ui
