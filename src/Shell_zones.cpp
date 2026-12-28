#include "Shell.hpp"
#include "Log.hpp"
#include "LearnedPage.hpp"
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
    auto* main = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
    main->append(m_stack);
    m_notice.add_css_class("news-status");      // one passing line under any page
    m_notice.set_wrap(true);
    m_notice.set_margin(12);
    m_notice.set_halign(Gtk::Align::CENTER);
    m_notice_box.set_child(m_notice);
    m_notice_box.set_transition_type(Gtk::RevealerTransitionType::SLIDE_UP);
    main->append(m_notice_box);
    m_body.append(*main);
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

// One page per sidebar item.
void Shell::build_pages() {  // zone
    for (const auto& e : m_nav) {
        if (e.section) continue;
        if (e.id == "learned") {
            m_learned = Gtk::make_managed<LearnedPage>(e.title, e.sub);
            m_stack.add(*m_learned, e.id, e.title);
            continue;
        }
        auto*& page = e.id == "importance" ? m_importance : m_interests;
        page = Gtk::make_managed<NewsPage>(e.id, e.title, e.sub);
        m_stack.add(*page, e.id, e.title);
    }
}

Glib::RefPtr<Gio::Menu> Shell::build_menu() {  // zone
    auto menu = Gio::Menu::create();
    auto news = Gio::Menu::create();
    news->append("Refresh", "win.refresh");
    news->append("Opposing or all", "win.opposing");
    news->append("Claude and cost\u2026", "win.claude");
    news->append("Colors\u2026", "win.colors");
    menu->append_section("", news);
    auto edit = Gio::Menu::create();
    edit->append("Undo", "win.undo");
    edit->append("Redo", "win.redo");
    menu->append_section("", edit);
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
