# Scoops

A small news reader for GNOME. Open it and it brings back the news as short,
plain scoops with sources, and no slant or hoopla.

**Status:** just started. The window, its pages and their colors are here. There
is no news yet.

## Build and run

```
./build.sh                    # says what to install if anything is missing
./build/scoops_selftest       # the headless checks
./build/scoops
```

Fedora: `sudo dnf install gtkmm4.0-devel spdlog-devel glib2-devel cmake gcc-c++`

Ubuntu: `sudo apt install libgtkmm-4.0-dev libspdlog-dev cmake g++`

## Install

```
./install.sh --build          # to ~/.local, no sudo   (--system, --prefix DIR, --release)
./uninstall.sh                # removes exactly what install wrote
```

gtkmm 4 and C++23, built on the Cairn starter. MIT license.
