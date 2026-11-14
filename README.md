# SoniCoop VSTs

This repository contains source projects and Windows x64 Release VST3 bundles for:

- BroodyHen
- DoodleDoo
- Plucky
- RooVerb

## Repository layout

- `Source/` contains the Projucer projects and their required source, generated JUCE code, documentation, and assets.
- `Source/Effects/` contains shared effects used by BroodyHen and DoodleDoo, plus the `TempoSync` utility used by RooVerb. Plucky retains local effect copies in `Source/Plucky/Source/Effects/`.
- `Source/gui_resources/` and `Source/raw_images/` hold assets referenced by the projects.
- `VST3/` contains the compiled `.vst3` bundles.

## Building

Open a project's `.jucer` file in Projucer, regenerate its Visual Studio exporter, then build the Release x64 VST3 target. JUCE modules are external to this repository; configure the module path for the installed JUCE version on your machine.
