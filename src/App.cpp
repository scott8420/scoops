#include "App.hpp"
#include "Log.hpp"
#include "Look.hpp"
#include "Shell.hpp"
#include "model/Shortcuts.hpp"

#include <gdkmm/display.h>
#include <gtkmm/icontheme.h>

#include <vector>

// The compiled-in resource bundle (resources/scoops.gresource.xml). The
// generated source is C, so its getter has C linkage.
extern "C" GResource* scoops_resources_get_resource(void);

namespace scoops {

Glib::RefPtr<App> App::create() {
    log::init();   // area loggers up before anything logs
    return Glib::make_refptr_for_instance(new App());
}

App::App() : Gtk::Application("io.github.scott8420.Scoops") {}
App::~App() = default;

// Keys come from model::shortcut_registry(), the same list ShortcutsDialog
// shows, so a key and its description cannot drift apart. Rows with no action
// only document.
void App::on_startup() {
    Gtk::Application::on_startup();
    for (const auto& s : model::shortcut_registry()) {
        if (s.action.empty() || s.accels.empty()) continue;
        std::vector<Glib::ustring> accels(s.accels.begin(), s.accels.end());
        set_accels_for_action(s.action, accels);
    }
}

void App::on_activate() {
    ensure_shell().present();
}

Shell& App::ensure_shell() {
    if (m_shell) {
        if (!m_shell->get_application()) add_window(*m_shell);
        return *m_shell;
    }
    // The bundle first: the look's stylesheet and the icons both live in it.
    // add_resource_path gets .../icons; GTK appends scalable/apps/ itself.
    g_resources_register(scoops_resources_get_resource());
    look::install();
    if (auto display = Gdk::Display::get_default())
        Gtk::IconTheme::get_for_display(display)->add_resource_path("/io/github/scott8420/Scoops/icons");

    m_shell = std::make_unique<Shell>();
    add_window(*m_shell);
    m_shell->build_ui();
    if (auto lg = log::get(log::Area::App)) lg->info("Scoops window built");
    return *m_shell;
}

}  // namespace scoops
