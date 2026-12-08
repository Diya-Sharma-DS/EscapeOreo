# Oreo Escape: Cave Adventure Platformer
 
![Main menu](screenshots/menu.png)
 
## Table of Contents
 
- [Introduction](#introduction)
- [Features](#features)
- [Levels](#levels)
- [System Architecture](#system-architecture)
- [Installation and Setup](#installation-and-setup)
- [Usage](#usage)
- [Technologies Used](#technologies-used)
- [Acknowledgments](#acknowledgments)
- [Game Demo](#game-demo)
 
## Introduction
 
Oreo Escape is a 2D side-scrolling platformer written in C++ with SFML. You guide Oreo through four themed mines, collecting diamonds, dodging enemies and hazards, and finding the glowing exit door before you run out of lives.
 
Each level has its own look and movement rules, from standard platforming in the cave, to slippery ice, to free swimming underwater, to a final level where a relentless enemy chases you.
 
## Features
 
- **Four themed levels:** Cave Mine, Ice Mine, Underwater Mine and AI Mine, each with its own layout and mechanics.
- **Menu system:** Main menu, Map, Settings, Instructions and Shop pages, with an animated background.
- **Collectibles:** Diamonds to collect, with a live HUD showing level, lives, diamonds and score.
- **Enemies and hazards:**
  - Patrolling enemies (bats, and swimming fish underwater)
  - Falling icicle traps (Ice Mine)
  - Lava platforms (AI Mine)
  - A chaser enemy that follows the player's trail (AI Mine)
- **Hammer and boulder puzzle:** Pick up the hammer and break the boulder to open the way to the exit.
- **Game states:** Pause, level complete, game over and a win screen after the final level.
- **Shop:** Spend diamonds on a Speed Boost, Extra Life, Shield or the Oreo Outfit cosmetic.
- **Animated sprites:** Frame-based animation for the player and enemies.
 
![Gameplay](screenshots/gameplay.png)
 
## Levels
 
| Level | Name | Highlights |
|-------|------|------------|
| 1 | Cave Mine | Standard platforming with bats, diamonds and a hammer to find |
| 2 | Ice Mine | Slippery ice platforms and falling icicle traps |
| 3 | Underwater Mine | Free-swim movement (no gravity) and swimming enemies |
| 4 | AI Mine | Lava platforms and a chaser that follows your trail |
 
## System Architecture
 
The game logic lives in `main.cpp`, organised into small structs and two main classes.
 
**Core components**
 
- **Game:** Owns the window, textures, menus, levels and the main loop. Handles input, updates and drawing for each game state.
- **Player:** Movement, jumping, collisions, animation, lives and the hammer.
- **Game states:** `MENU`, `PLAYING`, `PAUSED`, `LEVEL_COMPLETE` and `GAME_OVER` control what is updated and drawn each frame.
- **Menu pages:** `MAIN_MENU`, `MAP_PAGE`, `SETTINGS_PAGE`, `INSTRUCTIONS_PAGE` and `SHOP_PAGE`.
 
**World objects**
 
- **Platform:** Collision tile, optionally textured and optionally breakable.
- **Diamond:** Bobbing collectible.
- **Enemy:** Patrols left and right, can swim vertically and cycles animation frames.
- **Icicle:** Falling trap that triggers above the player and respawns.
- **Chaser:** Follows the player's recorded trail using simplified platformer physics, and respawns if it falls.
- **Hammer:** Pickup needed to complete the level.
- **LavaPool / FallingRock:** Additional hazard types.
 
**Level loading**
 
Each level builds its own platforms, enemies, pickups and hazards when it is loaded, and sets the player and chaser spawn points. Level 3 switches the player to free-swim movement, and Level 4 enables the chaser.
 
## Installation and Setup
 
### Prerequisites
 
- **Operating system:** Windows 10 or 11
- **Visual Studio 2022 or newer** with the **Desktop development with C++** workload (including *C++ CMake tools for Windows*)
- **Git**
- SFML 2.x is included as a Git submodule in `lib/SFML`, so you don't need to install it separately.
 
### Build and run in Visual Studio
 
1. Clone the repository with submodules:
 
```
git clone --recursive https://github.com/<your-username>/<your-repo-name>.git
cd <your-repo-name>
```
 
   If you already cloned without `--recursive`:
 
```
git submodule update --init --recursive
```
 
2. In Visual Studio, choose **File → Open → Folder…** and select the project folder (the one containing `CMakeLists.txt`).
3. Wait for CMake to finish configuring (check the *Output* window for `CMake generation finished`).
4. In the toolbar, select the **x64 Debug** configuration.
5. Choose **EscapeOreo.exe** as the startup item.
6. Press **F5** to build and run.
 
> **Important:** The game loads images using relative paths such as `tiles/lava.png`, so it must run with the project folder as its working directory. Add a `launch.vs.json` (right-click `CMakeLists.txt` → **Add Debug Configuration → Default**) and set:
>
> ```json
> {
>   "version": "0.2.1",
>   "defaults": {},
>   "configurations": [
>     {
>       "type": "default",
>       "project": "CMakeLists.txt",
>       "projectTarget": "EscapeOreo.exe (bin\\EscapeOreo.exe)",
>       "name": "EscapeOreo.exe (bin\\EscapeOreo.exe)",
>       "currentDir": "${workspaceRoot}"
>     }
>   ]
> }
> ```
>
> Alternatively, copy the `tiles` folder next to the built `.exe`.
 
### Build from the command line
 
Open an **x64 Native Tools Command Prompt for VS**, then:
 
```
cmake --preset x64-debug
cmake --build out/build/x64-debug
out\build\x64-debug\bin\EscapeOreo.exe
```
 
Run the last command from the project root so the `tiles` folder is found.
 
## Usage
 
### Controls
 
| Key | Action |
|-----|--------|
| Arrow keys / A, D | Move left and right |
| Space / W / Up | Jump |
| E | Use the hammer on the boulder |
| Esc | Pause or resume |
| R | Restart the current level |
| Enter | Continue to the next level, or return to the menu after winning |
 
### How to play
 
1. Click **START ADVENTURE** on the main menu.
2. Collect diamonds and avoid enemies and hazards.
3. Find the hammer and break the boulder.
4. Reach the glowing exit door to finish the level.
5. You have 3 lives. Lose them all and the game is over.
 
## Technologies Used
 
- **Language:** C++14
- **Graphics library:** SFML 2.x (Graphics module)
- **Build system:** CMake with Ninja
- **IDE:** Visual Studio
- **Version control:** Git and GitHub
 
## Acknowledgments
 
Developed by **<Your Name>**<!-- add teammates here if any -->.
 
<!-- Optional: add the module or course name and university, for example "Created as part of <module code> at <university>." -->
 
**Credits**
 
- [SFML](https://www.sfml-dev.org/) for the graphics library.
- Art assets: <!-- list the source and licence of any sprites, backgrounds and tiles you did not create yourself -->
 
## Game Demo
 
### Main Menu
 
![Main menu](screenshots/menu.png)
 
### Gameplay
 
![Gameplay](screenshots/gameplay.png)
 
<!-- Optional: add a short GIF or a link to a demo video here -->
 
