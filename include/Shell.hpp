#pragma once
#include "widgets/Widgets.hpp"
#include "model/Look.hpp"
#include "model/Settings.hpp"
#include "model/Store.hpp"
#include "Details.hpp"
#include "Fetcher.hpp"
#include "Learning.hpp"

#include <giomm/menu.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/label.h>
#include <gtkmm/revealer.h>
#include <sigc++/connection.h>

#include <map>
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
//   "Where do the stories come from?"    -> Shell_helpers.cpp (show_news)
//   "Who picks My interests?"            -> model/Order.cpp   (interests)
//   "What happens to a comment?"         -> Learning.cpp      (comment)
//   "Who fetches them?"                  -> Fetcher.cpp       (fetch)
// ─────────────────────────────────────────────────────────────────────────────
namespace scoops {

class AboutWindow;
class ClaudeDialog;
class ColorsDialog;
class LearnedPage;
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
    Glib::RefPtr<Gio::Menu> build_menu();        // category: zone: the menu

    void bind_actions();                         // category: bindings

    void on_nav(const std::string& id);          // category: handler: a sidebar row -> its page
    void on_dump_registry();                     // category: handler
    void on_shortcuts();                         // category: handler
    void on_about();                             // category: handler
    void on_claude();                            // category: handler: key, model, cost
    void on_colors();                            // category: handler: the page colors
    void on_refresh();                           // category: handler
    void on_fetched(const Fetcher::Outcome& o);  // category: handler
    void on_opposing();                          // category: handler: the filter, on or off
    void on_undo();                              // category: handler: typing first, then choices
    void on_redo();                              // category: handler
    void on_learned();                           // category: handler: a choice was made or taken back
    void on_settings(const model::Settings& s);  // category: handler

    void apply_colors();                         // category: helper: Scott's colors -> the window and the dialog
    std::string page_color(const std::string& id) const;  // category: helper
    void sync_nav();                             // category: helper: the page showing -> its row + the window's tint

    void open_store();                           // category: helper: settings and the story file
    void show_news();                            // category: helper: the last batch -> the cards
    void show_cards();                           // category: helper: both pages, chosen and ordered
    std::vector<model::Scoop> passing() const;   // category: helper: all, or the opposing ones
    std::vector<std::int64_t> passing_ids() const;  // category: helper
    void set_status(const std::string& s);       // category: helper: the line on both news pages
    void notice(const std::string& s);           // category: helper: a passing line under any page
    bool typing(const char* action);             // category: helper: undo inside a text box
    void show_cost();                            // category: helper: on the page and in the dialog
    void start_fetch();                          // category: helper
    bool fetch_if_due();                         // category: helper: at launch, then every few minutes
    model::Store::Spent spent() const;           // category: helper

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
    NewsPage*           m_importance = nullptr;  // these three owned by m_stack
    NewsPage*           m_interests = nullptr;
    LearnedPage*        m_learned = nullptr;
    Gtk::Revealer       m_notice_box;
    Gtk::Label          m_notice;
    sigc::connection    m_notice_timer;

    std::unique_ptr<model::Store> m_store;       // this thread's connection
    std::unique_ptr<Learning>     m_learning;    // uses m_store
    std::unique_ptr<Details>      m_details;     // Tell me more; uses m_store
    std::map<std::string, std::string> m_colors; // by page: only those Scott changed
    std::vector<model::Scoop> m_scoops;          // the batch showing, all of it
    bool                      m_opposing = false;   // only stories whose gauge reads Opposes
    std::vector<std::string>  m_hidden;          // what the cards were last drawn with: hidden subjects,
    std::vector<std::int64_t> m_passing;         // and the stories let through
    std::int64_t    m_last_batch = 0;            // when; 0 = none yet
    std::int64_t    m_last_try = 0;
    std::string     m_batch_words;               // who wrote it, how many were dropped
    model::Settings m_settings;
    std::unique_ptr<ClaudeDialog> m_claude;      // hide-on-close, built on first open

    std::unique_ptr<ColorsDialog>    m_colors_dialog;   // same
    std::unique_ptr<AboutWindow>     m_about;       // hide-on-close, built on first open
    std::unique_ptr<ShortcutsDialog> m_shortcuts;   // same

    std::unique_ptr<Fetcher> m_fetcher;          // last, so it stops before anything it reports to goes
};

}  // namespace scoops
