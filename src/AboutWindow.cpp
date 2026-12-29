#include "AboutWindow.hpp"
#include "widgets/Widgets.hpp"
#include "Registry.hpp"

#include <gtkmm/box.h>
#include <gtkmm/headerbar.h>
#include <gtkmm/enums.h>

namespace scoops {

AboutWindow::AboutWindow(Gtk::Window& parent) {
    add_css_class("look");          // the skin hangs off window.look
    add_css_class("tint-indigo");
    set_name("shell.about");
    registry::add("shell.about", this);

    set_title("About Scoops");
    set_modal(true);
    set_resizable(false);
    set_default_size(380, 320);
    set_transient_for(parent);
    set_hide_on_close(true);   // singleton: X hides, never destructs mid-session

    auto* hb = Gtk::make_managed<Gtk::HeaderBar>();
    hb->set_show_title_buttons(true);
    set_titlebar(*hb);

    auto* page = Gtk::make_managed<widgets::Box>(
        widgets::unregistered, "shell.about.page", Gtk::Orientation::VERTICAL);
    page->set_spacing(10);
    page->set_margin(24);
    page->set_halign(Gtk::Align::CENTER);

    // The app icon, from the binary, so it shows without being installed.
    auto* logo = Gtk::make_managed<widgets::Image>(widgets::unregistered, "shell.about.logo");
    logo->set_from_icon_name("io.github.scott8420.Scoops");
    logo->set_pixel_size(112);
    page->append(*logo);

    auto* name = Gtk::make_managed<widgets::Label>(widgets::unregistered, "shell.about.name");
    name->set_markup("<span size='xx-large' weight='bold'>Scoops</span>");
    page->append(*name);

    auto* tagline = Gtk::make_managed<widgets::Label>(
        widgets::unregistered, "shell.about.tagline", "The news, short and plain, with sources.");
    tagline->add_css_class("hero-sub");
    page->append(*tagline);

    auto* note = Gtk::make_managed<widgets::Label>(widgets::unregistered, "shell.about.note",
                                                   "Version " SCOOPS_VERSION "\nMIT license. Copyright (c) 2026 Scott Combs\n\n"
                                                   "Icon drawn after \"Livers, a young newsie\",\na photo by Lewis W. Hine, "
                                                   "Library of Congress.");
    note->set_justify(Gtk::Justification::CENTER);
    note->set_margin_top(6);
    note->add_css_class("dim");
    page->append(*note);

    auto* close_btn = Gtk::make_managed<widgets::Button>(
        widgets::unregistered, "shell.about.close", "Close");
    close_btn->add_css_class("ghost");
    close_btn->set_halign(Gtk::Align::CENTER);
    close_btn->set_margin_top(8);
    close_btn->signal_clicked().connect([this]() { close(); });
    page->append(*close_btn);

    set_child(*page);
}

AboutWindow::~AboutWindow() {
    registry::remove(this);
}

}  // namespace scoops
