# Scoops

A small news reader for GNOME. Open it and it brings back the news as short,
plain scoops with sources, and no slant or hoopla.

**Status:** early. It fetches the day's news with the Claude API and shows it as
cards. Every story keeps only the links the web search really returned.

It needs your own Claude API key, which it keeps in the GNOME keyring. The API is
billed separately from a Claude subscription; the app shows an estimate of what
each fetch cost. It fetches only when you press Refresh, until you turn on
fetching by itself.

## Build and run

```
./build.sh                    # says what to install if anything is missing
./build/scoops_selftest       # the headless checks
./build/scoops
```

Fedora: `sudo dnf install gtkmm4.0-devel spdlog-devel sqlite-devel libsoup3-devel libsecret-devel glib2-devel cmake gcc-c++`

Ubuntu: `sudo apt install libgtkmm-4.0-dev libspdlog-dev libsqlite3-dev libsoup-3.0-dev libsecret-1-dev cmake g++`

## Install

```
./install.sh --build          # to ~/.local, no sudo   (--system, --prefix DIR, --release)
./uninstall.sh                # removes exactly what install wrote
```

gtkmm 4 and C++23, built on the Cairn starter. MIT license.
