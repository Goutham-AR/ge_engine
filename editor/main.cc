#include "editor_app.hh"

int main() {  // NOLINT(bugprone-exception-escape)
    ge::editor::EditorApp app(GE_SHADER_DIR, GE_COOKED_DIR);
    const int code = app.run();
    return code != 0 ? code : app.exit_code();
}
