# Run by ge_add_game (Game.cmake) with cmake -P. Makes the .app from nothing, so no file of an earlier build remains.
cmake_minimum_required(VERSION 3.25)

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${output}")
    endif()
endfunction()

set(contents "${APP}/Contents")
file(REMOVE_RECURSE "${APP}")
file(MAKE_DIRECTORY "${contents}/MacOS" "${contents}/PlugIns" "${contents}/Resources/licenses")

file(COPY "${PLAYER}" DESTINATION "${contents}/MacOS")
file(COPY "${MODULE}" DESTINATION "${contents}/PlugIns")
file(GLOB shaders "${SHADERS}/*.spv")
file(COPY ${shaders} DESTINATION "${contents}/Resources/shaders")
if(DRIVER)
    get_filename_component(driver "${DRIVER}" REALPATH)
    file(MAKE_DIRECTORY "${contents}/Frameworks")
    file(COPY_FILE "${driver}" "${contents}/Frameworks/libMoltenVK.dylib")
endif()
foreach(entry IN LISTS LICENSES)
    string(REGEX MATCH "^([^=]+)=(.*)$" _ "${entry}")
    file(COPY_FILE "${CMAKE_MATCH_2}" "${contents}/Resources/licenses/${CMAKE_MATCH_1}.txt")
endforeach()

run("${COOKER}" "${ASSETS}" "${contents}/Resources/cooked")

get_filename_component(module "${MODULE}" NAME)
file(WRITE "${contents}/Resources/game.txt" "title ${TITLE}\nscene ${SCENE}\nmodule ../PlugIns/${module}\n")

set(minimum "")
if(MIN_MACOS)
    set(minimum "    <key>LSMinimumSystemVersion</key>\n    <string>${MIN_MACOS}</string>\n")
endif()
file(WRITE "${contents}/Info.plist" "<?xml version=\"1.0\" encoding=\"UTF-8\"?>
<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">
<plist version=\"1.0\">
<dict>
    <key>CFBundleExecutable</key>
    <string>player</string>
    <key>CFBundleIdentifier</key>
    <string>${IDENTIFIER}</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>${TITLE}</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>${VERSION}</string>
    <key>CFBundleVersion</key>
    <string>${VERSION}</string>
${minimum}    <key>NSHighResolutionCapable</key>
    <true/>
</dict>
</plist>
")

# macOS runs nothing unsigned on Apple silicon. This signature is for this Mac only ("ad hoc"); giving the game to
# others needs a Developer ID and notarization. Inner files first: the outer signature covers them.
file(GLOB nested "${contents}/Frameworks/*" "${contents}/PlugIns/*")
foreach(item IN LISTS nested ITEMS "${APP}")
    run(codesign --force --sign - "${item}")
endforeach()
