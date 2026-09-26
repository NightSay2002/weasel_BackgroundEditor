# Microsoft Visual C++ Runtime

This installer includes Microsoft's unmodified, signed x86/x64 Visual C++
2015-2022 Redistributable installers, obtained from:

- https://aka.ms/vs/17/release/vc_redist.x64.exe
- https://aka.ms/vs/17/release/vc_redist.x86.exe

They remain subject to Microsoft's own license terms embedded in those packages,
not the GPL license for this project's code. They are installed only when the
required runtime is missing or older than the build toolchain. The runtime is
shared with other programs and is not removed when this input method is removed.

Reference: https://learn.microsoft.com/cpp/windows/redistributing-visual-cpp-files
