cmake_minimum_required(VERSION 3.6)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

set(APP_NAME SpireEchoes)
project(${APP_NAME})

# Engine location: override with -DCOCOS2DX_ROOT=<path>. By default the engine
# sits in the repository root (see scripts/setup_from_scratch.sh).
if(NOT DEFINED COCOS2DX_ROOT)
  set(COCOS2DX_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d-x-cocos2d-x-3.17.2)
endif()

if(NOT DEFINED BUILD_ENGINE_DONE)
  set(COCOS2DX_ROOT_PATH ${COCOS2DX_ROOT})
  set(CMAKE_MODULE_PATH ${COCOS2DX_ROOT_PATH}/cmake/Modules/)

  include(CocosBuildSet)
  add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)
endif()

set(GAME_RES_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}/Resources")
file(GLOB_RECURSE GAME_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.h")
set(GAME_SOURCE
    Classes/app/app_delegate.cc
    Classes/combat/battle.cc
    Classes/combat/battle_log.cc
    Classes/combat/card.cc
    Classes/combat/combatant.cc
    Classes/combat/deck.cc
    Classes/combat/enemy.cc
    Classes/combat/hero.cc
    Classes/combat/relic.cc
    Classes/combat/relic_manager.cc
    Classes/gallery/card_catalog.cc
    Classes/gallery/deck_library.cc
    Classes/run/hero_roster.cc
    Classes/coop/coop_game.cc
    Classes/run/run.cc
    Classes/sandbox/enemy_catalog.cc
    Classes/sandbox/map_def.cc
    Classes/sandbox/map_library.cc
    Classes/ui/battle_layout.cc
    Classes/ui/card_view.cc
    Classes/ui/hero_card.cc
    Classes/ui/horizontal_scroll_area.cc
    Classes/ui/hp_bar.cc
    Classes/ui/map_viewport.cc
    Classes/ui/menu_button.cc
    Classes/ui/relic_view.cc
    Classes/ui/result_view.cc
    Classes/ui/reward_view.cc
    Classes/ui/target_zone.cc
    Classes/ui/text_input.cc
    Classes/ui/scene_widgets.cc
    Classes/ui/scroll_area.cc
    Classes/scenes/card_gallery_scene.cc
    Classes/scenes/custom_deck_scene.cc
    Classes/scenes/custom_hero_scene.cc
    Classes/scenes/deck_scene.cc
    Classes/scenes/enemy_gallery_scene.cc
    Classes/scenes/map_editor_scene.cc
    Classes/scenes/map_layout.cc
    Classes/scenes/map_select_scene.cc
    Classes/scenes/node_editor_scene.cc
    Classes/scenes/rebuildable_scene.cc
    Classes/scenes/relic_gallery_scene.cc
    Classes/scenes/sandbox_scene.cc
    Classes/scenes/scene_manager.cc
    Classes/scenes/session.cc
    Classes/scenes/main_menu_scene.cc
    Classes/scenes/character_select_scene.cc
    Classes/scenes/game_scene.cc
    Classes/scenes/level_map_scene.cc
    Classes/scenes/settings_scene.cc
    Classes/scenes/shop_scene.cc
    Classes/scenes/multiplayer_scene.cc)

if(WIN32)
  list(APPEND GAME_SOURCE proj.win32/main.cc)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  list(APPEND GAME_SOURCE
      proj.linux/main.cc
      compat/finite_math_compat.c)
else()
  message(FATAL_ERROR "This project currently supports Windows and Linux.")
endif()

add_executable(${APP_NAME} ${GAME_SOURCE} ${GAME_HEADERS})

target_link_libraries(${APP_NAME} cocos2d)
target_include_directories(${APP_NAME} PRIVATE Classes)

# Engine headers are ill-formed in C++20 (e.g. Vector<T>() constructors), so
# game code and the project style guide target C++17.
set_target_properties(${APP_NAME} PROPERTIES
                      CXX_STANDARD 17
                      CXX_STANDARD_REQUIRED ON
                      CXX_EXTENSIONS OFF)
if(MSVC)
  target_compile_options(${APP_NAME} PRIVATE /utf-8)
endif()
setup_cocos_app_config(${APP_NAME})
if(WIN32)
  cocos_copy_target_dll(${APP_NAME})
  target_link_libraries(${APP_NAME} Ws2_32)
endif()
set(APP_RES_DIR "$<TARGET_FILE_DIR:${APP_NAME}>/Resources")
cocos_copy_target_res(${APP_NAME} COPY_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
