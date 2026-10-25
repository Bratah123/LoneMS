# LoneMS
A v162.4 MapleStory Sever Emulator written in C++ aimed to be performant, stable, and expandable.

# Server Setup Guide
To be written...

## Database Setup

1. Download and install [MariaDB](https://mariadb.org/download/). During setup, choose a **root password** and keep **HeidiSQL** checked.
2. Open **HeidiSQL** → click **New** → enter user `root` and your root password, then click **Open**.
3. Go to **File → Run SQL file...** and pick `sql/lonems.sql` from this repo.
4. Run LoneMS. You should see `[Database] Connected` in the server console.

## Dependencies
To be written...

## IDE Setup
To be written...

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
To be written...

## C++ Version
This project uses C++26 and compiled with [clang](https://clang.llvm.org/get_started.html)

# Gallery
![WorldSelect.png](gallery/WorldSelect.png)