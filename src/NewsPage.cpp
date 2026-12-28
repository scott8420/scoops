#include "NewsPage.hpp"
#include "ScoopCard.hpp"

#include <glibmm/main.h>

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
    line(*Gtk::make_managed<Gtk::Label>(title), "hero-title");
    line(*Gtk::make_managed<Gtk::Label>(sub), "hero-sub");
    line(m_status, "news-status");
    m_status.set_visible(false);
    m_column.append(m_list);
    set_child(m_clamp);

    Glib::signal_timeout().connect_seconds(sigc::mem_fun(*this, &NewsPage::tick), 60);
}

void NewsPage::show_scoops(const std::vector<model::Scoop>& scoops) {
    for (auto* c : m_cards) m_list.remove(*c);            // managed: removed is deleted
    m_cards.clear();
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    for (const auto& s : scoops) {
        auto* card = Gtk::make_managed<ScoopCard>(s, now);
        m_list.append(*card);
        m_cards.push_back(card);
    }
}

void NewsPage::set_status(const std::string& plain_sentence) {
    m_status.set_text(plain_sentence);
    m_status.set_visible(!plain_sentence.empty());
}

bool NewsPage::tick() {
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    for (auto* c : m_cards) c->refresh_times(now);
    return true;
}

}  // namespace scoops
