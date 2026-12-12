Stripper, version 0.4: high-pass, low-pass, four-band EQ, input trim, output fader and meter.
Presets are in the menu under the name; edit them in Source/Presets.h.
Click the tape at the bottom twice to name the strip. Drag a corner to resize.

To build on a Mac:
1. Install Xcode from the App Store and open it once.
2. Install CMake. If you use the cmake.org app, also run:
   sudo "/Applications/CMake.app/Contents/bin/cmake-gui" --install
3. In Terminal, type "bash " (with the space), drag build.sh into the window, press Return.
   The first build downloads JUCE and takes a few minutes.
4. Reopen GarageBand: pick a track, Plug-ins, Audio Units, Alex, Stripper.
