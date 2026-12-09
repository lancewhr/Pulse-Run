cmake_minimum_required(VERSION 3.16)
project(pulse_run LANGUAGES CXX C)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets OpenGL)

add_library(pulse_audio STATIC src/game_audio.cpp)
set_target_properties(pulse_audio PROPERTIES AUTOMOC OFF)
target_include_directories(pulse_audio PUBLIC src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(pulse_audio PUBLIC Qt6::Core)
if(WIN32)
    target_link_libraries(pulse_audio PRIVATE winmm)
elseif(APPLE)
    target_link_libraries(pulse_audio PRIVATE "-framework AudioToolbox")
endif()
qt6_add_resources(pulse_audio Audio PREFIX "/" FILES
    resources/audio/cyber_pulse.wav resources/audio/failure.wav resources/audio/victory.wav
)

add_library(pulse_core src/physics.cpp src/particles.cpp src/shatter.cpp src/simulation.cpp)
set_target_properties(pulse_core PROPERTIES AUTOMOC OFF)
target_include_directories(pulse_core PUBLIC src ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(pulse_core PRIVATE /W4)
else()
    target_compile_options(pulse_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(StaticGLEW STATIC glew/src/glew.c)
target_include_directories(StaticGLEW PUBLIC glew/include)
target_compile_definitions(StaticGLEW PUBLIC GLEW_STATIC)
if(WIN32)
    target_link_libraries(StaticGLEW PUBLIC opengl32)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(StaticGLEW PUBLIC OpenGL::GL)
endif()

add_executable(pulse_run
    src/main.cpp src/window.cpp src/window.h src/viewport.cpp src/viewport.h src/context_cleanup.cpp src/demo_capture.cpp
    src/particle_renderer.cpp src/particle_renderer.h
    src/camera.cpp src/renderer.cpp src/camera/camerapath.cpp src/rendering/hdrtarget.cpp
    src/shapes/Cube.cpp src/shapes/Cone.cpp src/shapes/Cylinder.cpp src/shapes/Sphere.cpp
)
target_link_libraries(pulse_run PRIVATE pulse_core pulse_audio StaticGLEW Qt6::Widgets Qt6::OpenGLWidgets Qt6::OpenGL)
qt6_add_resources(pulse_run Shaders PREFIX "/" FILES
    resources/shaders/default.vert resources/shaders/default.frag
    resources/shaders/particle.vert resources/shaders/particle.frag
    resources/shaders/display.vert resources/shaders/display.frag
    resources/shaders/bloom_extract.frag resources/shaders/bloom_blur.frag
)
if(MINGW)
    target_compile_options(pulse_run PRIVATE -Wno-volatile)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(pulse_core_tests tests/core_tests.cpp)
    set_target_properties(pulse_core_tests PROPERTIES AUTOMOC OFF)
    target_link_libraries(pulse_core_tests PRIVATE pulse_core)
    add_test(NAME physics_and_particles COMMAND pulse_core_tests)
    add_executable(pulse_audio_tests tests/audio_tests.cpp)
    set_target_properties(pulse_audio_tests PROPERTIES AUTOMOC OFF)
    target_link_libraries(pulse_audio_tests PRIVATE pulse_audio)
    add_test(NAME audio_lifecycle COMMAND pulse_audio_tests)
endif()
