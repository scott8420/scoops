#pragma once
#include <gio/gio.h>

#include <expected>
#include <sigc++/slot.h>
#include <string>

// Keyring -- the Claude API key's only home: the desktop's keyring, through
// libsecret (RULES 15). From Mage, under Scoops' own name.
namespace scoops::keyring {

// Blocks, and may wait for Scott to unlock the keyring: the worker's thread
// only. The key, "" when none is saved, or why the keyring would not answer.
std::expected<std::string, std::string> lookup(GCancellable* cancel);

// These return at once and call back on the window's thread. `why` is empty
// when it worked.
void store(const std::string& key, sigc::slot<void(const std::string& why)> done);
void clear(sigc::slot<void(const std::string& why)> done);
// Is one saved? Asks without reading it.
void has_key(sigc::slot<void(bool saved, const std::string& why)> done);

}  // namespace scoops::keyring
