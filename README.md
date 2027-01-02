# raylib

raylib for Kraken — 2D shapes and sprites, 3D cameras and primitives, procedural and loaded 3D models, custom GLSL shaders, offscreen GPU `RenderTexture` targets, CPU `RlImage` tools, 2D/3D collisions and raycasting, and keyboard/mouse/gamepad input.

## Add to a project

```sh
kraken add github.com/sturrdhq/kraken-raylib
```

It contains C code, which Kraken can't check, so `kraken add` asks first.

## Prerequisites

- **macOS (Homebrew):** `brew install raylib`
- **Linux:** install `libraylib-dev` (or build raylib 5/6)

On a Mac, Kraken finds the Homebrew package by itself.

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

## Draw without showing a window

```kraken
import "raylib"
import { Camera3D, FLAG_WINDOW_HIDDEN, Model, RenderTexture, Vec3 } from "raylib"

fn main() fails str {
    raylib.set_quiet(true)
    let mut win = try raylib.window_with(256, 256, "kraken-raylib offscreen", FLAG_WINDOW_HIDDEN)
    let mut rt = try RenderTexture.new(256, 256)
    let cube = try Model.cube(2.0f32, 2.0f32, 2.0f32)
    let cam = Camera3D.perspective(Vec3.new(4.0f32, 3.0f32, 4.0f32), Vec3.zero(), 45.0f32)

    win.draw_to_texture(&mut rt, |g| {
        g.clear(raylib.dark_teal())
        g.mode_3d(&cam, |g3| {
            g3.grid(10, 1.0f32)
            g3.model(&cube, Vec3.zero(), 1.0f32, raylib.coral())
            g3.model_wires(&cube, Vec3.zero(), 1.01f32, raylib.gold())
        })
    })

    let img = try rt.read_image()
    let rgba = try img.to_rgba()
    print(
        f"kraken-raylib demo ok: raylib {raylib.version()}, rendered {img.width()}x{img.height()} 3D scene ({rgba.len()} RGBA bytes)",
    )
}
```

## Good to know

- There is one window at a time, and only the main task can use it. The compiler refuses to give it to another task.
- A mistake is an error with its reason, such as a missing file, a shader that doesn't compile, or a screen that is off. Only what is drawn with senseless numbers just isn't there.
- Textures, models and shaders can be closed in any order, also after the window.
- raylib reads pictures and models with C code that isn't made for hostile files. Only load files that you trust.

## Run the tests

```sh
kraken test
```

They open hidden windows, so they need a screen that is on. On Linux without a screen: `xvfb-run -a kraken test`.

## License

MIT, see [LICENSE](LICENSE).
