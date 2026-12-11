# TapeMaster

TapeMaster is a mono and stereo tape effect for VST3 hosts. The editor combines an animated reel-to-reel mechanism, hardware-style controls, a transport and live output meters.

## Using the deck

| Section | Controls |
| --- | --- |
| Tape Color | **Drive** adds soft saturation and a low-frequency head bump. **Wear** dulls the top end and adds short dropouts. **Output** trims the final signal. |
| Pitch Motion | **Wow** adds slow pitch drift. **Flutter** adds faster pitch variation. **Ramp** sets the time for the reel motor to start or stop. |
| Tape Surface | **Hiss** adds continuous tape noise. **Crackle** adds occasional pops. **Mix** blends the complete effect with the dry signal. |
| Transport | **Stop** pitches the tape down to silence. **Play** brings it back up to full speed. Existing delay repeats can ring out after stopping. |
| Tape Loop | Set **Length** from 0.12 to 8 seconds, then press **Hold** to repeat the latest available audio. Press **Hold** again to return to the input. The readout shows the actual captured duration and position. Length changes apply to the next capture. |
| Tape Delay | Raise **Echo** to hear repeats. **Time** sets the delay from 35 ms to 2 s. **Feedback** controls the number of repeats. |

Double-click a knob to restore its default. The knobs and transport are available for DAW automation. Projects save parameter settings. Audio captured in the looper or delay lives in memory for the current session.

## Install

On Windows, extract the archive and copy the complete `TapeMaster.vst3` bundle to `C:\Program Files\Common Files\VST3\`. For Wine, use the same path under the Windows host's Wine prefix. In Ableton Live, enable **Use VST3 Plug-In System Folders** and click **Rescan** in **Preferences → Plug-Ins**. [Ableton's Windows VST guide](https://help.ableton.com/hc/en-us/articles/209071729-Using-VST-plug-ins-on-Windows).

On Linux, extract the release archive and copy the complete `TapeMaster.vst3` bundle to `~/.vst3/`. Rescan plug-ins in your DAW and add **TapeMaster** as an audio effect.

The Linux release targets x86-64 and requires glibc 2.43 or newer. The Windows release targets x86-64. Build from source to target other systems.

## Build from source

You need CMake 3.22 or newer, Git, a C++17 compiler and a native build tool. On Linux, install the development packages for ALSA, FreeType, fontconfig, X11, Xext, Xinerama, Xrandr and Xcursor. The build downloads JUCE 8.0.12 by default.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
```

The VST3 bundle is generated under `build/TapeMaster_artefacts/Release/VST3/`. A standalone app is generated in the sibling `Standalone/` directory. See the [JUCE CMake plugin example](https://github.com/juce-framework/JUCE/blob/8.0.12/examples/CMake/AudioPlugin/CMakeLists.txt).

If CMake cannot reach GitHub, clone JUCE separately or use an existing checkout. Pass its path as `-DTAPEMASTER_JUCE_DIR=/path/to/JUCE` when configuring.

### Cross-compile the Windows VST3 from Linux

Use the LLVM tools `clang-cl`, `lld-link`, `llvm-lib`, `llvm-rc` and `llvm-mt`. Wine runs the Windows helper that generates the bundle manifest. Set `sdk` to an absolute path for the x86-64 [xwin](https://github.com/Jake-Shadle/xwin) SDK. Windows SDK aliases are case-sensitive on Linux. With xwin 0.10.0, add the following aliases to the xwin output before configuring.

```sh
sdk=/absolute/path/to/msvc-sdk
xwin --accept-license splat --output "$sdk"
ln -s DbgHelp.h "$sdk/sdk/include/um/Dbghelp.h"
(
    cd "$sdk/sdk/lib/um/x86_64" || exit
    ln -s d2d1.lib D2d1.lib
    ln -s dcomp.lib DComp.lib
    ln -s DbgHelp.Lib DbgHelp.lib
    ln -s dwrite.lib Dwrite.lib
    ln -s strmiids.lib Strmiids.lib
)

cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=cmake/windows-clang-cl.cmake \
    -DTAPEMASTER_WINDOWS_SDK="$sdk" \
    -DCMAKE_CROSSCOMPILING_EMULATOR="$(command -v wine)"
cmake --build build-windows --target TapeMaster_VST3 --parallel 4
```

## Artwork

`assets/tape-bay.jpg` was created with the built-in image generation tool and is embedded in the binary.

<details>
<summary>Artwork prompt</summary>

> Use case: product-mockup. Asset type: embedded hero artwork for an original audio effect plugin. Create a premium photorealistic 1970s-inspired open reel tape deck mechanism, viewed perfectly straight on from above with no perspective skew. Landscape 3:2 image. Two large symmetric brushed-champagne aluminum three-spoke reels, the left with a thick dark brown tape pack and the right nearly empty. The reels sit side by side with their centers at roughly 27% and 73% across and 44% down the image. Below them, a black metal head block and carefully routed thin brown magnetic tape with visible polished guide rollers. Deep charcoal black anodized metal, subtle scratches, accurately machined edges, dramatic warm studio reflections, subtle warm amber practical lights. Mechanism fills image, keeping reel circles complete. This is the recessed tape bay only. No text, numbers, labels, branding, knobs, buttons, gauges, border, outer housing, or background props.

</details>
