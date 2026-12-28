#pragma once
#include "model/Settings.hpp"
#include "model/Store.hpp"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/dropdown.h>
#include <gtkmm/label.h>
#include <gtkmm/passwordentry.h>
#include <gtkmm/switch.h>
#include <gtkmm/window.h>

// ClaudeDialog -- "Claude and cost" in the menu: the API key, which model
// writes the news, which reads the comments, fetching by itself, and what it has all cost so far.
// Built once, hidden on close.
namespace scoops {

class ClaudeDialog : public Gtk::Window {
public:
    ClaudeDialog();
    ~ClaudeDialog() override;

    void show(Gtk::Window& parent, const model::Settings& s, const model::Store::Spent& spent);
    void show_cost(const model::Store::Spent& spent);

    sigc::signal<void(const model::Settings&)>& signal_changed() { return m_changed; }

private:
    void on_save_key();
    void on_remove_key();
    void ask_keyring();                      // is a key saved?
    void on_choice();

    Gtk::Box           m_page{Gtk::Orientation::VERTICAL, 12};
    Gtk::PasswordEntry m_key;
    Gtk::Button        m_save{"Save"}, m_remove{"Remove"};
    Gtk::Label         m_key_state;
    Gtk::DropDown      m_model, m_reader, m_gauge;
    Gtk::Switch        m_auto;
    Gtk::Label         m_cost;
    bool               m_painting = false;   // show() is setting the controls: not a choice
    model::Settings    m_settings;
    sigc::signal<void(const model::Settings&)> m_changed;
};

}  // namespace scoops
