cmake_minimum_required(VERSION 3.24)
project(Texte2Graff VERSION 1.0.0 LANGUAGES C CXX)

# Texte2Graff : source FFGL pour Resolume Arena.
# - Windows (cross-compilation MinGW, preset win64) : la DLL du plugin.
# - Linux (preset linux) : le cœur, ses tests et le banc de rendu EGL hors écran.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(T2G_SANITIZE "AddressSanitizer + UBSan (Linux, tests)" OFF)

include(FetchContent)
set(FETCHCONTENT_QUIET ON)

# --- Dépendances, versions figées ---------------------------------------------------------
# SDK FFGL de Resolume : on n'en compile que les sources nécessaires (pas son CMakeLists).
FetchContent_Declare(ffgl
  URL https://github.com/resolume/ffgl/archive/5b6e07840277df9ec35a228b9eb067636316350f.tar.gz
  SOURCE_SUBDIR _aucun)
# GLEW : l'archive de version contient glew.c déjà généré.
FetchContent_Declare(glew
  URL https://github.com/nigels-com/glew/releases/download/glew-2.2.0/glew-2.2.0.tgz
  SOURCE_SUBDIR _aucun)
FetchContent_Declare(freetype
  URL https://github.com/freetype/freetype/archive/refs/tags/VER-2-13-3.tar.gz)

set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(ffgl glew freetype)

# --- Options communes à notre code ----------------------------------------------------------
add_library(t2g_options INTERFACE)
if(MSVC)
  target_compile_options(t2g_options INTERFACE /W4 /utf-8)
else()
  target_compile_options(t2g_options INTERFACE -Wall -Wextra -Wno-unused-parameter)
endif()
if(WIN32)
  target_compile_definitions(t2g_options INTERFACE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
endif()
if(T2G_SANITIZE AND NOT WIN32)
  target_compile_options(t2g_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(t2g_options INTERFACE -fsanitize=address,undefined)
endif()

# --- GLEW statique ------------------------------------------------------------------------
add_library(t2g_glew STATIC ${glew_SOURCE_DIR}/src/glew.c)
target_include_directories(t2g_glew SYSTEM PUBLIC ${glew_SOURCE_DIR}/include)
target_compile_definitions(t2g_glew PUBLIC GLEW_STATIC GLEW_NO_GLU)
if(WIN32)
  target_link_libraries(t2g_glew PUBLIC opengl32)
else()
  # Banc de test : contexte EGL sans fenêtre (Mesa llvmpipe).
  find_package(OpenGL REQUIRED COMPONENTS OpenGL EGL)
  target_compile_definitions(t2g_glew PUBLIC GLEW_EGL)
  target_link_libraries(t2g_glew PUBLIC OpenGL::OpenGL OpenGL::EGL)
endif()

# --- Cœur : texte, polices, mise en page, simulation (sans OpenGL) ----------------------------
add_library(t2g_core STATIC
  src/core/text.cpp
  src/core/font_relief.cpp
  src/core/skeleton.cpp
  src/core/font_ttf.cpp
  src/core/tag.cpp
  src/core/engine.cpp)
target_include_directories(t2g_core PUBLIC src)
target_link_libraries(t2g_core PUBLIC t2g_options PRIVATE freetype)

# --- Rendu OpenGL 4.1 -----------------------------------------------------------------------
add_library(t2g_render STATIC src/render/renderer.cpp)
target_link_libraries(t2g_render PUBLIC t2g_core t2g_glew)

# --- Plugin FFGL (Windows) ------------------------------------------------------------------
if(WIN32)
  set(FFGL_LIB ${ffgl_SOURCE_DIR}/source/lib)
  add_library(Texte2Graff SHARED
    src/plugin/Texte2Graff.cpp
    ${FFGL_LIB}/ffgl/FFGL.cpp
    ${FFGL_LIB}/ffgl/FFGLLog.cpp
    ${FFGL_LIB}/ffgl/FFGLPluginInfo.cpp
    ${FFGL_LIB}/ffgl/FFGLPluginInfoData.cpp
    ${FFGL_LIB}/ffgl/FFGLPluginManager.cpp
    ${FFGL_LIB}/ffgl/FFGLPluginSDK.cpp
    ${FFGL_LIB}/ffgl/FFGLThumbnailInfo.cpp)
  target_include_directories(Texte2Graff SYSTEM PRIVATE ${FFGL_LIB})
  target_link_libraries(Texte2Graff PRIVATE t2g_render t2g_core)
  set_target_properties(Texte2Graff PROPERTIES PREFIX "" OUTPUT_NAME "Texte2Graff")
  if(NOT MSVC)
    # Le SDK FFGL n'est pas écrit pour nos avertissements.
    set_source_files_properties(
      ${FFGL_LIB}/ffgl/FFGL.cpp ${FFGL_LIB}/ffgl/FFGLLog.cpp ${FFGL_LIB}/ffgl/FFGLPluginInfo.cpp
      ${FFGL_LIB}/ffgl/FFGLPluginInfoData.cpp ${FFGL_LIB}/ffgl/FFGLPluginManager.cpp
      ${FFGL_LIB}/ffgl/FFGLPluginSDK.cpp ${FFGL_LIB}/ffgl/FFGLThumbnailInfo.cpp
      PROPERTIES COMPILE_OPTIONS "-w")
    target_link_options(Texte2Graff PRIVATE -static -s)
  endif()
endif()

# --- Tests et banc de rendu (Linux) -----------------------------------------------------------
if(NOT WIN32)
  enable_testing()
  add_executable(t2g_tests tests/test_core.cpp)
  target_link_libraries(t2g_tests PRIVATE t2g_core)
  add_test(NAME core COMMAND t2g_tests ${CMAKE_SOURCE_DIR}/build/fonts)

  add_executable(t2g_soak tests/soak.cpp)
  target_link_libraries(t2g_soak PRIVATE t2g_core)
  add_test(NAME soak COMMAND t2g_soak 1800)

  add_executable(t2g_harness tests/harness.cpp tests/png.cpp)
  target_link_libraries(t2g_harness PRIVATE t2g_render)
endif()
