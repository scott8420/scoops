#pragma once
#include <gtkmm/application.h>

// App -- the Gtk::Application. Thin: stands up logging in create(), builds the
// one Shell on first activate. (CANON: main -> App::create() -> Shell.)
namespace scoops {

class Shell;

class App : public Gtk::Application {
public:
    static Glib::RefPtr<App> create();
    ~App() override;

protected:
    App();
    void on_activate() override;
    void on_startup() override;   // accelerators, from model::shortcut_registry()

private:
    Shell& ensure_shell();        // one window, ever: built on first need, then reused

    std::unique_ptr<Shell> m_shell;
};

}  // namespace scoops
