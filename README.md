# LoneMS
A v162.4 MapleStory Sever Emulator written in C++ aimed to be performant, stable, and expandable.


By default a lot of the server is pretty RMZ-Like (for obvious reasons) with some QoL features, however the many important systems are in place for server developers to easily make their own experiences.

See pics [here](https://github.com/Bratah123/LoneMS#gallery)

# Server Setup Guide
Instructions on how to get this server up and running on a Windows 11 Machine.
Please follow each section in-order.

## Database Setup

1. Download and install [MariaDB](https://mariadb.org/download/). During setup, choose a **root password** and keep **HeidiSQL** checked.
2. Open **HeidiSQL** → click **New** → enter user `root` and your root password, then click **Open**.
3. Go to **File → Run SQL file** and pick `sql/lonems.sql` from this repo.

## Dependencies
The server requires all of these dependencies to be downloaded.
- [CMake](https://cmake.org/download/) 3.25+
- [Ninja](https://github.com/ninja-build/ninja/releases)
- MinGW-w64 GCC 15+ (e.g. [WinLibs](https://winlibs.com/))

**Easiest option:** install [CLion](https://www.jetbrains.com/clion/). It comes with MinGW GCC 15, CMake and Ninja already packaged.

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

## Downloading the Client
1. `Windows Key + R` to open Run
2. Run the command ``steam://open/console``
3. Run `download_depot 216150 216151 9135214999854426783` in the steam console and it should show up in `C:\Program Files (x86)\Steam\steamapps\content\app_216150\depot_216151` when done.

## Authhook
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
This server supports [Luau](https://luau.org/) scripting for game-driven events (NPC, Quests, Reactors, etc...).

See [scripts/](https://github.com/Bratah123/LoneMS/tree/main/scripts) for examples.

## C++ Version
This project uses C++26


# Features
The source contains much more features, these are the most important for server developers. The goal was to implement just about everything that a server would need for gameplay and progression.

## Core Gameplay
- All Classes are working (and their questlines except Zeros and Beast Tamers)
- All Bosses in the Boss Party Tab are working
- All PQs in the Guest House
- All item progression systems (Cubing, Starforcing, Scrolling, Nebs, Flame, Soul)
- Full Stat-Tracking
  -  Server can calculate Critical Probability
  -  Server Tracks every stat 1:1 with Client
  -  Server can calculate damage range
- Full Monster Card / Familiar / Codex System
- Many many more...

## Social
- Fully working Merchant ecosystem (Owl of Minerva, Frederick Bank)
- Omok / Memory
- Guild, Alliance, Friends, and Party systems
- Star Planet

## Anti-Cheat
- Full server-sided Damage Calculation
  - Player vs Mob (Physical and Magic)
  - Mob vs Mob
  - Mob vs Player
- Anti-Macro (Lie Detector)

## Performance
- In a 5000 user soak test
  - the server maintained about 3.1GB of RAM Usage.
  - No memory leaks/buildup across all fields, attacks, and mob spawns.
  - Server Latency (on LAN) 9.3ms round trip on chats and attacks.
- One game thread per channel
- Packet Coalescing, DB Process Workers and Encryption Threading

# Gallery
![WorldSelect.png](gallery/WorldSelect.png)
![Mobs.png](gallery/Mobs.png)
