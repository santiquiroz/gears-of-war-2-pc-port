# Gears of War 2, Windows build.
#
# The recompiled game code in generated/ is produced from your own default.xex by
# `rexglue codegen` and is not part of this repository. scripts/build.ps1 does the whole sequence.

cmake_minimum_required(VERSION 3.25)
project(gow2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Written by `rexglue codegen`.
include(generated/rexglue.cmake)

set(GOW2_SOURCES
    src/main.cpp
    src/gow2_coalesced.cpp
    src/gow2_voice_language.cpp
    src/gow2_voice_language_setup.cpp
    src/gow2_sha_table.cpp
    src/gow2_sha256.cpp
    src/gow2_update_install_core.cpp
    src/gow2_process.cpp
    src/gow2_gpu_pick.cpp
    src/gow2_vulkan_probe.cpp
    src/gow2_native_frontend.cpp
    src/gow2_mouse_aim.cpp
    src/gow2_mouse_turrets.cpp
    src/gow2_mouse_turrets_plan.cpp
    src/gow2_gyro.cpp
    src/gow2_key_names.cpp
    src/gow2_native_bindings.cpp
    src/gow2_native_keys.cpp
    src/gow2_xam_input_guard.cpp
    src/gow2_utf8_guard.cpp
    src/gow2_crash_watch.cpp
    src/gow2_game_patches.cpp
    src/gow2_machine_xuid.cpp
    src/gow2_save_dir.cpp
    src/gow2_save_dir_setting.cpp
    src/gow2_script_patches.cpp
    src/gow2_script_patch_table.cpp
    src/gow2_script_patch_survival.cpp
    src/gow2_script_patch_body_table.cpp
    src/gow2_script_patch_requests_table.cpp
    src/gow2_script_patch_hook.cpp
    src/gow2_script_patch_stack.cpp
    src/gow2_coop_census.cpp
    src/gow2_coop_scenes.cpp
    src/gow2_coop_leash_plan.cpp
    src/gow2_coop_leash.cpp
    src/gow2_coop_pull.cpp
    src/gow2_coop_tanks.cpp
    src/gow2_coop_escort_plan.cpp
    src/gow2_coop_escort.cpp
    src/gow2_coop_requests_plan.cpp
    src/gow2_coop_requests.cpp
    src/gow2_cine_hint_plan.cpp
    src/gow2_cine_hint.cpp
    src/gow2_test_input.cpp
    src/gow2_test_input_hook.cpp
    # Stage 2 test tooling (d-tools): dev only, every piece off unless its gow2_dev_* setting is set.
    src/gow2_engine_tick_hook.cpp
    src/gow2_dev_commands.cpp
    src/gow2_dev_guest_calls.cpp
    src/gow2_dev_commands_hook.cpp
    src/gow2_dev_host_verbs.cpp
    src/gow2_dev_map_change.cpp
    src/gow2_dev_cheats.cpp
    src/gow2_dev_cheats_table.cpp
    src/gow2_unlock_chapters.cpp
    src/gow2_unlock_chapters_table.cpp
    # In-game PC Options menu (src/gow2_options_*), its saving, actions and the settings it adds.
    src/gow2_toml_edit.cpp
    src/gow2_user_config.cpp
    src/gow2_options_catalog.cpp
    src/gow2_options_model.cpp
    src/gow2_options_input.cpp
    src/gow2_options_values.cpp
    src/gow2_options_values_text.cpp
    src/gow2_options_actions.cpp
    src/gow2_host_line.cpp
    src/gow2_restart_args.cpp
    src/gow2_options_overlay.cpp
    src/gow2_host_ui.cpp
    src/gow2_fps_cap.cpp
    src/gow2_gpu_wait.cpp
    src/gow2_idle_worker.cpp
    src/gow2_audio_volume.cpp
    src/gow2_frame_stats.cpp
    src/gow2_fps_counter.cpp
    src/gow2_prompt_scan.cpp
    src/gow2_keycaps.cpp
    src/gow2_atlas_image.cpp
    src/gow2_prompt_swap.cpp
    src/gow2_input_activity.cpp
    src/gow2_widescreen.cpp
    src/gow2_toast.cpp
    src/gow2_mods.cpp
)

# The exe icon. CMake already turns on RC for clang on Windows; enable_language makes it explicit.
# The .rc names the .ico by path, so OBJECT_DEPENDS rebuilds the resource when the icon changes.
if(WIN32)
    enable_language(RC)
    list(APPEND GOW2_SOURCES src/gow2.rc src/gow2_update_check.cpp
        src/gow2_update_install.cpp src/gow2_disc_install.cpp
        src/gow2_texture_pack_builder.cpp src/gow2_agility.cpp)
    set_source_files_properties(src/gow2.rc PROPERTIES
        OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/gow2.ico)
elseif(UNIX AND NOT APPLE)
    # The Windows guards rewrite x86 thunks in rexruntime.dll or rely on SEH. Linux loads
    # librexruntime.so like Android, so it takes the Android stand-ins (android/gamelibs).
    list(REMOVE_ITEM GOW2_SOURCES src/gow2_xam_input_guard.cpp src/gow2_utf8_guard.cpp
        src/gow2_crash_watch.cpp)
    list(APPEND GOW2_SOURCES android/gamelibs/gow2_android_glue.cpp src/gow2_update_check.cpp
        src/gow2_update_install.cpp)
endif()

add_executable(gow2 WIN32 ${GOW2_SOURCES})

rexglue_setup_target(gow2 GPU_PLUGINS xenos)
if(TARGET imgui)
    # A source-tree SDK (REXSDK_DIR) links imgui privately into rexruntime; the installed SDK
    # ships its headers in its include folder.
    target_include_directories(gow2 PRIVATE "$<TARGET_PROPERTY:imgui,INTERFACE_INCLUDE_DIRECTORIES>")
endif()
if(WIN32)
    target_link_libraries(gow2 PRIVATE winhttp shell32)
endif()
if(UNIX)
    target_link_libraries(gow2 PRIVATE ${CMAKE_DL_LIBS})
endif()

# Native renderer phase 0 (docs/NATIVE_RENDERER_STUDY.md): counting hooks on the PM4-emitting functions.
option(GOW2_NATIVE_PROBE "Build the native renderer identification probe (development only)" OFF)
if(GOW2_NATIVE_PROBE)
    target_sources(gow2 PRIVATE tools/native/native_probe.cpp)
    # The probe hooks the same functions as src/gow2_native_frontend.cpp, which then compiles to nothing.
    target_compile_definitions(gow2 PRIVATE GOW2_NATIVE_PROBE_BUILD)
    target_include_directories(gow2 PRIVATE src)
endif()

# Shown in the PC Options menu; scripts/package.ps1 names the release zip with the same version.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" GOW2_VERSION LIMIT_COUNT 1)
if(NOT GOW2_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "VERSION must contain an x.y.z port version; got '${GOW2_VERSION}'")
endif()
target_compile_definitions(gow2 PRIVATE GOW2_VERSION="${GOW2_VERSION}")

# Host-side test of the script patcher on synthetic guest memory (no game data). Not part of the
# default build: cmake --build <dir> --target gow2_script_patch_test, then run the exe.
add_executable(gow2_script_patch_test EXCLUDE_FROM_ALL
    tools/tests/script_patch_core_test.cpp
    src/gow2_script_patch_stack.cpp
    src/gow2_script_patches.cpp
    src/gow2_script_patch_table.cpp
    src/gow2_script_patch_body_table.cpp
    src/gow2_script_patch_requests_table.cpp
)
target_include_directories(gow2_script_patch_test PRIVATE src)

# Host-side test of the Stage 2 survival rows (group A) on synthetic guest memory. Not part of the
# default build: cmake --build <dir> --target gow2_script_patch_survival_test, then run the exe.
add_executable(gow2_script_patch_survival_test EXCLUDE_FROM_ALL
    tools/tests/script_patch_survival_test.cpp
    src/gow2_script_patches.cpp
    src/gow2_script_patch_table.cpp
    src/gow2_script_patch_survival.cpp
)
target_include_directories(gow2_script_patch_survival_test PRIVATE src)

# Host-side test of the focus-free test input parser and XINPUT_STATE merge.
add_executable(gow2_test_input_test EXCLUDE_FROM_ALL
    tools/tests/test_input_core_test.cpp
    src/gow2_test_input.cpp
)
target_include_directories(gow2_test_input_test PRIVATE src)

# Host-side test of the gow2_save_dir logic on temporary folders (no game data, no SDK). Not part
# of the default build: cmake --build <dir> --target gow2_save_dir_test, then run the exe.
add_executable(gow2_save_dir_test EXCLUDE_FROM_ALL
    tools/tests/save_dir_test.cpp
    src/gow2_save_dir.cpp
    src/gow2_machine_xuid.cpp
)
target_include_directories(gow2_save_dir_test PRIVATE src)

# Host-side test of the dev command parser, command file reader and guest object walkers on
# synthetic guest memory (no game data, no SDK).
add_executable(gow2_dev_commands_test EXCLUDE_FROM_ALL
    tools/tests/dev_commands_core_test.cpp
    src/gow2_dev_commands.cpp
)
target_include_directories(gow2_dev_commands_test PRIVATE src)

# Host-side test of the co-op leash planner on synthetic data (no game data, no SDK).
add_executable(gow2_coop_leash_test EXCLUDE_FROM_ALL
    tools/tests/coop_leash_test.cpp
    src/gow2_coop_leash_plan.cpp
)
target_include_directories(gow2_coop_leash_test PRIVATE src)

# Host-side test of the Reaver escort formation planner (no game data, no SDK).
add_executable(gow2_coop_escort_test EXCLUDE_FROM_ALL
    tools/tests/coop_escort_test.cpp
    src/gow2_coop_escort_plan.cpp
)
target_include_directories(gow2_coop_escort_test PRIVATE src)

# Host-side test of the mouse turret planner on synthetic data (no game data, no SDK).
add_executable(gow2_mouse_turrets_test EXCLUDE_FROM_ALL
    tools/tests/mouse_turrets_test.cpp
    src/gow2_mouse_turrets_plan.cpp
)
target_include_directories(gow2_mouse_turrets_test PRIVATE src)

# Host-side test of the co-op request rules: friendly-fire vote and Go to player 1 (pure).
add_executable(gow2_coop_requests_test EXCLUDE_FROM_ALL
    tools/tests/coop_requests_test.cpp
    src/gow2_coop_requests_plan.cpp
)
target_include_directories(gow2_coop_requests_test PRIVATE src)

add_executable(gow2_cine_hint_test EXCLUDE_FROM_ALL
    tools/tests/cine_hint_test.cpp
    src/gow2_cine_hint_plan.cpp
)
target_include_directories(gow2_cine_hint_test PRIVATE src)

add_executable(gow2_user_config_test EXCLUDE_FROM_ALL
    tools/tests/user_config_test.cpp
    src/gow2_user_config.cpp
    src/gow2_toml_edit.cpp
)
target_include_directories(gow2_user_config_test PRIVATE src)

# Host-side tests of the PC Options menu's pure parts (no game data, no SDK).
add_executable(gow2_toml_edit_test EXCLUDE_FROM_ALL tools/tests/toml_edit_test.cpp src/gow2_toml_edit.cpp)
add_executable(gow2_options_catalog_test EXCLUDE_FROM_ALL
    tools/tests/options_catalog_test.cpp src/gow2_options_catalog.cpp)
add_executable(gow2_options_model_test EXCLUDE_FROM_ALL
    tools/tests/options_model_test.cpp src/gow2_options_model.cpp src/gow2_options_catalog.cpp)
add_executable(gow2_options_input_test EXCLUDE_FROM_ALL
    tools/tests/options_input_test.cpp src/gow2_options_input.cpp)
add_executable(gow2_options_values_test EXCLUDE_FROM_ALL
    tools/tests/options_values_test.cpp src/gow2_options_values_text.cpp)
add_executable(gow2_options_actions_test EXCLUDE_FROM_ALL
    tools/tests/options_actions_test.cpp src/gow2_host_line.cpp src/gow2_restart_args.cpp)
add_executable(gow2_fps_cap_test EXCLUDE_FROM_ALL tools/tests/fps_cap_test.cpp)
add_executable(gow2_gpu_pick_test EXCLUDE_FROM_ALL tools/tests/gpu_pick_test.cpp)
add_executable(gow2_frame_stats_test EXCLUDE_FROM_ALL tools/tests/frame_stats_test.cpp)
add_executable(gow2_update_check_test EXCLUDE_FROM_ALL tools/tests/update_check_test.cpp)
add_executable(gow2_process_test EXCLUDE_FROM_ALL
    tools/tests/process_test.cpp src/gow2_process.cpp)
target_include_directories(gow2_process_test PRIVATE src)
add_executable(gow2_sha256_test EXCLUDE_FROM_ALL tools/tests/sha256_test.cpp src/gow2_sha256.cpp)
add_executable(gow2_update_install_core_test EXCLUDE_FROM_ALL
    tools/tests/update_install_core_test.cpp src/gow2_update_install_core.cpp)
add_executable(gow2_widescreen_math_test EXCLUDE_FROM_ALL tools/tests/widescreen_math_test.cpp)
add_executable(gow2_gyro_math_test EXCLUDE_FROM_ALL tools/tests/gyro_math_test.cpp)
add_executable(gow2_xex_identity_test EXCLUDE_FROM_ALL tools/tests/xex_identity_test.cpp)
add_executable(gow2_launcher_test EXCLUDE_FROM_ALL tools/tests/launcher_test.cpp)
add_executable(gow2_texture_packs_test EXCLUDE_FROM_ALL tools/tests/texture_packs_test.cpp)
add_executable(gow2_texture_pack_plan_test EXCLUDE_FROM_ALL tools/tests/texture_pack_plan_test.cpp)
add_executable(gow2_mods_test EXCLUDE_FROM_ALL tools/tests/mods_test.cpp src/gow2_mods.cpp src/gow2_voice_language.cpp)
add_executable(gow2_native_renderer_math_test EXCLUDE_FROM_ALL tools/tests/native_renderer_math_test.cpp)
add_executable(gow2_prompt_device_test EXCLUDE_FROM_ALL tools/tests/prompt_device_test.cpp)
add_executable(gow2_disc_install_test EXCLUDE_FROM_ALL tools/tests/disc_install_test.cpp)
add_executable(gow2_key_names_test EXCLUDE_FROM_ALL tools/tests/key_names_test.cpp src/gow2_key_names.cpp)
add_executable(gow2_voice_language_test EXCLUDE_FROM_ALL tools/tests/voice_language_test.cpp src/gow2_voice_language.cpp)
add_executable(gow2_native_frontend_test EXCLUDE_FROM_ALL tools/tests/native_frontend_test.cpp)
add_executable(gow2_audio_volume_test EXCLUDE_FROM_ALL tools/tests/audio_volume_test.cpp)
add_executable(gow2_coalesced_text_test EXCLUDE_FROM_ALL tools/tests/coalesced_text_test.cpp)
add_executable(gow2_keycaps_test EXCLUDE_FROM_ALL tools/tests/keycaps_test.cpp src/gow2_keycaps.cpp)
foreach(_options_test gow2_toml_edit_test gow2_options_catalog_test gow2_options_model_test
        gow2_options_input_test gow2_options_values_test gow2_options_actions_test gow2_fps_cap_test
        gow2_audio_volume_test gow2_coalesced_text_test gow2_keycaps_test gow2_gpu_pick_test gow2_widescreen_math_test gow2_gyro_math_test gow2_xex_identity_test gow2_frame_stats_test
        gow2_update_check_test gow2_sha256_test gow2_update_install_core_test
        gow2_native_renderer_math_test gow2_native_frontend_test gow2_prompt_device_test
        gow2_disc_install_test gow2_key_names_test gow2_voice_language_test gow2_launcher_test gow2_cine_hint_test
        gow2_user_config_test
        gow2_texture_packs_test gow2_texture_pack_plan_test gow2_mods_test)
    target_include_directories(${_options_test} PRIVATE src)
endforeach()

# SDL's gamepad mapping database; the input driver looks for it in the working directory.
add_custom_command(TARGET gow2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/config/gamecontrollerdb.txt
            $<TARGET_FILE_DIR:gow2>/gamecontrollerdb.txt
    COMMENT "Installing gamecontrollerdb.txt beside gow2.exe")

# Shipped defaults are loaded on every start before the player's separate per-user settings file.
add_custom_command(TARGET gow2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/config/gow2.toml
            $<TARGET_FILE_DIR:gow2>/gow2.default.toml
    COMMENT "Installing gow2.default.toml beside gow2.exe")

add_custom_command(TARGET gow2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:gow2>/scripts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/scripts/host-online.ps1"
            "${CMAKE_CURRENT_SOURCE_DIR}/scripts/host-online-upnp.ps1"
            "${CMAKE_CURRENT_SOURCE_DIR}/scripts/host-online-state.ps1"
            "$<TARGET_FILE_DIR:gow2>/scripts"
    COMMENT "Installing hosting scripts beside gow2.exe"
    VERBATIM)

# The SDK DLLs built from source (scripts/build-sdk.ps1 builds them into out/sdk). When they are
# there, they replace the stock rexruntime.dll / rexgpu-xenos.dll that the SDK stages next to the exe.
set(GOW2_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/out/sdk" CACHE PATH "Folder with the self-built rexruntime.dll and rexgpu-xenos.dll")
file(GLOB GOW2_FIDELITYFX_DLLS "${GOW2_SDK_DIR}/amd_fidelityfx_*.dll" "${GOW2_SDK_DIR}/nvngx_dlss.dll")
# A separate target that runs on every build: a POST_BUILD step only runs when gow2.exe relinks,
# so a rebuilt SDK would otherwise never reach the exe folder. It runs after gow2 so the stock
# DLLs that rexglue_setup_target stages there do not overwrite these.
if(EXISTS "${GOW2_SDK_DIR}/rexgpu-xenos.dll" AND EXISTS "${GOW2_SDK_DIR}/rexruntime.dll")
    set(GOW2_SDK_POST_COPY_COMMANDS)
    if(EXISTS "${GOW2_SDK_DIR}/D3D12/D3D12Core.dll")
        list(APPEND GOW2_SDK_POST_COPY_COMMANDS
            COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:gow2>/D3D12
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${GOW2_SDK_DIR}/D3D12/D3D12Core.dll" "${GOW2_SDK_DIR}/D3D12/LICENSE.txt"
                    $<TARGET_FILE_DIR:gow2>/D3D12)
    endif()
    add_custom_target(gow2_sdk_dlls ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${GOW2_SDK_DIR}/rexgpu-xenos.dll" "${GOW2_SDK_DIR}/rexruntime.dll" ${GOW2_FIDELITYFX_DLLS}
                $<TARGET_FILE_DIR:gow2>
        ${GOW2_SDK_POST_COPY_COMMANDS}
        COMMENT "Using the self-built SDK DLLs from ${GOW2_SDK_DIR}"
        VERBATIM)
    message(STATUS "Self-built SDK DLLs: ${GOW2_SDK_DIR}")
else()
    add_custom_target(gow2_sdk_dlls)
    message(STATUS "Self-built SDK DLLs: not built (run scripts/build-sdk.ps1); the stock SDK DLLs are used")
endif()
add_dependencies(gow2_sdk_dlls gow2)

# Post-codegen patchers. Each rewrites the generated sources before they are compiled, chained
# by stamps because they edit the same files.
#   switchtrap  jump tables codegen under-counted and unresolved branches: dispatch at runtime
#   gamepatch   xenia-canary community patches for this XEX, each behind a gow2_* cvar
#   localize    registers guest code shares across calls go back through ctx where the
#               manifest's *_as_local options made them C++ locals
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(GOW2_GEN_DIR ${CMAKE_CURRENT_SOURCE_DIR}/generated/default)
set(_prev_stamp ${GOW2_GEN_DIR}/codegen.build.stamp)
macro(gow2_patch name script description)
    set(_stamp ${GOW2_GEN_DIR}/${name}.build.stamp)
    add_custom_command(OUTPUT ${_stamp}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/${script}
                ${GOW2_GEN_DIR}/*.cpp
        COMMAND ${CMAKE_COMMAND} -E touch ${_stamp}
        DEPENDS ${_prev_stamp} ${CMAKE_CURRENT_SOURCE_DIR}/tools/${script}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "${description}"
        VERBATIM)
    add_custom_target(gow2_${name}_patch DEPENDS ${_stamp})
    add_dependencies(gow2_recomp gow2_${name}_patch)
    add_dependencies(gow2 gow2_${name}_patch)
    set(_prev_stamp ${_stamp})
endmacro()

gow2_patch(switchtrap patch_switch_traps.py "Patching switch traps in generated code")
gow2_patch(gamepatch patch_game_patches.py "Applying the game patches")
gow2_patch(localize localize_fix.py "Routing registers shared between functions through ctx")

# A patcher that rewrites an already-compiled file after ninja planned its work would link a
# stale object and still report success. Fail the build in that case; build again.
add_custom_command(TARGET gow2 POST_BUILD
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_objects_fresh.py
            ${GOW2_GEN_DIR}
            ${CMAKE_BINARY_DIR}/CMakeFiles/gow2_recomp.dir/generated/default
    COMMENT "Checking that no patched source is newer than its object"
    VERBATIM)
