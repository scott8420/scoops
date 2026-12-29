#include "Shell.hpp"
#include "ClaudeDialog.hpp"
#include "ColorsDialog.hpp"
#include "Log.hpp"
#include "Look.hpp"
#include "LearnedPage.hpp"
#include "NewsPage.hpp"
#include "model/Order.hpp"
#include "model/Tint.hpp"

#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <gtkmm/editable.h>

#include <ctime>
#include <filesystem>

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
        const std::string tint = model::tint::css_class(page, page_color(page));
        if (tint == m_tint_class) return;
        if (!m_tint_class.empty()) remove_css_class(m_tint_class);
        add_css_class(tint);
        m_tint_class = tint;
        return;
    }
}

std::string Shell::page_color(const std::string& id) const {
    if (const auto it = m_colors.find(id); it != m_colors.end() && model::tint::is_color(it->second)) return it->second;
    for (const auto& e : m_nav) if (e.id == id) return e.tint;
    return m_nav.back().tint;
}

void Shell::apply_colors() {
    if (m_learning) m_colors = model::page_colors(m_learning->notes());
    look::own_colors(m_colors);
    sync_nav();
    if (!m_colors_dialog) return;
    std::map<std::string, std::string> all;
    for (const auto& e : m_nav) if (!e.section) all[e.id] = page_color(e.id);
    m_colors_dialog->show_colors(all, !m_colors.empty());
}

void Shell::open_store() {
    m_settings = model::load_settings(std::filesystem::path(Glib::get_user_config_dir()) / "scoops" /
                                      "settings.json");
    const auto file = std::filesystem::path(Glib::get_user_data_dir()) / "scoops" / "scoops.db";
    m_fetcher = std::make_unique<Fetcher>(file);
    m_fetcher->signal_progress().connect([this](const std::string& doing) {
        set_status(doing + "\u2026");
    });
    m_fetcher->signal_done().connect(sigc::mem_fun(*this, &Shell::on_fetched));
    Glib::signal_timeout().connect_seconds(sigc::mem_fun(*this, &Shell::fetch_if_due), 300);

    auto store = model::Store::open(file);
    if (store) {
        m_store = std::move(*store);
        m_learning = std::make_unique<Learning>(*m_store);
        m_learning->set_models(m_settings.reader_model, m_settings.gauge_model);
        m_learning->signal_changed().connect(sigc::mem_fun(*this, &Shell::on_learned));
        m_learning->signal_say().connect(sigc::mem_fun(*this, &Shell::notice));
        m_learning->signal_needs_key().connect(sigc::mem_fun(*this, &Shell::on_claude));
        m_learning->signal_spent().connect(sigc::mem_fun(*this, &Shell::show_cost));
        m_learned->set_learning(*m_learning);
        m_details = std::make_unique<Details>(file, *m_store);
        m_details->set_asking([this] {
            return Fetcher::Job{m_settings.news_model, model::tone_notes(m_learning->notes(), *m_store)};
        });
        m_details->signal_changed().connect([this] {
            for (auto* p : {m_importance, m_interests}) p->refresh_choices();
        });
        m_details->signal_needs_key().connect(sigc::mem_fun(*this, &Shell::on_claude));
        m_details->signal_spent().connect(sigc::mem_fun(*this, &Shell::show_cost));
    } else {
        if (auto lg = log::get(log::Area::Store)) lg->error("open: {}", store.error());
        set_status("Scoops could not open its story file: " + store.error() + ".");
    }
}

void Shell::show_news() {
    if (!m_store) return;
    const auto batch = m_store->last_batch();
    if (!batch) {
        if (auto lg = log::get(log::Area::Store)) lg->error("read: {}", batch.error());
        set_status("Scoops could not read its stories: " + batch.error() + ".");
        return;
    }
    if (!*batch) {
        set_status("No news yet. Press Refresh to fetch some.");
        return;
    }
    const auto& b = **batch;
    m_last_batch = b.fetched;
    m_scoops = b.scoops;
    m_learning->set_scoops(m_scoops);
    show_cards();
    m_batch_words = " by " + model::model_name(b.model) + ".";
    if (b.dropped > 0)
        m_batch_words += " " + std::to_string(b.dropped) + (b.dropped == 1 ? " story" : " stories") +
                         " did not pass the checks.";
    show_cost();
    if (auto lg = log::get(log::Area::Store))
        lg->info("showing batch {}: {} scoop(s) stored", b.id, b.scoops.size());
}

// The filter works on the whole batch, before either order picks its ten, so an
// opposing story further down can still be found.
std::vector<model::Scoop> Shell::passing() const {
    if (!m_opposing || !m_learning) return m_scoops;
    std::vector<model::Scoop> out;
    for (const auto& s : m_scoops)
        if (model::opposes(m_learning->gauge(s.id).score)) out.push_back(s);
    return out;
}

std::vector<std::int64_t> Shell::passing_ids() const {
    std::vector<std::int64_t> out;
    for (const auto& s : passing()) out.push_back(s.id);
    return out;
}

void Shell::show_cards() {
    if (!m_learning) return;
    const auto scoops = passing();
    m_passing = passing_ids();
    m_importance->show_scoops(model::order::importance(scoops), *m_learning, *m_details);
    std::vector<model::order::Interest> likes;
    for (const auto& w : model::weights(m_learning->notes()))
        if (w.axis == model::Axis::Interest) likes.push_back({w.subject, w.value});
    m_hidden = model::hidden_subjects(m_learning->notes());
    m_interests->show_scoops(model::order::interests(scoops, likes, m_hidden), *m_learning, *m_details);
    for (auto* p : {m_importance, m_interests}) {
        p->set_empty(!m_scoops.empty() && m_opposing ? "No story here reads Opposes."
                     : !m_scoops.empty()             ? "Every story today is on a subject you are not interested in."
                                                     : "");
        p->refresh_choices();
    }
}

void Shell::set_status(const std::string& s) {
    for (auto* p : {m_importance, m_interests}) p->set_status(s);
}

void Shell::notice(const std::string& s) {
    m_notice.set_text(s);
    m_notice_box.set_reveal_child(true);
    m_notice_timer.disconnect();
    m_notice_timer = Glib::signal_timeout().connect_seconds([this] {
        m_notice_box.set_reveal_child(false);
        return false;
    }, 7);
}

// In a box with words in it, Ctrl+Z is about the typing.
bool Shell::typing(const char* action) {
    auto* in = dynamic_cast<Gtk::Editable*>(get_focus());
    if (!in || in->get_text().empty()) return false;
    get_focus()->activate_action(action);
    return true;
}

void Shell::show_cost() {
    const auto cost = spent();
    if (m_claude) m_claude->show_cost(cost);
    for (auto* p : {m_importance, m_interests})
        p->set_fetched(m_last_batch, m_batch_words + " Last fetch about " + model::money(cost.last) +
                                         ", this month about " + model::money(cost.month) + ".");
}

void Shell::start_fetch() {
    std::vector<model::AvoidWording> avoid;                  // the only thing it learns of Scott
    if (m_learning) avoid = model::tone_notes(m_learning->notes(), *m_store);
    if (!m_fetcher->start({m_settings.news_model, std::move(avoid)})) return;    // one at a time
    m_last_try = std::time(nullptr);
    for (auto* p : {m_importance, m_interests}) p->set_busy(true);
}

bool Shell::fetch_if_due() {
    if (m_store && model::fetch_due(m_settings, std::time(nullptr), m_last_batch, m_last_try)) start_fetch();
    return true;                                             // keep asking
}

model::Store::Spent Shell::spent() const {
    if (!m_store) return {};
    const auto t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    tm.tm_mday = 1;
    tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    return m_store->spent(std::mktime(&tm)).value_or(model::Store::Spent{});
}

}  // namespace scoops
