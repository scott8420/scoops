#include "Shell.hpp"
#include "AboutWindow.hpp"
#include "ClaudeDialog.hpp"
#include "Log.hpp"
#include "NewsPage.hpp"
#include "Registry.hpp"
#include "ShortcutsDialog.hpp"

#include <glibmm/miscutils.h>

#include <filesystem>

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

void Shell::on_claude() {
    if (!m_claude) {
        m_claude = std::make_unique<ClaudeDialog>();
        m_claude->signal_changed().connect(sigc::mem_fun(*this, &Shell::on_settings));
    }
    m_claude->show(*this, m_settings, spent());
}

void Shell::on_settings(const model::Settings& s) {
    m_settings = s;
    const auto file = std::filesystem::path(Glib::get_user_config_dir()) / "scoops" / "settings.json";
    if (const auto why = model::save_settings(file, s); !why.empty()) {
        if (auto lg = log::get(log::Area::App)) lg->error("settings: {}", why);
        m_importance->set_status("Your choice was not saved: " + why + ".");
    }
}

void Shell::on_refresh() { start_fetch(); }

// The cards on screen change only when there is a new batch. After trouble they
// stay, under one plain message (R6.4).
void Shell::on_fetched(const Fetcher::Outcome& o) {
    m_importance->set_busy(false);
    m_importance->set_status("");
    if (o.ok) show_news();
    else m_importance->set_status(o.trouble + (m_last_batch > 0 ? " The last news stays below." : ""));
    show_cost();         // trouble can cost money too
    if (o.needs_key) on_claude();
}

}  // namespace scoops
