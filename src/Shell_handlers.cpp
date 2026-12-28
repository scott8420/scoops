#include "Shell.hpp"
#include "AboutWindow.hpp"
#include "ClaudeDialog.hpp"
#include "ColorsDialog.hpp"
#include "Log.hpp"
#include "LearnedPage.hpp"
#include "NewsPage.hpp"
#include "Registry.hpp"
#include "ShortcutsDialog.hpp"

#include <glibmm/miscutils.h>

#include <filesystem>

// Shell_handlers.cpp -- HANDLERS. What a user action does.

namespace scoops {

void Shell::on_nav(const std::string& id) {
    if (id == "interests") show_cards();         // in order of what Scott likes by now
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

void Shell::on_colors() {
    if (!m_learning) return;
    if (!m_colors_dialog) {
        m_colors_dialog = std::make_unique<ColorsDialog>(m_nav);
        m_colors_dialog->insert_action_group("win", Glib::RefPtr<Gio::ActionGroup>(
            Glib::wrap(G_ACTION_GROUP(g_object_ref(gobj())))));          // Ctrl+Z works there too
        m_colors_dialog->signal_picked().connect([this](const std::string& page, const std::string& value) {
            on_nav(page);                                                // so the change is seen
            bool start = false;
            for (const auto& e : m_nav) start = start || (e.id == page && e.tint == value);
            m_learning->color(page, start ? "" : value);
        });
        m_colors_dialog->signal_reset().connect([this] { m_learning->starting_colors(); });
    }
    apply_colors();
    m_colors_dialog->set_transient_for(*this);
    m_colors_dialog->present();
}

void Shell::on_settings(const model::Settings& s) {
    m_settings = s;
    if (m_learning) m_learning->set_models(s.reader_model, s.gauge_model);
    const auto file = std::filesystem::path(Glib::get_user_config_dir()) / "scoops" / "settings.json";
    if (const auto why = model::save_settings(file, s); !why.empty()) {
        if (auto lg = log::get(log::Area::App)) lg->error("settings: {}", why);
        notice("Your choice was not saved: " + why + ".");
    }
}

void Shell::on_opposing() {
    m_opposing = !m_opposing;
    for (auto* p : {m_importance, m_interests}) p->set_opposing(m_opposing);
    show_cards();
}

void Shell::on_undo() {
    if (!typing("text.undo") && m_learning) m_learning->undo();
}

void Shell::on_redo() {
    if (!typing("text.redo") && m_learning) m_learning->redo();
}

// The cards stay where they are, so nothing jumps from under the pointer; My
// interests is put in its new order the next time it is opened. A subject
// hidden or shown again goes or comes at once, and so does a story whose gauge
// moves while only the opposing ones show.
void Shell::on_learned() {
    for (auto* p : {m_importance, m_interests}) p->refresh_choices();
    if (model::hidden_subjects(m_learning->notes()) != m_hidden || passing_ids() != m_passing) show_cards();
    m_learned->refresh();
    if (model::page_colors(m_learning->notes()) != m_colors) apply_colors();
}

void Shell::on_refresh() { start_fetch(); }

// The cards on screen change only when there is a new batch. After trouble they
// stay, under one plain message (R6.4).
void Shell::on_fetched(const Fetcher::Outcome& o) {
    for (auto* p : {m_importance, m_interests}) p->set_busy(false);
    set_status("");
    if (o.ok) show_news();
    else set_status(o.trouble + (m_last_batch > 0 ? " The last news stays below." : ""));
    show_cost();         // trouble can cost money too
    if (o.needs_key) on_claude();
}

}  // namespace scoops
