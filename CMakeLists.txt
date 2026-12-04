cmake_minimum_required(VERSION 3.21)
project(QtMiniEngine VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(MSVC)
    add_compile_options(/utf-8)   # 原始碼含中文字串，MSVC 需要指定 UTF-8
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Qml)
find_package(Qt6 QUIET COMPONENTS Multimedia)   # 選用：有裝才會有音效

# ------------------------------------------------------------------ 引擎核心（編輯器與 Player 共用）
add_library(MiniEngineCore STATIC
    engine/Property.h        engine/Property.cpp
    engine/Component.h       engine/Component.cpp
    engine/Components.h      engine/Components.cpp
    engine/GameObject.h      engine/GameObject.cpp
    engine/Scene.h           engine/Scene.cpp
    engine/Project.h         engine/Project.cpp
    engine/Log.h             engine/Log.cpp
    engine/Input.h           engine/Input.cpp
    engine/Assets.h          engine/Assets.cpp
    engine/Physics.h         engine/Physics.cpp
    engine/Renderer.h        engine/Renderer.cpp
    engine/Prefab.h          engine/Prefab.cpp
    engine/Audio.h           engine/Audio.cpp
    engine/ScriptApi.h
    engine/GameRuntime.h     engine/GameRuntime.cpp
    engine/GameView.h        engine/GameView.cpp
)
target_include_directories(MiniEngineCore PUBLIC engine)
target_link_libraries(MiniEngineCore PUBLIC Qt6::Widgets Qt6::Qml)
if(TARGET Qt6::Multimedia)
    target_link_libraries(MiniEngineCore PUBLIC Qt6::Multimedia)
    target_compile_definitions(MiniEngineCore PUBLIC QME_HAS_AUDIO)
    message(STATUS "QtMiniEngine: 音效已啟用（Qt Multimedia）")
else()
    message(STATUS "QtMiniEngine: 找不到 Qt Multimedia，音效停用")
endif()

# ------------------------------------------------------------------ Player（打包時被複製成遊戲執行檔）
add_executable(QtMiniPlayer MACOSX_BUNDLE WIN32 player/main.cpp)
target_link_libraries(QtMiniPlayer PRIVATE MiniEngineCore)
set_target_properties(QtMiniPlayer PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "QtMiniPlayer"
    MACOSX_BUNDLE_GUI_IDENTIFIER "net.qtminiengine.player"
    MACOSX_BUNDLE_BUNDLE_VERSION "1.0"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0")

# ------------------------------------------------------------------ 編輯器
add_executable(QtMiniEditor MACOSX_BUNDLE WIN32
    editor/main.cpp
    editor/MainWindow.h      editor/MainWindow.cpp
    editor/SceneView.h       editor/SceneView.cpp
    editor/HierarchyPanel.h  editor/HierarchyPanel.cpp
    editor/InspectorPanel.h  editor/InspectorPanel.cpp
    editor/ScriptEditor.h    editor/ScriptEditor.cpp
    editor/BuildDialog.h     editor/BuildDialog.cpp
    editor/Builder.h         editor/Builder.cpp
    editor/ProjectHub.h      editor/ProjectHub.cpp
    editor/ProjectSettingsDialog.h editor/ProjectSettingsDialog.cpp
    editor/AssetIcons.h      editor/AssetIcons.cpp
    editor/TilePalette.h     editor/TilePalette.cpp
    editor/ProfilerPanel.h   editor/ProfilerPanel.cpp
)
target_link_libraries(QtMiniEditor PRIVATE MiniEngineCore)
set_target_properties(QtMiniEditor PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "QtMiniEditor"
    MACOSX_BUNDLE_GUI_IDENTIFIER "net.qtminiengine.editor")
add_dependencies(QtMiniEditor QtMiniPlayer)   # 編輯器打包時需要 Player

# 告訴編輯器：專案範本在哪、Qt 的 bin（macdeployqt / windeployqt）在哪
target_compile_definitions(QtMiniEditor PRIVATE
    QME_TEMPLATES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/templates"
    QME_PLAYER_BUILD_PATH="$<TARGET_FILE:QtMiniPlayer>")
if(TARGET Qt6::qmake)
    target_compile_definitions(QtMiniEditor PRIVATE QME_QT_BIN_DIR="$<TARGET_FILE_DIR:Qt6::qmake>")
endif()
