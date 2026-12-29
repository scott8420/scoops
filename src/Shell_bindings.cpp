#include "Shell.hpp"

// Shell_bindings.cpp -- BINDINGS. Actions to handlers; keys come from
// model::shortcut_registry() (App::on_startup).

namespace scoops {

void Shell::bind_actions() {
    add_action("dump-registry", sigc::mem_fun(*this, &Shell::on_dump_registry));
    add_action("shortcuts",     sigc::mem_fun(*this, &Shell::on_shortcuts));
    add_action("claude",        sigc::mem_fun(*this, &Shell::on_claude));
    add_action("colors",        sigc::mem_fun(*this, &Shell::on_colors));
    add_action("refresh",       sigc::mem_fun(*this, &Shell::on_refresh));
    add_action("opposing",      sigc::mem_fun(*this, &Shell::on_opposing));
    add_action("undo",          sigc::mem_fun(*this, &Shell::on_undo));
    add_action("redo",          sigc::mem_fun(*this, &Shell::on_redo));
    add_action("about",         sigc::mem_fun(*this, &Shell::on_about));
    add_action("quit",          [this] { close(); });
}

}  // namespace scoops
