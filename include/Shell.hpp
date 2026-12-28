#pragma once
#include "widgets/Widgets.hpp"
#include "model/Look.hpp"
#include "model/Store.hpp"

#include <giomm/menu.h>
#include <gtkmm/applicationwindow.h>

#include <memory>
#include <string>
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
// Shell -- the app window, split across files by CATEGORY OF CODE (Cairn).
// Every method carries a `// category:` tag naming the file its body is in.
//
//   Zones    -- building the named regions          src/Shell_zones.cpp
//   Bindings -- what is wired to what               src/Shell_bindings.cpp
//   Handlers -- what a user action does (on_*)      src/Shell_handlers.cpp
//   Helpers  -- shared by the others                src/Shell_helpers.cpp
//   Glue     -- the ctor + build_ui()               src/Shell.cpp
//
// Finding things
//   "Where is the window built?"         -> Shell_zones.cpp   (build_shell)
//   "Where does the sidebar come from?"  -> model/Look.cpp    (scoops_nav)
//   "What changes the page's colour?"    -> Shell_helpers.cpp (sync_nav)
//   "Where do the stories come from?"    -> Shell_helpers.cpp (load_news)
// ─────────────────────────────────────────────────────────────────────────────
namespace scoops {

class AboutWindow;
class NewsPage;
class ShortcutsDialog;

class Shell : public Gtk::ApplicationWindow {
public:
    Shell();
    ~Shell() override;

    void build_ui();                             // category: glue

private:
    void build_shell();                          // category: zone: header, sidebar, stack
    void build_nav();                            // category: zone: the sidebar, from m_nav
    void build_pages();                          // category: zone: one page per sidebar item
    Gtk::Widget* build_empty_page(const model::look::NavEntry& e);  // category: zone: a page still to come
    Glib::RefPtr<Gio::Menu> build_menu();        // category: zone: the menu

    void bind_actions();                         // category: bindings

    void on_nav(const std::string& id);          // category: handler: a sidebar row -> its page
    void on_dump_registry();                     // category: handler
    void on_shortcuts();                         // category: handler
    void on_about();                             // category: handler

    void sync_nav();                             // category: helper: the page showing -> its row + the window's tint

    void load_news();                            // category: helper: the story file -> the cards

    // The sidebar as data. A row's index is its index here.
    const std::vector<model::look::NavEntry> m_nav = model::look::scoops_nav();
    bool        m_nav_painting = false;          // sync_nav is selecting a row: not a user choice
    std::string m_tint_class;                    // the .tint-* the window wears now

    widgets::Button     m_logo_button;           // opens About
    widgets::MenuButton m_menu_button;
    widgets::Box        m_body;
    widgets::Box        m_nav_pane;
    widgets::ListBox    m_nav_list;
    widgets::Stack      m_stack;
    NewsPage*           m_importance = nullptr;  // owned by m_stack

    std::unique_ptr<model::Store> m_store;       // this thread's connection

    std::unique_ptr<AboutWindow>     m_about;       // hide-on-close, built on first open
    std::unique_ptr<ShortcutsDialog> m_shortcuts;   // same
};

}  // namespace scoops
