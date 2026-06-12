# Computer-Graphics-game
# 🏃 Avoid the Obstacles — 3D Runner Game

A fast-paced 3D endless runner game built with **C++ and OpenGL (GLUT)**. Dodge spiked mines across a 5-lane road, collect power-ups, and survive as long as you can while the speed keeps climbing!

---

## 🎮 Gameplay

You control a character running down a multi-lane road and must dodge incoming spiked obstacles. The game gets faster over time, and your score increases every second you stay alive. Collect hearts and power-ups to extend your run!

---

## ✨ Features

- **3D rendered environment** — runway with lane markings, red barriers, a starry night skybox, and smooth lighting
- **3 playable characters**, each with a unique 3D model:
  - 🚗 Car — with bobbing animation and headlights
  - 🦕 Dinosaur — with animated walking legs and dorsal spines
  - 🐱 Cat — with swinging legs and a tail
- **Spiked mine obstacles** — pulsing animated mines with 20+ spikes, rendered using OpenGL geometry
- **Shield / Heart system** — pick up hearts to block one hit each (max 3 shields), shown as an animated glowing aura around the player
- **Power-up system** — every 10 seconds a power-up menu appears. Choose one of 5:
  | Key | Power-Up       | Effect                            |
  |-----|----------------|-----------------------------------|
  | E   | x2 Score       | Doubles score gain for 10 seconds |
  | R   | ½ Speed        | Cuts game speed in half           |
  | T   | Invincible     | Full invincibility + gold aura    |
  | Y   | +1 Shield      | Instantly restores one heart      |
  | U   | Speed Boost    | Increases speed for extra score   |
- **Progressive difficulty** — speed and obstacle spawn rate increase every few seconds
- **Mouse drag support** — drag left/right to switch lanes during gameplay
- **Full game flow** — Main Menu → Character Select → Playing → Game Over

---

## 🕹️ Controls

| Action              | Input                        |
|---------------------|------------------------------|
| Move left / right   | ← → Arrow keys or mouse drag |
| Select character    | ← → Arrow keys or mouse click |
| Confirm / Start     | Enter                        |
| Choose power-up     | E / R / T / Y / U keys, or click |
| Restart after death | Space or click               |
| Quit                | Escape                       |

---

## 🛠️ Requirements

- Windows OS
- OpenGL / GLUT (e.g. [freeglut](http://freeglut.sourceforge.net/))
- Windows Multimedia library (`winmm.lib`) — included via pragma
- C++11 or later compiler (e.g. MSVC or MinGW)

---

## 🔧 Build Instructions

### Using Visual Studio

1. Create a new **Empty C++ Project**
2. Add `azza.cpp` to the project
3. Link the following libraries:
   - `opengl32.lib`
   - `glu32.lib`
   - `freeglut.lib` (or `glut32.lib`)
   - `winmm.lib`
4. Make sure the GLUT headers and DLLs are accessible
5. Build and run!

### Using MinGW (g++)

```bash
g++ azza.cpp -o runner.exe -lfreeglut -lopengl32 -lglu32 -lwinmm -mwindows
```

---

## 📁 Project Structure

```
azza.cpp        # All source code (single-file project)
```

The project is intentionally self-contained in a single `.cpp` file, making it easy to compile and share.

---

## 🖼️ Screenshots

> *(Add screenshots of the menu, gameplay, and game over screen here)*

---

## 👩‍💻 Author

Built as a graphics course project using OpenGL immediate mode rendering, GLUT windowing, and classic game loop architecture.
