#include "Shell.hpp"

// Shell_helpers.cpp -- HELPERS. Shared by the zones and handlers.

namespace scoops {

// The page showing decides the selected row and the window's colour, whichever
// way the page was reached.
void Shell::sync_nav() {
    const std::string page = m_stack.get_visible_child_name();
    for (std::size_t i = 0; i < m_nav.size(); ++i) {
        if (m_nav[i].section || m_nav[i].id != page) continue;
        m_nav_painting = true;
        if (auto* row = m_nav_list.get_row_at_index(static_cast<int>(i))) m_nav_list.select_row(*row);
        m_nav_painting = false;
        const std::string tint = "tint-" + m_nav[i].tint;
        if (tint == m_tint_class) return;
        if (!m_tint_class.empty()) remove_css_class(m_tint_class);
        add_css_class(tint);
        m_tint_class = tint;
        return;
    }
}

}  // namespace scoops
