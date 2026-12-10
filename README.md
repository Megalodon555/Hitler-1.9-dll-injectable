### Injeting

Just launch minecraft 1.8.9 > use process hacker or other injector you like > right click on javaw.exe > miscellaneous > Inject DLL > Select your .dll click open and there you go

# Building MinecraftNative.dll from source

This is a native C++ library (a Windows DLL) for Minecraft 1.8.9.

This guide assumes you have **cloned the source code from GitHub** and that
there is **no prebuilt DLL and no `build/` folder yet**. You will create the DLL
yourself, from scratch, in a few copy-paste steps.

---

## Step 1 — Install the tools

You need:

1. **CMake 3.24 or newer** — https://cmake.org/download/
2. **A Windows C++ compiler.** Pick ONE of these two options:
   - **Option A (simple, used in this guide):** MinGW / LLVM-MinGW with Ninja.
     You need `cmake`, `ninja`, and `clang++` (or `g++`) available in your `PATH`.
   - **Option B:** Visual Studio 2022 with the **"Desktop development with C++"**
     workload selected in the installer.
3. **JDK 8 (version 8, not 17 or 21!)** — for example `jdk1.8.0_202`.
   CMake needs the header files `jni.h`, `jvmti.h` and `jni_md.h`, which live
   inside the JDK.

---

## Step 2 — Set JAVA_HOME

`JAVA_HOME` must point to the **root of the JDK 8** folder — the folder that
contains the `include` subdirectory.

In PowerShell, type (replace the path with your own):

```powershell
$env:JAVA_HOME = "C:\Program Files\Java\jdk1.8.0_202"
```

To make it permanent (so you do not have to type it again in every new terminal):

```powershell
[Environment]::SetEnvironmentVariable("JAVA_HOME", "C:\Program Files\Java\jdk1.8.0_202", "User")
```

Then **close the terminal and open a new one**.

Check that it is correct:

```powershell
Test-Path "$env:JAVA_HOME\include\jni.h"
```

It should print `True`.

---

## Step 3 — Go to the project folder

In PowerShell:

```powershell
cd path\to\the\cloned\repo\native
```

You should see `CMakeLists.txt`, `src\` and `include\` in this directory.
There should be **no `build` folder** — CMake will create it for you.

---

## Step 4 — Pick an architecture and build

### Option 1: 32-bit (x86 / i686) — recommended for Vanilla 1.8.9

```powershell
cmake -S . -B build/i686 -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_CXX_COMPILER=i686-w64-mingw32-clang++.exe

cmake --build build/i686
```

Result: **`build/i686/MinecraftNative.dll`**

### Option 2: 64-bit (x64)

```powershell
cmake -S . -B build/x86_64 -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++.exe

cmake --build build/x86_64
```

Result: **`build/x86_64/MinecraftNative.dll`**

> If you use plain MinGW instead of clang++, pass
> `i686-w64-mingw32-g++.exe` / `x86_64-w64-mingw32-g++.exe` to
> `-DCMAKE_CXX_COMPILER=` instead.
>
> If you prefer Visual Studio 2022, replace `-G Ninja` with
> `-G "Visual Studio 17 2022" -A Win32` (32-bit) or `-A x64` (64-bit),
> and build with `cmake --build build\... --config Release`.

---

## Step 5 — What happens behind the scenes (so you know it worked)

- On the **first configuration**, CMake **downloads Dear ImGui v1.91.9b** from
  the internet into `build/<arch>/_deps/imgui-src` using `FetchContent`.
  An internet connection is required for this step.
- The compiler builds all files from `src\` together with the ImGui sources.
- At the end you get `MinecraftNative.dll`.
- The DLL exports are `Start` and `Stop` (no arguments, `__cdecl` calling
  convention).

You can delete the whole `build` folder at any time and run Step 4 again to
rebuild everything from a clean state.

---

## Step 6 — Common problems

| Problem | Fix |
| --- | --- |
| `Set JAVA_HOME to a Windows JDK (JDK 8 recommended)` | `JAVA_HOME` points to a JRE or has no `include\jni.h`. Point it at the root of a real **JDK 8**. |
| `MinecraftNative requires a Windows target` | You are building on Linux/macOS without a cross-compiler. Build on Windows. |
| `cmake: command not found` | Add the folder containing `cmake.exe` to your `PATH`. |
| `ninja: command not found` | Add the folder containing `ninja.exe` to `PATH`, or use `-G "Visual Studio 17 2022"` instead. |
| ImGui download fails | Check your internet/proxy. The next CMake run will retry the download. |
| DLL builds but nothing happens in game | The DLL architecture does not match your Java. Check `x86` vs `x64` for `javaw.exe` in Task Manager and use the matching DLL. |
| Want a clean rebuild | Delete `build/i686` or `build/x86_64` and repeat Step 4. |

---

## Quick copy-paste reference

32-bit:

```powershell
$env:JAVA_HOME = "C:\Program Files\Java\jdk1.8.0_202"
cd path\to\the\cloned\repo\native
cmake -S . -B build/i686 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=i686-w64-mingw32-clang++.exe
cmake --build build/i686
```

64-bit:

```powershell
$env:JAVA_HOME = "C:\Program Files\Java\jdk1.8.0_202"
cd path\to\the\cloned\repo\native
cmake -S . -B build/x86_64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++.exe
cmake --build build/x86_64
```

Result: a freshly compiled `MinecraftNative.dll` in the `build` folder you
created yourself.
