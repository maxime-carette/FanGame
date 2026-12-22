cmake_minimum_required(VERSION 3.26)

# Configurations :
#   Debug          : console, lancement d'un stage en parametre
#   Release        : sans fenetre console
#   ReleaseConsole : identique a Release, mais avec la console (pour voir les erreurs)
set(CMAKE_CONFIGURATION_TYPES "Debug;Release;ReleaseConsole" CACHE STRING "" FORCE)

# C en plus du C++ : SFML et FreeType compilent du C, il leur faut les flags de ReleaseConsole.
project(PokemonEmblem LANGUAGES C CXX)

# ReleaseConsole reprend les reglages de Release.
foreach(lang C CXX)
    set(CMAKE_${lang}_FLAGS_RELEASECONSOLE "${CMAKE_${lang}_FLAGS_RELEASE}")
endforeach()
foreach(kind EXE SHARED MODULE STATIC)
    set(CMAKE_${kind}_LINKER_FLAGS_RELEASECONSOLE "${CMAKE_${kind}_LINKER_FLAGS_RELEASE}")
endforeach()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# Dependances (telechargees au premier configure)
# ---------------------------------------------------------------------------
include(FetchContent)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_AUDIO OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.0.1
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM)

FetchContent_Declare(EnTT
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG v3.14.0
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM)

FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    EXCLUDE_FROM_ALL
    SYSTEM)

FetchContent_Declare(pugixml
    GIT_REPOSITORY https://github.com/zeux/pugixml.git
    GIT_TAG v1.14
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM)

FetchContent_MakeAvailable(SFML EnTT json pugixml)

# ---------------------------------------------------------------------------
# Coeur du jeu (bibliotheque partagee entre le jeu et les tests)
# ---------------------------------------------------------------------------
add_library(pe_core STATIC
    src/ActionStateHelper.cpp
    src/AnimationHelper.cpp
    src/AttackHelper.cpp
    src/CinematicStage.cpp
    src/CombatStage.cpp
    src/CameraHelper.cpp
    src/CombatCamera.cpp
    src/Database.cpp
    src/EnemyTurn.cpp
    src/DialogueHelper.cpp
    src/ai/AiArchetypes.cpp
    src/ai/AiHelper.cpp
    src/ai/AiScoreHelper.cpp
    src/ai/EnemyAi.cpp
    src/ai/EnemyAiFactory.cpp
    src/ai/Stage01Ai.cpp
    src/FadeHelper.cpp
    src/PropHelper.cpp
    src/ShakeHelper.cpp
    src/Game.cpp
    src/InputLock.cpp
    src/MapLoader.cpp
    src/CursorHelper.cpp
    src/InputManager.cpp
    src/MovementHelper.cpp
    src/Interface.cpp
    src/ui/UiDraw.cpp
    src/ui/StageTitle.cpp
    src/ui/PokemonCombatInfo.cpp
    src/ui/PrevisionInfo.cpp
    src/PhaseHelper.cpp
    src/PokemonFactory.cpp
    src/PortraitHelper.cpp
    src/RangeHelper.cpp
    src/Renderer.cpp
    src/Resources.cpp
    src/StageCommon.cpp
    src/TypeHelper.cpp)

target_include_directories(pe_core PUBLIC include)
target_link_libraries(pe_core PUBLIC
    SFML::Graphics
    EnTT::EnTT
    nlohmann_json::nlohmann_json
    pugixml::pugixml)

if(MSVC)
    target_compile_options(pe_core PUBLIC /W4 /utf-8 /permissive-)
else()
    target_compile_options(pe_core PUBLIC -Wall -Wextra)
endif()

# ---------------------------------------------------------------------------
# Jeu
# ---------------------------------------------------------------------------
add_executable(PokemonEmblem src/main.cpp)
target_link_libraries(PokemonEmblem PRIVATE pe_core)

# Release : application fenetree, pas de console. main() reste le point d'entree.
if(MSVC)
    target_link_options(PokemonEmblem PRIVATE
        $<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup>)
endif()

# Copie res/ a cote de l'executable
add_custom_command(TARGET PokemonEmblem POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            ${CMAKE_SOURCE_DIR}/res $<TARGET_FILE_DIR:PokemonEmblem>/res)

set_target_properties(PokemonEmblem PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT PokemonEmblem)

# ---------------------------------------------------------------------------
# Tests (sans framework)
# ---------------------------------------------------------------------------
add_executable(pe_tests tests/tests.cpp)
target_link_libraries(pe_tests PRIVATE pe_core)
target_compile_definitions(pe_tests PRIVATE PE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
