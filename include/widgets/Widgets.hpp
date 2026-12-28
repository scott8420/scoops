#pragma once
#include "widgets/Named.hpp"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/stack.h>

// The wrapper aliases. Widen on demand (CANON): one line per widget type.
namespace scoops::widgets {

using Box        = Named<Gtk::Box>;
using Button     = Named<Gtk::Button>;
using Image      = Named<Gtk::Image>;
using Label      = Named<Gtk::Label>;
using ListBox    = Named<Gtk::ListBox>;
using MenuButton = Named<Gtk::MenuButton>;
using Stack      = Named<Gtk::Stack>;

}  // namespace scoops::widgets
