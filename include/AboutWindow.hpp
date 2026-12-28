#pragma once
#include <gtkmm/window.h>

// AboutWindow -- a plain Gtk::Window (Gtk::AboutDialog is deprecated). Built
// once by Shell and re-presented: the X hides it, so its named children never
// register twice.
namespace scoops {

class AboutWindow : public Gtk::Window {
public:
    explicit AboutWindow(Gtk::Window& parent);
    ~AboutWindow() override;
};

}  // namespace scoops
