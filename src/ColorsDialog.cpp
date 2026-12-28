#include "ColorsDialog.hpp"
#include "Registry.hpp"
#include "model/Tint.hpp"

#include <gtkmm/colordialog.h>
#include <gtkmm/headerbar.h>
#include <gtkmm/shortcut.h>
#include <gtkmm/shortcutaction.h>
#include <gtkmm/shortcutcontroller.h>
#include <gtkmm/shortcuttrigger.h>

#include <cctype>

namespace scoops {

namespace {
Gtk::Label* text(const std::string& words, const char* css) {
    auto* l = Gtk::make_managed<Gtk::Label>(words);
    l->add_css_class(css);
    l->set_xalign(0.0f);
    l->set_wrap(true);
    l->set_max_width_chars(56);
    return l;
}
std::string capital(std::string s) {
    if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
}  // namespace

ColorsDialog::ColorsDialog(const std::vector<model::look::NavEntry>& nav) {
    add_css_class("look");
    add_css_class("tint-slate");
    set_name("shell.colors");
    registry::add("shell.colors", this);
    set_title("Colors");
    set_resizable(false);
    set_hide_on_close(true);
    set_titlebar(*Gtk::make_managed<Gtk::HeaderBar>());
    m_page.set_margin(20);

    for (const auto& e : nav) {
        if (e.section) continue;
        auto& row = m_rows[e.id];
        auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 10);
        card->add_css_class("card");
        auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
        auto* name = text(e.title, "card-title");
        name->set_hexpand(true);
        top->append(*name);
        row.says = text("", "card-sub");
        top->append(*row.says);
        card->append(*top);

        auto* line = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        for (const auto& tint : model::look::tints()) {
            auto* b = Gtk::make_managed<Gtk::Button>();
            b->add_css_class("swatch");
            b->add_css_class("is-" + tint);
            b->set_tooltip_text(capital(tint));
            b->signal_clicked().connect([this, page = e.id, tint] { m_picked.emit(page, tint); });
            line->append(*b);
            row.swatches.emplace_back(tint, b);
        }
        card->append(*line);

        auto* own = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
        own->append(*text("Your own color", "scoop-text"));
        auto dialog = Gtk::ColorDialog::create();
        dialog->set_with_alpha(false);
        dialog->set_title("A color for " + e.title);
        row.own = Gtk::make_managed<Gtk::ColorDialogButton>(dialog);
        row.own->property_rgba().signal_changed().connect([this, page = e.id, button = row.own] {
            if (m_painting) return;
            const auto c = button->get_rgba();
            m_picked.emit(page, model::tint::hex({c.get_red(), c.get_green(), c.get_blue()}));
        });
        own->append(*row.own);
        card->append(*own);
        m_page.append(*card);
    }
    m_page.append(*text("A color too light for white text is darkened until it reads well. The gauge, disputed "
                        "and source marks keep their colors.", "card-sub"));
    m_start.add_css_class("ghost");
    m_start.set_halign(Gtk::Align::START);
    m_start.signal_clicked().connect([this] { m_reset.emit(); });
    m_page.append(m_start);
    set_child(m_page);

    // The main window's undo, by its own keys (the owner puts "win" in here).
    auto keys = Gtk::ShortcutController::create();
    for (const auto& [key, action] : {std::pair{"<Ctrl>z", "win.undo"}, std::pair{"<Ctrl><Shift>z", "win.redo"},
                                      std::pair{"<Ctrl>y", "win.redo"}})
        keys->add_shortcut(Gtk::Shortcut::create(Gtk::ShortcutTrigger::parse_string(key),
                                                 Gtk::NamedAction::create(action)));
    add_controller(keys);
}

ColorsDialog::~ColorsDialog() { registry::remove(this); }

void ColorsDialog::show_colors(const std::map<std::string, std::string>& by_page, bool changed) {
    m_painting = true;
    for (const auto& [page, value] : by_page) {
        const auto it = m_rows.find(page);
        if (it == m_rows.end()) continue;
        auto& row = it->second;
        const auto own = model::tint::parse(value);
        for (auto& [tint, button] : row.swatches) {
            const bool chosen = tint == value;
            button->set_label(chosen ? "\u2713" : "");
            if (chosen) button->add_css_class("chosen"); else button->remove_css_class("chosen");
        }
        row.says->set_text(own ? "Your own" : capital(value));
        Gdk::RGBA c;
        if (own) c.set_rgba(static_cast<float>(own->r), static_cast<float>(own->g), static_cast<float>(own->b));
        else     c.set("#ffffff");
        row.own->set_rgba(c);
    }
    m_start.set_sensitive(changed);
    m_painting = false;
}

}  // namespace scoops
