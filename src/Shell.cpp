#include "Shell.hpp"
#include "AboutWindow.hpp"      // complete types for the unique_ptrs in ~Shell()
#include "ClaudeDialog.hpp"
#include "ColorsDialog.hpp"
#include "Log.hpp"
#include "NewsPage.hpp"
#include "Registry.hpp"
#include "ShortcutsDialog.hpp"

// Shell.cpp -- GLUE. See the index in Shell.hpp.

namespace scoops {

Shell::Shell()
    : m_logo_button("shell.logo_button"),
      m_menu_button("shell.menu_button"),
      m_body("shell.body", Gtk::Orientation::HORIZONTAL),
      m_nav_pane("shell.nav.pane", Gtk::Orientation::VERTICAL),
      m_nav_list("shell.nav.list"),
      m_stack("shell.stack") {
    set_name("shell.window");
}

Shell::~Shell() = default;

void Shell::build_ui() {
    build_shell();     // zone
    bind_actions();    // bindings
    sync_nav();        // helper: the first page's row and colour
    open_store();      // helper: settings, the story file
    apply_colors();    // helper: the page colors Scott chose
    show_news();       // helper: the last batch, at once (R6.1)
    fetch_if_due();    // helper: only if Scott turned that on
    if (auto lg = log::get(log::Area::Shell))
        lg->info("ready -- {} widget(s) registered", registry::size());
}

}  // namespace scoops
