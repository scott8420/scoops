#include "NewsPage.hpp"
#include "ScoopCard.hpp"

#include <glibmm/main.h>

#include <algorithm>
#include <ctime>

namespace scoops {

NewsPage::NewsPage(const std::string& id, const std::string& title, const std::string& sub) {
    set_name("news." + id);
    set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    m_column.add_css_class("news-column");

    auto line = [this](Gtk::Label& l, const char* css) {
        l.add_css_class(css);
        l.set_xalign(0.0f);
        l.set_wrap(true);
        m_column.append(l);
    };
    auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    auto* name = Gtk::make_managed<Gtk::Label>(title);
    name->add_css_class("hero-title");
    name->set_xalign(0.0f);
    name->set_hexpand(true);
    top->append(*name);
    top->append(m_spinner);
    m_opposing.add_css_class("ghost");
    m_opposing.set_valign(Gtk::Align::CENTER);
    m_opposing.set_action_name("win.opposing");
    set_opposing(false);
    top->append(m_opposing);
    m_refresh.add_css_class("act");
    m_refresh.set_valign(Gtk::Align::CENTER);
    m_refresh.set_action_name("win.refresh");
    m_refresh.set_tooltip_text("Fetch the news now (Ctrl+R). Each fetch costs money.");
    top->append(m_refresh);
    m_column.append(*top);
    line(*Gtk::make_managed<Gtk::Label>(sub), "hero-sub");
    line(m_fetched, "dim");
    m_fetched.set_visible(false);
    line(m_status, "news-status");
    m_status.set_visible(false);
    m_column.append(m_list);
    line(m_empty, "dim");
    m_empty.set_visible(false);
    set_child(m_clamp);

    Glib::signal_timeout().connect_seconds(sigc::mem_fun(*this, &NewsPage::tick), 60);
}

void NewsPage::show_scoops(const std::vector<model::Scoop>& scoops, Learning& learning, Details& details) {
    auto old = std::move(m_cards);
    m_cards.clear();
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    for (const auto& s : scoops) {
        const auto had = std::find_if(old.begin(), old.end(), [&](auto* c) { return c->scoop_id() == s.id; });
        ScoopCard* card = nullptr;
        if (had != old.end()) {
            card = *had;
            old.erase(had);
        } else {
            card = Gtk::make_managed<ScoopCard>(s, learning, details, now);
            m_list.append(*card);
        }
        if (m_cards.empty()) m_list.reorder_child_at_start(*card);
        else                 m_list.reorder_child_after(*card, *m_cards.back());
        m_cards.push_back(card);
    }
    for (auto* c : old) m_list.remove(*c);                // managed: removed is deleted
}

void NewsPage::set_empty(const std::string& plain_sentence) {
    m_empty.set_text(plain_sentence);
    m_empty.set_visible(m_cards.empty() && !plain_sentence.empty());
}

void NewsPage::refresh_choices() {
    for (auto* c : m_cards) c->refresh_choices();
}

void NewsPage::set_status(const std::string& plain_sentence) {
    m_status.set_text(plain_sentence);
    m_status.set_visible(!plain_sentence.empty());
}

void NewsPage::set_opposing(bool only) {
    m_opposing.set_label(only ? "Show all" : "Opposing");
    m_opposing.set_tooltip_text(only ? "Show every story again (Ctrl+O)"
                                     : "Only the stories that go against your views (Ctrl+O)");
    if (only) m_opposing.add_css_class("lit"); else m_opposing.remove_css_class("lit");
}

void NewsPage::set_busy(bool busy) {
    m_spinner.set_spinning(busy);
    m_refresh.set_label(busy ? "Fetching\u2026" : "Refresh");
}

void NewsPage::set_fetched(std::int64_t time, const std::string& rest) {
    m_fetched_at = time;
    m_fetched_rest = rest;
    m_fetched.set_visible(time > 0);
    show_age();
}

void NewsPage::show_age() {
    if (m_fetched_at > 0)
        m_fetched.set_text("Fetched " + model::ago(static_cast<std::int64_t>(std::time(nullptr)), m_fetched_at) +
                           m_fetched_rest);
}

bool NewsPage::tick() {
    show_age();
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    for (auto* c : m_cards) c->refresh_times(now);
    return true;
}

}  // namespace scoops
