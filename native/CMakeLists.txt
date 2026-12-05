cmake_minimum_required(VERSION 3.21)
project(PalmPlayQt VERSION 2.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Multimedia)
qt_standard_project_setup(REQUIRES 6.8)
qt_add_executable(PalmPlay WIN32 src/main.cpp src/GestureCamera.cpp src/GestureCamera.h src/HandModel.cpp src/HandModel.h src/CaptionTrack.cpp src/CaptionTrack.h src/PlaybackLifecycle.h)
target_sources(PalmPlay PRIVATE tests/SmokeCases.cpp tests/SmokeCases.h tests/PlaylistSmoke.h)
qt_add_resources(PalmPlay palm_qml PREFIX "/" FILES qml/Main.qml)
target_link_libraries(PalmPlay PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia)
target_include_directories(PalmPlay PRIVATE vendor/include)
if(MSVC)
    target_compile_options(PalmPlay PRIVATE /utf-8)
endif()

# Ship the existing local sample beside the executable, rather than streaming
# it or adding media data to the executable's memory-mapped resources.
add_custom_command(TARGET PalmPlay POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/demo.mp4"
        "$<TARGET_FILE_DIR:PalmPlay>/Dusk Orbit.mp4"
    VERBATIM
)

include(CTest)
if(BUILD_TESTING)
    add_executable(palmplay_gesture_state_test tests/gesture-state.cpp)
    add_test(NAME gesture_state COMMAND palmplay_gesture_state_test)
endif()
