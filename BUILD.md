# Building ASR-10 STUDIO 1.0.0

Needs Windows, Visual Studio 2022 (C++ desktop workload), CMake 3.22+ and JUCE 9.0.1:

```powershell
git clone --branch 9.0.1 --depth 1 https://github.com/juce-framework/JUCE _tools/JUCE
cmake -S . -B build -A x64
cmake --build build --config Release --target ASR10Studio_VST3
cmake --build build --config Release --target ASR10Studio_Standalone
```

The output is in `build/plugins/ASR10Studio/ASR10Studio_artefacts/Release/`.

## Tests
- Core: see the two `cl` lines in `.github/workflows/ci.yml`.
- Plugin: configure with `-DASR10_TESTS=ON`, build `AsrPluginTests`. `--shots <dir>` saves screenshots, `--disk <image>` tries a sampler disk.

Ensoniq's OS and effects are not part of this repository. Please do not add them to issues or pull requests.
The installer script is `plugins/ASR10Studio/Installer/ASR10Studio.iss` (Inno Setup 6).
