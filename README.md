# 🚗 3D Traffic Racer (OpenGL)

A real-time 3D traffic racing game built using **OpenGL (GLUT)** in C++. This project demonstrates core **computer graphics algorithms**, **3D transformations**, and **interactive gameplay mechanics**.

---

## 🎮 Features

- 🌇 Dynamic Day/Night Cycle (Sun & Moon)
- 🚘 Player Car + AI Enemy Cars
- 🛣️ Infinite Scrolling Road
- 🌆 Procedural Environment (Trees, Buildings, Lamp Posts)
- 🗺️ Minimap using classic algorithms
- 🎯 Score System & Increasing Difficulty
- 💥 Collision Detection + Game Over System

---

## 🧠 Algorithms Used

### DDA Line Algorithm
- Used for minimap border drawing

### Bresenham Line Algorithm
- Used for minimap center line (efficient pixel plotting)

### Midpoint Circle Algorithm
- Used for player marker in minimap

---

## 🧩 Graphics Concepts

- 3D Transformations:
  - Translation
  - Rotation (car tilt & steering)
  - Scaling

- Lighting:
  - Ambient, Diffuse, Specular
  - Dynamic light source (day/night cycle)

- Collision Detection:
  - Axis-Aligned Bounding Box (AABB)

- Animation:
  - Wheel rotation
  - Moving road illusion
  - Time-based lighting changes

---

## 🎮 Controls

| Key | Action |
|-----|--------|
| W   | Forward (visual only) |
| A   | Move Left |
| D   | Move Right |
| S   | Reserved |
| R   | Restart after crash |
| ESC | Exit |

---

## 🛠️ Requirements

- C++ Compiler (g++)
- OpenGL
- GLUT / FreeGLUT

---

## ⚙️ Compilation

### Linux / Mac:
```bash
g++ main.cpp -o game -lglut -lGLU -lGL -lm
