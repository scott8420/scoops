#pragma once
#include <gtkmm/widget.h>

#include <algorithm>

// Clamp -- holds one child, centred, as wide as there is room for but never
// wider than `max`, so lines stay readable on a wide window. (Centring a box
// of wrapped labels does not do it: GTK lets it fill the window. libadwaita has
// a widget for this; Scoops does not use libadwaita.)
namespace scoops::widgets {

class Clamp : public Gtk::Widget {
public:
    Clamp(Gtk::Widget& child, int max) : m_child(child), m_max(max) { m_child.set_parent(*this); }
    ~Clamp() override { m_child.unparent(); }   // the child must outlive this

protected:
    Gtk::SizeRequestMode get_request_mode_vfunc() const override {
        return Gtk::SizeRequestMode::HEIGHT_FOR_WIDTH;
    }
    void measure_vfunc(Gtk::Orientation o, int for_size, int& min, int& nat, int& min_base,
                       int& nat_base) const override {
        const bool across = o == Gtk::Orientation::HORIZONTAL;
        m_child.measure(o, across || for_size < 0 ? -1 : width(for_size), min, nat, min_base, nat_base);
        if (across) nat = std::max(min, m_max);
        min_base = nat_base = -1;
    }
    void size_allocate_vfunc(int w, int h, int) override {
        const int cw = width(w);
        m_child.size_allocate({(w - cw) / 2, 0, cw, h}, -1);
    }

private:
    int width(int room) const {
        int min = 0, nat = 0, a = 0, b = 0;
        m_child.measure(Gtk::Orientation::HORIZONTAL, -1, min, nat, a, b);
        return std::max(min, std::min(room, m_max));
    }
    Gtk::Widget& m_child;
    int          m_max;
};

}  // namespace scoops::widgets
