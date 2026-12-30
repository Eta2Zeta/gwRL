cmake_minimum_required(VERSION 3.20)

project(gw_simplified_china LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    # Read the UTF-8 sources as UTF-8, not the system code page.
    add_compile_options(/utf-8)
endif()

add_library(gw_engine STATIC
    src/campaign_runtime.cpp
    src/world/setup.cpp
    src/world/french_moves.cpp
    src/world/cooperation.cpp
    src/world/japan.cpp
    src/world/expeditions.cpp
    src/world/operations.cpp
    src/world/supply.cpp
    src/world/passage.cpp
    src/world/commerce.cpp
    src/world/victory.cpp
    src/world/succession.cpp
    src/world/diplomacy.cpp
    src/world/relations.cpp
    src/world/economy.cpp
    src/world/production.cpp
    src/world/catalog.cpp
    src/world/rules.cpp
    src/campaign_audit.cpp
    src/campaign_actions.cpp
    src/campaign_env.cpp
    src/campaign_objective.cpp
    src/campaign_setup.cpp
    src/campaign_state.cpp
    src/catalog.cpp
    src/movement.cpp
    src/economy.cpp
    src/economy_lendlease.cpp
    src/land_combat.cpp
    src/air.cpp
    src/naval.cpp
    src/naval_movement.cpp
    src/naval_combat.cpp
    src/naval_operations.cpp
    src/politics.cpp
    src/politics_influence.cpp
    src/politics_warlords.cpp
    src/inference_client.cpp
    src/python_random.cpp
    src/search.cpp
    src/simple_json.cpp
    src/zone_encoding.cpp
    src/zone_orders.cpp
)

target_include_directories(gw_engine PUBLIC include)
target_compile_definitions(gw_engine PRIVATE GWRL_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(world_engine tools/world_engine.cpp)
target_link_libraries(world_engine PRIVATE gw_engine)

add_executable(campaign_benchmark tools/campaign_benchmark.cpp)
target_link_libraries(campaign_benchmark PRIVATE gw_engine)
target_compile_definitions(campaign_benchmark PRIVATE GWRL_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

include(CTest)
if(BUILD_TESTING)
    foreach(test_name world world_relations world_objectives world_surrender world_fleets world_production campaign_state campaign_runtime campaign_setup campaign_env campaign_action_interface training_action_progress zone_orders training_battle_clearing campaign_reward campaign_integration catalog politics politics_influence politics_warlords movement economy land_combat land_truce air air_logistics air_integration air_mission naval_movement naval_combat naval_operations json_integrity zone_encoding names)
        add_executable(${test_name}_tests tests/${test_name}_tests.cpp)
        target_link_libraries(${test_name}_tests PRIVATE gw_engine)
        target_compile_definitions(${test_name}_tests PRIVATE GWRL_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME ${test_name} COMMAND ${test_name}_tests)
        set_tests_properties(${test_name} PROPERTIES TIMEOUT 30)
    endforeach()
endif()
