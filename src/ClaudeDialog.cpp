#include "ClaudeDialog.hpp"
#include "Keyring.hpp"
#include "Registry.hpp"
#include "model/Usage.hpp"

#include <gtkmm/headerbar.h>
#include <gtkmm/stringlist.h>

#include <algorithm>
#include <cctype>

namespace scoops {

ClaudeDialog::ClaudeDialog() {
    add_css_class("look");
    add_css_class("tint-indigo");
    set_name("shell.claude");
    registry::add("shell.claude", this);
    set_title("Claude and cost");
    set_resizable(false);
    set_default_size(480, -1);
    set_hide_on_close(true);
    set_titlebar(*Gtk::make_managed<Gtk::HeaderBar>());

    m_page.set_margin(20);
    const auto text = [](const std::string& words, const char* css) {
        auto* l = Gtk::make_managed<Gtk::Label>(words);
        l->add_css_class(css);
        l->set_xalign(0.0f);
        l->set_wrap(true);
        l->set_max_width_chars(52);
        return l;
    };
    const auto card = [this] {
        auto* c = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
        c->add_css_class("card");
        m_page.append(*c);
        return c;
    };

    auto* key = card();
    key->append(*text("Your Claude API key", "card-title"));
    key->append(*text("It is kept in the GNOME keyring and nowhere else.", "card-sub"));
    auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    m_key.set_hexpand(true);
    m_key.set_show_peek_icon(true);
    m_key.property_placeholder_text() = "Paste the key here";
    m_key.property_activates_default() = true;               // Enter saves
    m_save.add_css_class("act");
    m_save.signal_clicked().connect(sigc::mem_fun(*this, &ClaudeDialog::on_save_key));
    m_remove.add_css_class("ghost");
    m_remove.signal_clicked().connect(sigc::mem_fun(*this, &ClaudeDialog::on_remove_key));
    row->append(m_key);
    row->append(m_save);
    row->append(m_remove);
    key->append(*row);
    m_key_state.set_xalign(0.0f);
    m_key_state.set_wrap(true);
    m_key_state.set_max_width_chars(52);
    key->append(m_key_state);

    auto* news = card();
    news->append(*text("Models and fetching", "card-title"));
    std::vector<Glib::ustring> names;
    for (const auto& m : model::models()) names.emplace_back(m.name);
    const auto pick = [&](const char* what, Gtk::DropDown& from) {
        auto* line = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
        auto* label = text(what, "scoop-text");
        label->set_hexpand(true);
        line->append(*label);
        from.set_model(Gtk::StringList::create(names));
        from.property_selected().signal_changed().connect(sigc::mem_fun(*this, &ClaudeDialog::on_choice));
        line->append(from);
        news->append(*line);
    };
    pick("Model that writes the news", m_model);
    pick("Model that reads your comments", m_reader);
    pick("Model that reads the gauge", m_gauge);
    auto* by_itself = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    auto* auto_label = text("Fetch by itself, at most every 4 hours", "scoop-text");
    auto_label->set_hexpand(true);
    by_itself->append(*auto_label);
    m_auto.set_valign(Gtk::Align::CENTER);
    m_auto.property_active().signal_changed().connect(sigc::mem_fun(*this, &ClaudeDialog::on_choice));
    by_itself->append(m_auto);
    news->append(*by_itself);
    news->append(*text("Off until you turn it on, because every fetch costs money. It starts after the "
                       "first fetch you make yourself.", "card-sub"));

    auto* cost = card();
    cost->append(*text("Cost so far", "card-title"));
    m_cost.set_xalign(0.0f);
    cost->append(m_cost);
    cost->append(*text("Estimates from the prices of 2026-12-28. The real bill is on platform.claude.com, "
                       "apart from any Claude subscription.", "card-sub"));
    set_default_widget(m_save);
    set_child(m_page);
}

ClaudeDialog::~ClaudeDialog() { registry::remove(this); }

void ClaudeDialog::show(Gtk::Window& parent, const model::Settings& s, const model::Store::Spent& spent) {
    m_painting = true;
    m_settings = s;
    const auto& all = model::models();
    for (guint i = 0; i < all.size(); ++i) {
        if (all[i].id == s.news_model)   m_model.set_selected(i);
        if (all[i].id == s.reader_model) m_reader.set_selected(i);
        if (all[i].id == s.gauge_model)  m_gauge.set_selected(i);
    }
    m_auto.set_active(s.auto_fetch);
    m_painting = false;
    show_cost(spent);
    m_key.set_text("");
    ask_keyring();
    set_transient_for(parent);
    present();
}

void ClaudeDialog::show_cost(const model::Store::Spent& spent) {
    m_cost.set_text("Last fetch: about " + model::money(spent.last) +
                    "\nThis month: about " + model::money(spent.month) +
                    "\nAll time: about " + model::money(spent.all));
}

void ClaudeDialog::on_choice() {
    if (m_painting) return;
    const auto& all = model::models();
    if (const auto i = m_model.get_selected(); i < all.size()) m_settings.news_model = all[i].id;
    if (const auto i = m_reader.get_selected(); i < all.size()) m_settings.reader_model = all[i].id;
    if (const auto i = m_gauge.get_selected(); i < all.size()) m_settings.gauge_model = all[i].id;
    m_settings.auto_fetch = m_auto.get_active();
    m_changed.emit(m_settings);
}

void ClaudeDialog::on_save_key() {
    std::string key = m_key.get_text();
    const auto space = [](unsigned char c) { return std::isspace(c) != 0; };
    key.erase(key.begin(), std::find_if_not(key.begin(), key.end(), space));
    while (!key.empty() && space(static_cast<unsigned char>(key.back()))) key.pop_back();
    if (key.empty()) { m_key_state.set_text("Paste a key first."); return; }
    if (std::any_of(key.begin(), key.end(), [](unsigned char c) { return c <= 0x20 || c >= 0x7f; })) {
        m_key_state.set_text("That does not look like a key: it has spaces or odd characters in it.");
        return;
    }
    m_save.set_sensitive(false);
    m_key_state.set_text("Saving\u2026");
    keyring::store(key, sigc::track_object([this](const std::string& why) {
        m_save.set_sensitive(true);
        if (!why.empty()) { m_key_state.set_text("The key was not saved: " + why + "."); return; }
        m_key.set_text("");
        ask_keyring();
    }, *this));
}

void ClaudeDialog::on_remove_key() {
    keyring::clear(sigc::track_object([this](const std::string& why) {
        if (!why.empty()) { m_key_state.set_text("The key was not removed: " + why + "."); return; }
        ask_keyring();
    }, *this));
}

void ClaudeDialog::ask_keyring() {
    m_remove.set_sensitive(false);
    keyring::has_key(sigc::track_object([this](bool saved, const std::string& why) {
        m_remove.set_sensitive(saved);
        m_key_state.set_text(!why.empty() ? "The keyring did not answer: " + why + "."
                             : saved      ? "A key is saved. Pasting a new one replaces it."
                                          : "No key is saved yet.");
    }, *this));
}

}  // namespace scoops
