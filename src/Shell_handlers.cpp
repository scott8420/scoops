#include "Shell.hpp"
#include "AboutWindow.hpp"
#include "Registry.hpp"
#include "ShortcutsDialog.hpp"

// Shell_handlers.cpp -- HANDLERS. What a user action does.

namespace scoops {

void Shell::on_nav(const std::string& id) {
    if (m_stack.get_child_by_name(id)) m_stack.set_visible_child(id);   // sync_nav follows
}

void Shell::on_dump_registry() { registry::dump(); }

void Shell::on_shortcuts() {
    if (!m_shortcuts) m_shortcuts = std::make_unique<ShortcutsDialog>();
    m_shortcuts->show(*this);
}

void Shell::on_about() {
    if (!m_about) m_about = std::make_unique<AboutWindow>(*this);
    m_about->present();
}

}  // namespace scoops
