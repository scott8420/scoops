#include "Look.hpp"
#include "Log.hpp"
#include "model/Tint.hpp"

#include <gdkmm/display.h>
#include <gtkmm/cssprovider.h>
#include <gtkmm/settings.h>
#include <gtkmm/stylecontext.h>

// Look.cpp -- loading the skin. The skin itself is resources/look.css
// (compiled into the gresource).

namespace scoops::look {

namespace {
Glib::RefPtr<Gtk::CssProvider> provider(const char* name) {
    auto css = Gtk::CssProvider::create();
    css->signal_parsing_error().connect(
        [name](const Glib::RefPtr<const Gtk::CssSection>& sec, const Glib::Error& e) {
            if (auto lg = log::get(log::Area::App))
                lg->warn("{}:{}: {}", name, sec ? sec->get_start_location().get_lines() + 1 : 0, e.what());
        });
    return css;
}
}  // namespace

void install() {
    if (auto settings = Gtk::Settings::get_default())
        settings->property_gtk_application_prefer_dark_theme() = true;
    auto display = Gdk::Display::get_default();
    if (!display) return;
    auto css = provider("look.css");
    css->load_from_resource("/io/github/scott8420/Scoops/look.css");
    Gtk::StyleContext::add_provider_for_display(display, css,
                                                GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

void own_colors(const std::map<std::string, std::string>& by_page) {
    static const auto css = [] {
        auto p = provider("own colors");
        if (auto display = Gdk::Display::get_default())
            Gtk::StyleContext::add_provider_for_display(display, p, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        return p;
    }();
    // gtkmm's load_from_data is on its way out; GTK's own call is there from 4.12.
#if GTK_CHECK_VERSION(4, 12, 0)
    gtk_css_provider_load_from_string(css->gobj(), model::tint::own_css(by_page).c_str());
#else
    css->load_from_data(model::tint::own_css(by_page));
#endif
}

}  // namespace scoops::look
