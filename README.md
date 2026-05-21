# DOOM64 Clone

A minimal first-person shooter clone inspired by Doom64, written in C using Raylib.

## Controls

- **WSAD** - Move forward/back/strafe
- **Right Click + Mouse** - Look around
- **Left Click** - Shoot

## Building

### Mac/Linux (with Homebrew)

```bash
# Install dependencies
brew install raylib

# Build and run
make run
```

### Mac/Linux (Manual)

```bash
# Build
make build

# Run
./doom64
```

### Features

- First-person 3D perspective
- Enemy spawning and targeting
- Shooting mechanics with ammo counter
- Simple level with walls and pillars
- Health tracking
- Crosshair aiming

## Game Stats

- 5 enemies spawn in the level
- Enemies are represented as red cubes
- Each enemy requires 2 hits to defeat
- Unlimited ammo for this demo
- Simple collision detection for aiming

## Future Enhancements

- Animation for enemies
- Enemy AI movement
- Multiple weapon types
- Enemy damage to player
- Level progression
