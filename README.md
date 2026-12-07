# SoniCoop: a collection of open-source, chicken-themed VSTs

I created these VSTs for my own usage in response to the increasing lack of true, offline ownership that computer musicians like myself experience in the landscape of available instruments, effects, and tools. Many of the signal-level designs featured in this repo are based on instrument design experiments I did many years ago using Haskell/Euterpea.

In lieu of built-in preset banks, each instrument has one or more randomization buttons to let you easily hop around the multi-dimensional sonic space of possibilities. I find this leads me to discover and use a greater diversity of sounds in my own work.

Pre-built VST3 bundles are included for 64-bit Windows. For other platforms, you will need to install the dependencies and build the VSTs yourself.

**Caution regarding MPE**: although some VSTs technically support MPE, actual MPE testing has been minimal so far. Most of my serious stress-testing has been single-channel.

## Use of humans and AI

The code in this repo is heavily AI-assisted. The VSTs incude LLM-generated C++ code that implements human-designs of language-independent, signal-level instruments and effects. For this type of application, I don't really care what the exact C++ ends up looking like any more than I care what the byte-level instructions look like as they pass through the processor. I only care that the result compiles, sounds right, looks right, and works in my DAW.  

The artwork in the VSTs consists of my digitally hand-drawn doodles with effects applied.

## What's in the box

This repository contains source projects and Windows x64 Release VST3 bundles for:

**Instruments**
- **BroodyHen**: a mean, single-oscillator synth that screams and growls.
- **DoodleDoo**: draw your own oscillator!
- **Plucky**: a three-oscillator synth with a modified ADSR and other settings suited to pitched, plucked/percussive, and synthy keyboard sounds... but also capable of some truly weird stuff.
- **ClucKey**: FM keys synthesis with the same modified ADSR as Plucky. Some parts of this synth are still a work in progress.
- **FlogItKit**: oscillator and noise-based kick, snare, hi-hat, and cymbal kit with a very electronic flavor. Some parts of this VST are still a work in progress (cymbal in particular).

**Effects**
- **BawkBawk**: tempo delay effect
- **RooVerb**: FDN-style reverb effect

## So what do these things sound like?

Go have a listen to [Grasshopper Snack](https://www.youtube.com/watch?v=ACxoZPfhkU0), which uses
BroodyHen and DoodleDoo for the bass/lead/chords along with BawkBawk, and RooVerb. I also wrote 
[Frost Flowers](https://youtu.be/p64sMuYg-iw), which uses Plucky, ClucKey, and FlogItKit in addition to the same effects. 

## Repository layout

- `Source/` contains the Projucer projects and their required source, generated JUCE code, documentation, and assets.
- `Source/Effects/` contains shared effects used by BroodyHen and DoodleDoo, plus the `TempoSync` utility used by BawkBawk and RooVerb. Plucky retains local effect copies in `Source/Plucky/Source/Effects/`.
- `Source/gui_resources/` and `Source/raw_images/` hold assets referenced by the projects.
- `VST3/Instruments/` and `VST3/Effects/` contain the compiled `.vst3` bundles by category.

## Building

**Windows**

Building these VSTs requires [JUCE](https://juce.com/download/) and Microsoft Visual Studio 2026 with the C++ desktop development tools and a Windows SDK. The projects are configured for Windows x64.

JUCE modules are external to this repository, and the checked-in projects contain machine-specific module paths. To build a plugin:

1. Install JUCE, including Projucer, and Visual Studio 2026 with the C++ desktop development tools and a Windows SDK.
2. Open the plugin's `.jucer` file in Projucer for the VST you want to build.
3. In Projucer, set the JUCE modules path to the `modules` directory in your JUCE installation. Save the project and regenerate the Visual Studio exporter.
4. Open the generated solution in the project's `Builds/VisualStudio2026` directory. Select the `Release` configuration and `x64` platform, then build the plugin's VST3 target.

Repeat these steps for each plugin you want to build. The generated VST3 bundle is the build output; the prebuilt Windows x64 bundles are in `VST3/Instruments/` and `VST3/Effects/`.

...Or you can just install JUCE/VisualStudio and then use something like GitHub Copilot to manage the entire messy build process for you and help debug any dependency errors.

**Other Platforms (Mac/Linux)**

I have not tested anything in this repo on other platforms. Broadly you will still need JUCE and a C++ compiler, but you will need to research the exact requirements for your particular architecture on your own.
