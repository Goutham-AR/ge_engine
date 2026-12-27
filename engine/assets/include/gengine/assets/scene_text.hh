#pragma once

// The syntax of .scene files. This layer knows entities, component names and fields as text, but not which components
// exist; gengine/scene/scene_text_io.hh turns the result into a world. Example:
//
//   gengine-scene 1
//
//   entity 3f9c2a7b10d4e865
//     parent 91be04d27c5a1f38
//     Name
//       value "wheel_front"

#include <string>
#include <string_view>
#include <vector>

#include "gengine/core/error.hh"
#include "gengine/core/field_value.hh"
#include "gengine/core/types.hh"

namespace ge::assets {
    // Line numbers start at 1 and are ignored when writing.
    struct SceneTextField {
        std::string name;
        std::string value;  // as written in the file; see parse_value
        u32 line = 0;
    };

    struct SceneTextComponent {
        std::string type;
        u32 line = 0;
        std::vector<SceneTextField> fields;
    };

    struct SceneTextEntity {
        u64 id = 0;      // never 0 in a file
        u64 parent = 0;  // 0: a root
        u32 line = 0;
        std::vector<SceneTextComponent> components;
    };

    struct SceneText {
        std::vector<SceneTextEntity> entities;
    };

    // Entities are written in the order of their ids, so equal scenes give identical bytes.
    std::string write_scene_text(const SceneText& scene);
    // Entities stay in file order. Every id is unique, every parent is in the file, and there are no parent cycles.
    // Errors are InvalidArgument and name the line. Accepts CRLF line endings and blank lines.
    Result<SceneText> parse_scene_text(std::string_view text);

    // The shortest text that parse_value reads back to exactly the same value.
    std::string format_value(const FieldValue& value);
    // InvalidArgument if the text is not a value of that kind. Numbers must be finite.
    Result<FieldValue> parse_value(FieldKind kind, std::string_view text);
}  // namespace ge::assets
