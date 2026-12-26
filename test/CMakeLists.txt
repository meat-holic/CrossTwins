cmake_minimum_required(VERSION 3.16)
project(crosspoint_reader_tests C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
)

FetchContent_Declare(
  ArduinoJson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.4.2
  GIT_SHALLOW TRUE
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
FetchContent_MakeAvailable(ArduinoJson)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

# lib/OtShaper, the Indic shaping engine, for tests that shape.
file(GLOB OT_SHAPER_SOURCES ${REPO_ROOT}/lib/OtShaper/*.cpp)
set(OT_SHAPER_INCLUDE_DIR ${REPO_ROOT}/lib/OtShaper)

add_library(crosspoint_test_common INTERFACE)
target_include_directories(crosspoint_test_common INTERFACE
  ${REPO_ROOT}
  ${REPO_ROOT}/lib
  ${REPO_ROOT}/lib/Fnv1a
)
target_compile_options(crosspoint_test_common INTERFACE
  -Wall
  -Wextra
  -pedantic
)

enable_testing()
include(GoogleTest)

# GoogleTest discovery and CTest execute test binaries directly. On Windows,
# MinGW-family test executables need the runtime DLLs shipped beside the
# selected compiler. Reuse that exact toolchain directory for both steps.
if(WIN32)
  get_filename_component(CROSSPOINT_HOST_RUNTIME_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
  set(_crosspoint_host_runtime_dlls
    libc++.dll
    libunwind.dll
    libstdc++-6.dll
    libgcc_s_seh-1.dll
    libgcc_s_dw2-1.dll
    libwinpthread-1.dll
  )
  set(_crosspoint_host_has_runtime_dll FALSE)
  foreach(_runtime_dll IN LISTS _crosspoint_host_runtime_dlls)
    if(EXISTS "${CROSSPOINT_HOST_RUNTIME_DIR}/${_runtime_dll}")
      set(_crosspoint_host_has_runtime_dll TRUE)
      break()
    endif()
  endforeach()
  if(_crosspoint_host_has_runtime_dll)
    if(NOT CMAKE_CROSSCOMPILING_EMULATOR)
      set(CMAKE_CROSSCOMPILING_EMULATOR
        "${CMAKE_COMMAND};-E;env;PATH=${CROSSPOINT_HOST_RUNTIME_DIR}"
      )
    endif()
  endif()
  unset(_crosspoint_host_runtime_dlls)
  unset(_crosspoint_host_has_runtime_dll)
  unset(_runtime_dll)
  unset(CROSSPOINT_HOST_RUNTIME_DIR)
endif()

add_subdirectory(streaming_json_parser)
add_subdirectory(release_json_parser)
add_subdirectory(ota_update_policy)
add_subdirectory(differential_rounding)
add_subdirectory(scaled_glyph)
add_subdirectory(font_decompressor)
add_subdirectory(hyphenation_eval)
add_subdirectory(utf8_compose)
add_subdirectory(indic_text)
add_subdirectory(ot_shaper)
add_subdirectory(complex_shaper)
add_subdirectory(flash_blob_cache)
add_subdirectory(text_block_display)
add_subdirectory(opds_filename)
add_subdirectory(url_utils)
add_subdirectory(tap_zones)
add_subdirectory(opds_feed_error)
add_subdirectory(html_to_plain_text)
add_subdirectory(fnv1a)
add_subdirectory(library_text)
add_subdirectory(library_format)
add_subdirectory(library_index_file)
add_subdirectory(library_builder)
add_subdirectory(minibidi_arabic)
add_subdirectory(combining_marks)
add_subdirectory(credential_integrity)
add_subdirectory(xml_parser_utils)
add_subdirectory(token_boundary)
add_subdirectory(koreader_xpath_resolver)
add_subdirectory(progress_comparison)
add_subdirectory(book_progress_snapshot)
add_subdirectory(font_cache_manager)
add_subdirectory(css_parser)
add_subdirectory(chapter_html_slim_parser)
add_subdirectory(reader_line_spacing)
add_subdirectory(paragraph_indent)
add_subdirectory(reader_viewport)
add_subdirectory(korean_line_breaking)
add_subdirectory(em_dash_line_breaking)
add_subdirectory(ligature_guard)
add_subdirectory(page_link)
add_subdirectory(content_opf_parser)
add_subdirectory(chapter_position)
add_subdirectory(book_metadata_cache)
add_subdirectory(home_button)
add_subdirectory(button_press_navigation)

add_subdirectory(inflate_stream)
add_subdirectory(inflate_reader)
add_subdirectory(zip_file)
add_subdirectory(xtc_parser)
add_subdirectory(fs_helpers)
add_subdirectory(http_header)
add_subdirectory(txt_to_html)

add_subdirectory(absolute_grayscale)
add_subdirectory(png_line_to_gray)

add_subdirectory(gif_support)
add_subdirectory(image_cache_replay)

add_subdirectory(bmp_to_bmp)
add_subdirectory(png_to_bmp)
add_subdirectory(cover_image)

add_subdirectory(sd_card_font)
add_subdirectory(sd_font_registry)
add_subdirectory(ui_font_settings)
add_subdirectory(clipping_preview)
add_subdirectory(glyph_bitmap)
add_subdirectory(bmp_stream_writer)

add_subdirectory(clipping_store)
add_subdirectory(reader_session)
add_subdirectory(status_bar_memory)
add_subdirectory(minimal_home_layout)
add_subdirectory(windows31_home_layout)
add_subdirectory(plugin_catalog_paging)
add_subdirectory(plugin_event_meta)
add_subdirectory(plugin_event_budget)
add_subdirectory(chunked_reply)
add_subdirectory(font_manifest_reader)
add_subdirectory(plugin_manifest_classification)
add_subdirectory(plugin_picker_layout)
add_subdirectory(protected_paths)
add_subdirectory(upload_staging_path)
add_subdirectory(screenshot_filename)
add_subdirectory(ota_version)
add_subdirectory(edge_light_slide)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME paragraph_indent_setting COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_paragraph_indent_setting.py)
add_test(NAME dessen_network_guard COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_dessen_network_guard.py)
add_test(NAME dessen_overlay_memory COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_dessen_overlay_memory.py)
add_test(NAME text_settings_layout COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_text_settings_layout.py)
add_test(NAME MinimalRoundedSelection COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_minimal_rounded_selection.py)
add_test(NAME HomeThemeVisibility COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_home_theme_visibility.py)
add_test(NAME Windows31ScreenOptIn COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_windows31_screen_opt_in.py)
add_test(NAME MinimalBackgroundCache COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_minimal_background_cache.py)
add_test(NAME dos_home_layout COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_dos_home_layout.py)
add_test(NAME VectorFontIdentity COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_vector_font_identity.py)
add_test(NAME StatusBarFont COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_status_bar_font.py)
add_test(NAME ImageOps COMMAND ${CMAKE_COMMAND} -E env "CXX=${CMAKE_CXX_COMPILER}"
  "CXX_COMPILER_ARG1=${CMAKE_CXX_COMPILER_ARG1}"
  ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/image_ops/run_image_ops.py)
add_test(NAME translation_spacing COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_translation_spacing.py)
add_test(NAME TrustedTimeTimezone COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_trusted_time.py)
add_test(NAME RemoteButtonInputIntegration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_remote_button_input.py)
add_test(NAME SideButtonOrientation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_side_button_orientation.py)
add_test(NAME confirmation_translations COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_confirmation_translations.py)
add_test(NAME i18n_builtin_languages COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_i18n_builtin_languages.py)
add_test(NAME patch_wolfssl COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_patch_wolfssl.py)
add_test(NAME BleLearning COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_ble_learning.py)
add_subdirectory(ble_link_note_title)
add_subdirectory(ble_chapter_build_gate)
add_subdirectory(ble_remote_turn_gate)
add_subdirectory(queued_turns)

add_subdirectory(${REPO_ROOT}/lib/BlePageTurner/test BlePageTurnerTests)

add_test(NAME selection_buttons COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_selection_buttons.py)
add_test(NAME button_remap_release COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_button_remap_release.py)
add_test(NAME list_viewport COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_list_viewport.py)
add_test(NAME wifi_scan_retry COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_wifi_scan_retry.py)
add_test(NAME clipping_highlight_planes COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_clipping_highlight_planes.py)
add_test(NAME page_prerender_invalidation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_page_prerender_invalidation.py)
add_test(NAME clipping_selection_text COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_clipping_selection_text.py)
add_test(NAME reader_layout_contract COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_reader_layout_contract.py)

add_test(NAME recursive_dictionary COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_recursive_dictionary.py)
add_test(NAME release_asset_policy COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_release_asset_policy.py)
add_subdirectory(i18n_locales)
