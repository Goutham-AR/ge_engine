# g_engine

A 3D game engine written from scratch in C++23, with a Vulkan renderer, an archetype ECS, an asset cooker and an
editor. Games are written in C++ and TypeScript.

![The g_engine editor: scene hierarchy on the left, 3D viewport in the middle, inspector on the right](docs/images/editor.png)

> **Status: early development (0.1.0).** You can build a scene in the editor, give it behaviour in C++ and TypeScript, and
> package it as a macOS app. There is no physics or audio yet, and the renderer is basic. It runs on macOS (Apple Silicon)
> only. See the [roadmap](#roadmap).

## What works today

**Editor**

- Dockable hierarchy, viewport and inspector panels, drawn with Dear ImGui through the engine's own rendering layer
- Create, rename, reparent (drag and drop) and delete entities; add, edit and remove components
- An inspector generated from component reflection data, so a newly registered component needs no UI code
- New, open and save scenes, with a prompt before unsaved changes are lost

**Games**

- **Scripts** in TypeScript, attached to entities with a component. They read and change components, with type
  declarations generated from the engine's and the game's own components
- **C++ game modules:** a shared library with a game's components and systems, loaded by the player and the editor
- **Input:** keyboard, mouse buttons, cursor movement and scrolling in both C++ and TypeScript
- **Player:** runs a cooked game, without any editor code
- **Packaging:** one CMake function builds a signed `.app` that runs without the Vulkan SDK

**Engine**

- **Rendering layer (RHI):** API-neutral interface with a Vulkan 1.3 backend: dynamic rendering, synchronization2,
  bindless resources, two frames in flight and deferred resource destruction
- **Renderer:** a render graph schedules passes and texture transitions. The forward pass uses metallic-roughness PBR,
  base colour textures, one directional light and reverse-Z depth
- **Scene:** archetype ECS with contiguous component columns, a transform hierarchy, and a readable text scene format
- **Assets:** a command-line cooker that turns glTF, PNG, scene and TypeScript files into binary assets, referenced by GUID
- **Core:** in-house math library, reflection, logging, and `std::expected` errors instead of exceptions in engine APIs
- **Shaders:** written in Slang and compiled to SPIR-V at build time

## Screenshots

| Inspector | Delete prompt |
|---|---|
| <img src="docs/images/inspector.png" width="380" alt="Inspector with the mesh dropdown open, listing the cooked meshes"> | <img src="docs/images/delete_prompt.png" width="600" alt="Prompt: Delete Red truck and its 9 descendants?"> |
| Mesh, texture and script fields list the cooked assets | Deleting an entity that has children asks first |

In the packaged sample, use **W/S** to drive forward or reverse and **A/D** to turn. TypeScript drives the truck and a
C++ component turns its wheels.

<img src="docs/images/sample_app.png" width="600" alt="The sample app's window with the milk truck">

The sandbox demos, from first triangle to a full scene:

| `hello_triangle` | `spinning_cube` | `scene_viewer` |
|---|---|---|
| ![A triangle with a colour gradient](docs/images/hello_triangle.png) | ![A checker-textured cube](docs/images/spinning_cube.png) | ![A textured milk truck](docs/images/scene_viewer.png) |
| Vertices pulled from a bindless buffer | Texture, lighting and depth | A cooked glTF scene, through the ECS |

## Getting started

### Requirements

- A Mac with Apple Silicon and Xcode or its command line tools (CI uses Xcode 16.4)
- CMake 3.25 or newer, and Ninja: `brew install cmake ninja`
- [Vulkan SDK](https://vulkan.lunarg.com/sdk/home#mac) 1.4.370.0, which provides MoltenVK, the validation layers and the
  Slang compiler

The other dependencies are git submodules, except [esbuild](https://esbuild.github.io), which compiles the scripts: CMake
downloads a pinned version and checks its hash. To use your own copy, configure with `-DGE_ESBUILD=<path>`.

### Build

```sh
git clone --recurse-submodules https://github.com/Goutham-AR/ge_engine.git
cd ge_engine

source ~/VulkanSDK/1.4.370.0/setup-env.sh   # sets VULKAN_SDK; needed in every new shell
cmake --preset dev-debug
cmake --build --preset dev-debug
```

### Run

```sh
./build/dev-debug/editor/editor
open ./build/dev-debug/games/sample/sample.app
./build/dev-debug/sandbox/scene_viewer/scene_viewer
```

The other demos (`hello_runtime`, `hello_clear`, `hello_triangle`, `spinning_cube`) are in the same `sandbox` folder.
Press Esc to quit a demo.

### Compare materials

Run `./build/dev-debug/sandbox/scene_viewer/scene_viewer --materials` to see 45 spheres with the same base colour.
Roughness increases from left to right. Metallic increases from bottom to top. Hold **A/D** to orbit the camera
and watch the highlights move. Press **Esc** to quit.

## Using the editor

To get something on screen, choose **Scene > Add Cooked Scene > CesiumMilkTruck.gltf**.

| Action | Control |
|---|---|
| Look around | Hold the right mouse button in the viewport and move the mouse |
| Fly | Right mouse button + W A S D, Q (down), E (up); hold Shift to go faster |
| Move forward or back | Scroll over the viewport |
| Rename an entity | Double-click it in the hierarchy |
| Change an entity's parent | Drag it onto another entity |
| Delete the selected entity | Delete or Backspace, when not typing in a field |
| New, Open, Save, Save As | Cmd+N, Cmd+O, Cmd+S, Cmd+Shift+S |

You can also open a scene, or use a different folder of cooked assets, from the command line:

```sh
./build/dev-debug/editor/editor [--assets <cooked-dir>] [--module <game-module>] [file.scene]
```

A scene that uses a game's own C++ components needs that game's module:

```sh
./build/dev-debug/editor/editor --module build/dev-debug/games/sample/sample.so games/sample/assets/main.scene
```

To use your own models, cook a folder of glTF and PNG files, then pass the output folder to `--assets`:

```sh
./build/dev-debug/tools/asset_cooker/asset_cooker <source-dir> <output-dir>
```

The cooker writes a `.meta` file next to each source asset. It holds the asset's GUID, so keep it with the asset.

Scenes are saved as plain text, which keeps version control diffs readable:

```text
entity bd4df9535088a8cd
  Name
    value "Camera"
  Transform
    translation 0 1.5 6
    rotation 0 0 0 1
    scale 1 1 1
  Camera
    fov_y_radians 1.0472
    z_near 0.1
    z_far 1000
```

### Materials and lighting

Use the **MeshRenderer** inspector to adjust `metallic` and `roughness` between 0 and 1. A value of 0 for metallic
gives a non-metal such as paint or plastic. At 1 the base colour tints the reflection and the diffuse contribution
disappears. Lower roughness gives sharper highlights. Scripts can edit both fields together.

```ts
this.entity.set("MeshRenderer", { metallic: 0.0, roughness: 0.35 });
```

The cooker reads glTF base colour textures and factors, including scalar metallic and roughness. glTF defaults
both factors to 1. Existing engine scenes with missing fields and version 1 `.gscene` files default to metallic 0
and roughness 1. The cooker writes version 2 for `.gscene` only. Recook the original glTF to pick up its factors.

The forward shader combines GGX specular reflections, Smith visibility and Schlick Fresnel with diffuse lighting.
Set `to_light`, `light_color` (linear RGB) and `light_intensity` on
[`RenderWorld`](engine/renderer/include/gengine/renderer/render_world.hh). Custom cameras must supply
`camera_position` in world space alongside `view`. The player, scene viewer and editor already do this.

Lighting uses a small constant ambient contribution. Smooth metals can look dark away from highlights until
environment lighting is available. Metallic-roughness textures, normal maps, shadows and HDR are still pending.

## Making a game

`games/sample` is a complete, small example. A game is a folder in `games` with assets, C++ code and a `CMakeLists.txt`,
added to `games/CMakeLists.txt`:

```cmake
ge_add_game(sample
    TITLE "Sample"
    IDENTIFIER dev.gengine.sample
    ASSETS assets
    SCENE main.scene
    SOURCES src/sample.cc
)
```

Building it makes `sample.app`. After changing a scene or a script, build again; the running editor and app do not reload
files yet.

**Scripts** are TypeScript files in the assets folder. The default export is a class. Every entity whose `Script` component
names the file gets its own instance:

```ts
import { type Entity, type Script } from "gengine";

export default class Rise implements Script {
    private height = 0;

    constructor(private readonly entity: Entity) {}

    update(dt: number): void {
        this.height += dt;
        this.entity.set("Transform", { translation: { x: 0, y: this.height, z: 0 } });
    }
}
```

The build does not check types; your code editor does, or `npx -p typescript tsc -p games/sample`. If you add a C++
component, regenerate the declarations with `cmake --build --preset dev-debug --target sample_types`.

**C++ code** registers components and updates them, in a class derived from
[`GameModule`](engine/runtime/include/gengine/runtime/game_module.hh). See
[`sample.cc`](games/sample/src/sample.cc). The module must be built with the same preset as the program that loads it.

The app is signed for local use only. To give it to others you need an Apple Developer ID and notarization.

### Input

The player polls the window once per frame. Scripts can read `input` in their constructor and `update`. Names are
case-sensitive and checked by TypeScript. See [drive.ts](games/sample/assets/scripts/drive.ts) for movement.

```ts
import { input, type Script } from "gengine";

export default class Controls implements Script {
    update(): void {
        if (input.wasPressed("Space")) console.log("Jump");
        if (input.mouseButtonDown("Right")) console.log(input.mouseDelta());
    }
}
```

Rebuild older C++ modules for ABI version 3 because the layout of `MeshRenderer` changed. Both `fixed_update`
and `update` receive the same read-only frame input. Modules written before version 2 also need the input
parameter on both overrides.

```cpp
// In a GameModule subclass, with gengine/core/log.hh included
void update(ge::scene::World&, ge::f32, const ge::InputState& input) override {
    if (input.was_pressed(ge::Key::Space)) ge::Log::info("Jump");
    if (input.is_down(ge::MouseButton::Right)) {
        ge::Log::info("Motion {}, {}", input.mouse_delta_x(), input.mouse_delta_y());
    }
}
```

Use held keys for continuous actions. Handle presses, releases and deltas in `update` because a frame can have zero or
multiple fixed steps. Mouse position is in window points from the top left. Motion stays unbounded during cursor
capture. Mouse movement and scroll accumulate until the next frame.

## How it fits together

```mermaid
flowchart TD
    editor --> runtime
    player --> runtime
    sandbox --> runtime
    game[game module] -.->|loaded by| player
    game -.->|loaded by| editor
    runtime --> scripting
    scripting --> scene
    scripting --> platform
    runtime --> platform
    runtime --> scene
    runtime --> renderer
    scene --> assets
    renderer --> assets
    renderer --> rhi
    rhi_vulkan -->|implements| rhi
    rhi --> platform
    assets --> core
    platform --> core
```

Dependencies only point downwards. The renderer knows nothing about the ECS: each frame, `runtime` copies what is visible
into a plain "render world" that the renderer draws. No Vulkan type appears in the `rhi` headers, so other backends can be
added behind the same interface.

The [render graph](engine/renderer/include/gengine/renderer/render_graph.hh) compiles once when the renderer is
created. Each pass declares which textures it reads or writes. The compiler orders producers before readers, tracks
each texture's first and last use and plans RHI barriers. A texture can have one writer and multiple readers.

Each frame the caller supplies the actual color and depth textures. The forward pass clears both, draws the scene
and leaves color ready for presentation in the player and scene viewer, sampling in the editor, or readback in
renderer tests. The caller owns texture allocation and resizing.

| Folder | Contents |
|---|---|
| `engine/core` | Math, reflection, errors, logging, GUIDs, file I/O |
| `engine/platform` | Window, input and native file dialogs |
| `engine/rhi`, `engine/rhi_vulkan` | Rendering interface and its Vulkan backend |
| `engine/assets` | Cooked asset formats and loading |
| `engine/renderer` | Render graph and forward pass for a render world |
| `engine/scene` | ECS, components, hierarchy, scene files |
| `engine/scripting` | Runs scripts in QuickJS, and writes their type declarations |
| `engine/runtime` | Application loop, game modules, and the bridge from scene to renderer |
| `editor` | The editor |
| `player` | Runs a cooked game |
| `games/sample` | The sample game, and the assets that the editor and `scene_viewer` use |
| `tools` | `asset_cooker`; `bindgen`, which writes the script type declarations; and `vk_caps`, which checks whether a GPU supports what the engine needs |
| `sandbox` | Small demos |
| `external` | Third-party submodules |

## Development

| Preset | Use |
|---|---|
| `dev-debug` | Everyday development |
| `dev-release` | Optimised, with debug info |
| `asan` | AddressSanitizer and UBSan |
| `ci` | Optimised, warnings are errors |
| `shipping` | Release, profiling compiled out |

```sh
ctest --preset dev-debug            # all tests; the GPU tests need a real GPU and a display
ctest --preset dev-debug -LE gpu    # without the GPU tests, as CI runs them
```

Formatting and linting need the pinned clang tools:

```sh
python3 -m pip install -r tools/requirements-dev.txt
cmake --preset dev-debug                              # again, so CMake finds the tools
cmake --build --preset dev-debug --target format      # or format-check
cmake --build --preset dev-debug --target tidy
```

Every preset except `shipping` includes [Tracy](https://github.com/wolfpld/tracy) instrumentation. To see it, connect the
Tracy 0.15.1 profiler to a running program.

## Roadmap

- [x] Foundation: modules, presets, CI, math library
- [x] Vulkan rendering layer
- [x] ECS, reflection, asset cooker, glTF scenes
- [x] Editor shell and scene files
- [x] C++ game module, TypeScript scripting, standalone player, macOS `.app` packaging
- [x] Keyboard and mouse input for C++ modules and TypeScript scripts
- [x] Render graph and forward pass migration
- [x] Metallic-roughness PBR with scalar factors and direct lighting
- [ ] **Next:** Renderer: material maps, image-based lighting, shadows, HDR and bloom
- [ ] Core: parallel systems, asset hot reload, binary scenes, gamepads
- [ ] Gameplay: physics (Jolt), audio (miniaudio), skeletal animation
- [ ] Editor: gizmos, undo/redo, asset browser, play in editor, prefabs
- [ ] Game features: in-game UI, particles, save games, settings
- [ ] Sample game and v1.0

Windows and Linux ports are planned after v1.0.

## Third-party software and assets

| Dependency | Used for | Licence |
|---|---|---|
| [GLFW](https://github.com/glfw/glfw) | Windows and input | zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) (docking branch) | Editor UI | MIT |
| [volk](https://github.com/zeux/volk) | Vulkan loading | MIT |
| [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) | Vulkan API | Apache-2.0 or MIT |
| [Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | GPU memory | MIT |
| [cgltf](https://github.com/jkuhlmann/cgltf) | glTF import | MIT |
| [stb](https://github.com/nothings/stb) | PNG import | MIT or public domain |
| [QuickJS-ng](https://github.com/quickjs-ng/quickjs) | Running scripts | MIT |
| [esbuild](https://github.com/evanw/esbuild) (build tool, downloaded) | TypeScript to JavaScript | MIT |
| [Tracy](https://github.com/wolfpld/tracy) | Profiling | BSD-3-Clause |
| [doctest](https://github.com/doctest/doctest) | Tests | MIT |

The truck in the demos and screenshots is the Cesium Milk Truck from the
[glTF Sample Assets](https://github.com/KhronosGroup/glTF-Sample-Assets), © 2017 Cesium,
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/legalcode). Its texture was converted to PNG, and the editor
screenshots show tinted copies. Details are in [its licence note](games/sample/assets/LICENSE.md).

## Licence

g_engine itself does not have a licence yet.
