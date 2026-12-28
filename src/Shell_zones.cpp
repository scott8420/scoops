#include "Shell.hpp"
#include "Log.hpp"
#include "NewsPage.hpp"

#include <gtkmm/headerbar.h>
#include <gtkmm/listboxrow.h>

// Shell_zones.cpp -- ZONES. Building the named regions.

namespace scoops {

void Shell::build_shell() {  // zone: header, sidebar, stack
    set_title("Scoops");
    set_default_size(980, 720);
    add_css_class("look");   // the whole skin hangs off window.look

    auto header = Gtk::make_managed<Gtk::HeaderBar>();
    m_logo_button.set_icon_name("scoops-logo-symbolic");   // out of the binary
    m_logo_button.set_has_frame(false);
    m_logo_button.set_tooltip_text("About Scoops");
    m_logo_button.set_action_name("win.about");
    header->pack_start(m_logo_button);
    m_menu_button.set_icon_name("open-menu-symbolic");
    m_menu_button.set_tooltip_text("Menu");
    m_menu_button.set_menu_model(build_menu());
    header->pack_end(m_menu_button);
    set_titlebar(*header);

    m_stack.set_expand(true);
    m_stack.set_transition_type(Gtk::StackTransitionType::CROSSFADE);
    build_pages();
    build_nav();
    m_body.append(m_nav_pane);
    m_body.append(m_stack);
    set_child(m_body);
}

void Shell::build_nav() {  // zone: the sidebar, from m_nav
    if (auto lg = log::get(log::Area::Shell))
        for (const auto& p : model::look::lint(m_nav)) lg->warn("nav: {}", p);

    m_nav_pane.add_css_class("sidebar-pane");
    m_nav_pane.set_size_request(210, -1);
    auto brand = Gtk::make_managed<Gtk::Label>("Scoops");
    brand->add_css_class("sidebar-brand");
    brand->set_xalign(0.0f);
    m_nav_pane.append(*brand);

    m_nav_list.set_selection_mode(Gtk::SelectionMode::SINGLE);
    m_nav_list.set_vexpand(true);
    for (const auto& e : m_nav) {
        auto row = Gtk::make_managed<Gtk::ListBoxRow>();
        auto label = Gtk::make_managed<Gtk::Label>(e.title);
        label->set_xalign(0.0f);
        if (e.section) {
            label->add_css_class("sidebar-section");
            row->set_child(*label);
            row->set_selectable(false);
            row->set_activatable(false);
            row->set_focusable(false);
            row->add_css_class("section-row");
        } else {
            auto box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
            auto icon = Gtk::make_managed<Gtk::Image>();
            icon->set_from_icon_name(e.icon);
            box->append(*icon);
            box->append(*label);
            row->set_child(*box);
        }
        m_nav_list.append(*row);
    }
    m_nav_list.signal_row_selected().connect([this](Gtk::ListBoxRow* row) {
        if (m_nav_painting || !row) return;
        const auto i = static_cast<std::size_t>(row->get_index());
        if (i < m_nav.size() && !m_nav[i].section) on_nav(m_nav[i].id);
    });
    m_nav_pane.append(m_nav_list);
    m_stack.property_visible_child_name().signal_changed().connect([this] { sync_nav(); });
}

// One page per sidebar item. Importance has its cards; the other two still say
// only what will be there (s004).
void Shell::build_pages() {  // zone
    for (const auto& e : m_nav) {
        if (e.section) continue;
        if (e.id == "importance") {
            m_importance = Gtk::make_managed<NewsPage>(e.id, e.title, e.sub);
            m_stack.add(*m_importance, e.id, e.title);
        } else {
            m_stack.add(*build_empty_page(e), e.id, e.title);
        }
    }
}

Gtk::Widget* Shell::build_empty_page(const model::look::NavEntry& e) {  // zone
    auto page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
    page->set_valign(Gtk::Align::CENTER);
    page->set_halign(Gtk::Align::CENTER);
    page->set_margin(32);

    auto logo = Gtk::make_managed<Gtk::Image>();
    logo->set_from_icon_name("scoops-logo-symbolic");
    logo->set_pixel_size(96);
    page->append(*logo);

    auto title = Gtk::make_managed<Gtk::Label>(e.title);
    title->add_css_class("hero-title");
    page->append(*title);

    auto sub = Gtk::make_managed<Gtk::Label>(e.sub);
    sub->add_css_class("hero-sub");
    sub->set_wrap(true);
    sub->set_justify(Gtk::Justification::CENTER);
    sub->set_max_width_chars(48);
    page->append(*sub);

    auto empty = Gtk::make_managed<Gtk::Label>("Nothing here yet.");
    empty->add_css_class("dim");
    page->append(*empty);
    return page;
}

Glib::RefPtr<Gio::Menu> Shell::build_menu() {  // zone
    auto menu = Gio::Menu::create();
    auto news = Gio::Menu::create();
    news->append("Refresh", "win.refresh");
    news->append("Claude and cost\u2026", "win.claude");
    menu->append_section("", news);
    auto help = Gio::Menu::create();
    help->append("Keyboard shortcuts", "win.shortcuts");
    help->append("About Scoops", "win.about");
    menu->append_section("", help);
    auto quit = Gio::Menu::create();
    quit->append("Quit", "win.quit");
    menu->append_section("", quit);
    return menu;
}

}  // namespace scoops
