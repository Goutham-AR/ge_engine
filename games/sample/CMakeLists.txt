# M4 exit test: a scene made in the editor, a C++ component and a TypeScript script, packaged as an app.
ge_add_game(sample
    TITLE "Sample"
    IDENTIFIER dev.gengine.sample
    ASSETS assets
    SCENE main.scene
    SOURCES src/sample.cc
    LICENSES assets/LICENSE.md
)
