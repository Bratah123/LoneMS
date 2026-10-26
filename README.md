# LoneMS
A v162.4 MapleStory Sever Emulator written in C++ aimed to be performant, stable, and expandable.

# Server Setup Guide
Instructions on how to get this server up and running on a Windows 11 Machine.

## Database Setup

1. Download and install [MariaDB](https://mariadb.org/download/). During setup, choose a **root password** and keep **HeidiSQL** checked.
2. Open **HeidiSQL** → click **New** → enter user `root` and your root password, then click **Open**.
3. Go to **File → Run SQL file...** and pick `sql/lonems.sql` from this repo.
4. Run LoneMS. You should see `[Database] Connected` in the server console.

## Dependencies
The server requires all of these dependencies to be downloaded.
- [CMake](https://cmake.org/download/) 3.25+
- [Ninja](https://github.com/ninja-build/ninja/releases)
- MinGW-w64 GCC 15+ (e.g. [WinLibs](https://winlibs.com/))

**Easiest option:** install [CLion](https://www.jetbrains.com/clion/). It comes with MinGW GCC 15, CMake and Ninja already packaged.
Open the `LoneMS/` folder in CLion, pick the `LoneMS` target, and press the green Run button.

## Running the Server
- If you are on [CLion](https://www.jetbrains.com/clion/), run it by clicking on the run button:

    ![img.png](gallery/run_button_clion.png)
- Otherwise, from a terminal, with CMake, Ninja and MinGW GCC on your `PATH`, run these from the `LoneMS/` folder:

    ```sh
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    build/LoneMS
    ```

    Use `-DCMAKE_BUILD_TYPE=Debug` instead for a debug build. After the first configure, `cmake --build build` is enough to rebuild.

# Client Setup Guide
See instructions in [Releases](https://github.com/Bratah123/LoneMS/releases/tag/Client)

# Source Code FAQ

## Style Guide
This source strictly follows the [C++ Google Style Guide](https://google.github.io/styleguide/cppguide.html)

## Folder / File Structure
All `.h` files are defined in `include` and `.cc` files are to be defined in src/
```text
LoneMS/
├── include/          # Header files
│   ├── example.h
│   └── utils.h
├── src/              # Implementation files
│   ├── main.cc
│   ├── example.cc
│   └── utils.cc
└── README.md
```

# NPC Scripting Guide
This server supports [Luau](https://luau.org/) scripting for game-driven events (NPC, Quests, Reactors, etc...)

See `[TBD]/` for example scripts.

## C++ Version
This project uses C++26 and compiled with ___

# Gallery
![WorldSelect.png](gallery/WorldSelect.png)