# raylib

raylib 6.2 wrapper for Kraken — 2D shapes and sprites, 3D cameras and primitives, procedural and loaded 3D models, custom GLSL shaders, offscreen GPU `RenderTexture` targets, CPU `RlImage` tools, 2D/3D collisions and raycasting, and keyboard/mouse/gamepad input.

## Prerequisites

- **macOS (Homebrew):** `brew install raylib`
- **Linux:** install `libraylib-dev` (or build raylib 5/6)

On Apple Silicon macOS with Homebrew, pass `CPATH=/opt/homebrew/include LIBRARY_PATH=/opt/homebrew/lib` when building or testing.

## Quick start

```kraken
import "raylib"
import { Camera3D, Vec3 } from "raylib"

fn main() fails str {
    let mut win = try raylib.window(800, 600, "Kraken 3D")
    let cam = Camera3D.perspective(Vec3.new(6.0f32, 4.0f32, 6.0f32), Vec3.zero(), 45.0f32)

    while !win.should_close() {
        win.draw(|g| {
            g.clear(raylib.dark_teal())
            g.mode_3d(&cam, |g3| {
                g3.grid(10, 1.0f32)
                g3.cube(Vec3.zero(), 2.0f32, 2.0f32, 2.0f32, raylib.coral())
                g3.cube_wires(Vec3.zero(), 2.02f32, 2.02f32, 2.02f32, raylib.gold())
            })
            g.text("Kraken + raylib", 20, 20, 24, raylib.white())
        })
    }
}
```

## Run tests and demo

```sh
CPATH=/opt/homebrew/include LIBRARY_PATH=/opt/homebrew/lib kraken test
CPATH=/opt/homebrew/include LIBRARY_PATH=/opt/homebrew/lib kraken run
```
