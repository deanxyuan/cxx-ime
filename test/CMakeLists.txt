project(cxxime-test CXX)

set(TEST_INCLUDE_DIRS ${CMAKE_SOURCE_DIR}/tsf/src)

add_library(cxxime-test-util STATIC support/testutil.cc)
target_include_directories(cxxime-test-util PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_library(cxxime-test-topn-data STATIC support/topn_test_data.cc)
target_include_directories(cxxime-test-topn-data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cxxime-test-topn-data PUBLIC
    cxxime-engine
    cxxime-topn-index-builder
)

add_library(cxxime-test-wubi-index-data STATIC support/wubi_index_test_data.cc)
target_include_directories(cxxime-test-wubi-index-data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(cxxime-test-wubi-index-data PRIVATE
    ${CMAKE_SOURCE_DIR}/engine/src
)

function(add_cxxime_test name)
    cmake_parse_arguments(TEST "" "" "SOURCES;DEPS" ${ARGN})
    if(NOT TEST_SOURCES)
        message(FATAL_ERROR "add_cxxime_test(${name}) requires SOURCES")
    endif()
    if(TEST_UNPARSED_ARGUMENTS OR TEST_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Invalid arguments for add_cxxime_test(${name})")
    endif()

    add_executable(${name} ${TEST_SOURCES})
    target_include_directories(${name} PRIVATE ${TEST_INCLUDE_DIRS})
    # Tests always use the project's data/ directory regardless of CXXIME_PRODUCTION_BUILD
    target_compile_definitions(${name} PRIVATE
        CXXIME_PROJECT_DIR="${CMAKE_SOURCE_DIR}/"
        CXXIME_DATA_DIR="${CMAKE_SOURCE_DIR}/data/"
    )
    target_link_libraries(${name} PRIVATE cxxime-test-util ${TEST_DEPS})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_cxxime_test(engine_test
    SOURCES
        engine/engine_test.cc
        engine/engine_shortcut_test.cc
        engine/engine_pinyin_test.cc
        engine/engine_ascii_mode_test.cc
        engine/engine_ascii_composition_test.cc
        engine/pinyin_runtime_test.cc
        engine/pinyin_scheme_test.cc
        engine/pinyin_user_code_test.cc
        engine/shuangpin_test.cc
        engine/engine_deadline_test.cc
        engine/composition_state_test.cc
        engine/user_data_merge_test.cc
    DEPS cxxime-engine cxxime-test-topn-data
)
add_cxxime_test(segmented_selection_test
    SOURCES
        engine/segmented_selection_test.cc
        engine/candidate_order_test.cc
        engine/pinyin_single_syllable_test.cc
        engine/pinyin_scoped_candidates_test.cc
        engine/pinyin_terminal_completion_test.cc
        engine/pinyin_space_test.cc
        engine/pinyin_boundary_candidates_test.cc
    DEPS cxxime-engine cxxime-test-topn-data
)
add_cxxime_test(composition_learning_test
    SOURCES engine/composition_learning_test.cc
    DEPS cxxime-engine cxxime-test-topn-data
)
add_cxxime_test(pinyin_mixed_abbreviation_test
    SOURCES engine/pinyin_mixed_abbreviation_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(segmentor_test SOURCES engine/segmentor_test.cc DEPS cxxime-engine)
add_cxxime_test(syllabifier_completion_test
    SOURCES engine/syllabifier_completion_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(pinyin_composer_test
    SOURCES
        engine/pinyin_composer_test.cc
        engine/pinyin_composition_ranking_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(dict_test SOURCES engine/dict_test.cc DEPS cxxime-engine)
add_cxxime_test(user_data_separation_test
    SOURCES engine/user_data_separation_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(ordinary_candidate_test
    SOURCES engine/ordinary_candidate_test.cc
    DEPS cxxime-engine nlohmann_json
)
add_cxxime_test(disabled_system_lexicon_test
    SOURCES engine/disabled_system_lexicon_test.cc
    DEPS cxxime-engine cxxime-test-topn-data
)
add_cxxime_test(dictionary_format_test
    SOURCES engine/dictionary_format_test.cc
    DEPS cxxime-engine cxxime-test-topn-data
)
add_cxxime_test(dictionary_manifest_test
    SOURCES shared/dictionary_manifest_test.cc
    DEPS cxxime-shared
)
add_cxxime_test(user_backup_test SOURCES shared/user_backup_test.cc DEPS cxxime-shared)
target_link_libraries(user_backup_test PRIVATE miniz)
add_cxxime_test(config_test
    SOURCES engine/config_test.cc
    DEPS cxxime-engine cxxime-ipc cxxime-ui
)
add_cxxime_test(keyboard_shortcut_test
    SOURCES shared/keyboard_shortcut_test.cc
    DEPS cxxime-shared
)
add_cxxime_test(layout_test SOURCES ui/layout_test.cc DEPS cxxime-ui)
add_cxxime_test(preedit_mode_test SOURCES tsf/preedit_mode_test.cc)
add_cxxime_test(host_ime_private_api_test
    SOURCES
        tsf/host_ime_private_api_test.cc
        ${CMAKE_SOURCE_DIR}/tsf/src/host_compatibility/host_ime_private_api.cc
)
add_cxxime_test(preedit_edit_test SOURCES engine/preedit_edit_test.cc DEPS cxxime-engine)
add_cxxime_test(edit_target_test SOURCES tsf/edit_target_test.cc DEPS cxxime-shared)
target_sources(edit_target_test PRIVATE
    ${CMAKE_SOURCE_DIR}/tsf/src/edit_target.cc
    ${CMAKE_SOURCE_DIR}/tsf/src/globals.cpp
)
target_link_libraries(edit_target_test PRIVATE ole32 oleaut32 user32)
add_cxxime_test(text_service_test
    SOURCES
        tsf/text_service_composition_test.cc
        tsf/text_service_key_test.cc
        tsf/text_service_shortcut_test.cc
        tsf/text_service_presentation_test.cc
        tsf/text_service_position_test.cc
        tsf/text_service_status_test.cc
        tsf/text_service_status_focus_test.cc
        tsf/text_service_status_recovery_test.cc
        tsf/text_service_status_lifecycle_test.cc
        tsf/text_service_status_settings_test.cc
        tsf/text_service_compartment_test.cc
)
# Exercise the real service and edit-session implementation; only the host COM
# interfaces are controlled by the test. Keep its sources/dependencies aligned
# with the DLL without importing its entry point, exports or version resource.
get_target_property(TSF_TEST_SOURCES cxxime-tsf SOURCES)
set(TSF_TEST_IMPLEMENTATION_SOURCES)
foreach(TSF_TEST_SOURCE IN LISTS TSF_TEST_SOURCES)
    if(TSF_TEST_SOURCE MATCHES "\\.(cpp|cc)$" AND
       NOT TSF_TEST_SOURCE MATCHES "[/\\\\]dllmain\\.cpp$")
        if(NOT IS_ABSOLUTE "${TSF_TEST_SOURCE}")
            set(TSF_TEST_SOURCE "${CMAKE_SOURCE_DIR}/tsf/${TSF_TEST_SOURCE}")
        endif()
        list(APPEND TSF_TEST_IMPLEMENTATION_SOURCES "${TSF_TEST_SOURCE}")
    endif()
endforeach()
target_sources(text_service_test PRIVATE ${TSF_TEST_IMPLEMENTATION_SOURCES})
get_target_property(TSF_TEST_INCLUDE_DIRS cxxime-tsf INCLUDE_DIRECTORIES)
get_target_property(TSF_TEST_LIBRARIES cxxime-tsf LINK_LIBRARIES)
target_include_directories(text_service_test PRIVATE ${TSF_TEST_INCLUDE_DIRS})
target_link_libraries(text_service_test PRIVATE ${TSF_TEST_LIBRARIES})
add_cxxime_test(status_process_integration_test
    SOURCES
        tsf/status_process_integration_test.cc
        tsf/status_process_host.cc
        tsf/shortcut_pipeline_test.cc
        tsf/status_test_platform.cc
        tsf/text_service_status_visibility_test.cc
        tsf/text_service_runtime_ui_mode_test.cc
        server/session_manager_integration_test_support.cc
        ${CMAKE_SOURCE_DIR}/server/src/session_manager.cc
        ${CMAKE_SOURCE_DIR}/server/src/ipc_response_builder.cc
        ${CMAKE_SOURCE_DIR}/server/src/ui_presentation_router.cc
    DEPS cxxime-test-topn-data cxxime-test-wubi-index-data
)
target_sources(status_process_integration_test PRIVATE ${TSF_TEST_IMPLEMENTATION_SOURCES})
target_include_directories(status_process_integration_test PRIVATE
    ${TSF_TEST_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/server/src
)
target_link_libraries(status_process_integration_test PRIVATE ${TSF_TEST_LIBRARIES})
# Only this controlled-host target substitutes OS input samples. Keep production code,
# native TextService tests, transport and window validation on their existing paths.
if(MSVC)
    set(STATUS_TEST_PLATFORM_OPTIONS
        "/FI${CMAKE_CURRENT_SOURCE_DIR}/tsf/status_test_platform.h")
else()
    set(STATUS_TEST_PLATFORM_OPTIONS
        -include "${CMAKE_CURRENT_SOURCE_DIR}/tsf/status_test_platform.h")
endif()
get_target_property(STATUS_TEST_SOURCES status_process_integration_test SOURCES)
foreach(STATUS_TEST_SOURCE IN LISTS STATUS_TEST_SOURCES)
    # globals.cpp must define INITGUID before including any Windows headers.
    if(NOT STATUS_TEST_SOURCE MATCHES "[/\\\\]globals\\.cpp$")
        foreach(STATUS_TEST_OPTION IN LISTS STATUS_TEST_PLATFORM_OPTIONS)
            set_property(SOURCE ${STATUS_TEST_SOURCE} APPEND PROPERTY COMPILE_OPTIONS
                "$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,status_process_integration_test>:${STATUS_TEST_OPTION}>"
            )
        endforeach()
    endif()
endforeach()
set_tests_properties(status_process_integration_test PROPERTIES RUN_SERIAL TRUE TIMEOUT 90)
add_cxxime_test(effective_edit_target_test SOURCES tsf/effective_edit_target_test.cc)
target_sources(effective_edit_target_test PRIVATE
    ${CMAKE_SOURCE_DIR}/tsf/src/effective_edit_target.cpp
)
add_cxxime_test(candidate_presentation_test
    SOURCES
        tsf/candidate_presentation_test.cc
        tsf/candidate_position_test.cc
    DEPS cxxime-shared
)
target_sources(candidate_presentation_test PRIVATE
    ${CMAKE_SOURCE_DIR}/tsf/src/candidate_presentation.cpp
)
add_cxxime_test(engine_response_test
    SOURCES tsf/engine_response_test.cc
    DEPS cxxime-shared
)
target_sources(engine_response_test PRIVATE
    ${CMAKE_SOURCE_DIR}/tsf/src/engine_response.cpp
)
target_include_directories(engine_response_test PRIVATE
    ${CMAKE_SOURCE_DIR}/tsf/src
)
add_cxxime_test(ipc_test
    SOURCES
        ipc/ipc_test.cc
        ipc/ipc_compatibility_test.cc
    DEPS cxxime-ipc
)
add_cxxime_test(settings_foreground_test
    SOURCES ipc/settings_foreground_test.cc
    DEPS cxxime-ipc
)
add_cxxime_test(wubi_test SOURCES engine/wubi_test.cc DEPS cxxime-engine)
add_cxxime_test(wubi_prefix_query_test
    SOURCES engine/wubi_prefix_query_test.cc
    DEPS cxxime-engine cxxime-test-wubi-index-data
)
add_cxxime_test(candidate_window_test
    SOURCES
        ui/candidate_window_test.cc
        ui/candidate_window_layout_test.cc
        ui/candidate_window_presentation_test.cc
    DEPS cxxime-engine cxxime-ui
)
add_cxxime_test(background_layout_test
    SOURCES ui/background_layout_test.cc
    DEPS cxxime-engine cxxime-ui
)
add_cxxime_test(background_image_test
    SOURCES ui/background_image_test.cc
    DEPS cxxime-engine cxxime-ui
)
add_cxxime_test(background_window_test
    SOURCES ui/background_window_test.cc
    DEPS cxxime-engine cxxime-ui comctl32 psapi
)
target_include_directories(background_window_test PRIVATE ${CMAKE_SOURCE_DIR}/ui/src)
add_cxxime_test(background_dialog_test
    SOURCES
        settings/background_dialog_test.cc
        ${CMAKE_SOURCE_DIR}/settings/background_dialog.cc
        ${CMAKE_SOURCE_DIR}/settings/settings.manifest
    DEPS cxxime-engine cxxime-ui comctl32
)
target_include_directories(background_dialog_test PRIVATE ${CMAKE_SOURCE_DIR}/settings)
add_cxxime_test(editor_instance_test
    SOURCES settings/editor_instance_test.cc
    DEPS cxxime-ui
)
target_include_directories(editor_instance_test PRIVATE ${CMAKE_SOURCE_DIR}/settings)
set_tests_properties(background_dialog_test background_window_test PROPERTIES RUN_SERIAL TRUE)
add_cxxime_test(candidate_quality_test
    SOURCES engine/candidate_quality_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(status_window_test SOURCES ui/status_window_test.cc DEPS cxxime-ui)
set_tests_properties(status_window_test PROPERTIES RUN_SERIAL TRUE)
add_cxxime_test(window_position_test SOURCES ui/window_position_test.cc DEPS cxxime-ui)
add_cxxime_test(coordinate_conversion_test
    SOURCES ui/coordinate_conversion_test.cc
    DEPS dwmapi
)
target_include_directories(coordinate_conversion_test PRIVATE ${CMAKE_SOURCE_DIR}/ui/include)
add_cxxime_test(benchmark_test SOURCES engine/benchmark_test.cc DEPS cxxime-engine)
add_cxxime_test(short_cache_test
    SOURCES engine/short_cache_test.cc
    DEPS cxxime-engine cxxime-test-topn-data
)
target_include_directories(short_cache_test PRIVATE ${CMAKE_SOURCE_DIR}/engine/src)
add_cxxime_test(trace_test SOURCES shared/trace_test.cc DEPS cxxime-engine)
add_cxxime_test(diagnostic_log_maintenance_test
    SOURCES shared/diagnostic_log_maintenance_test.cc
    DEPS cxxime-shared
)
if(CXXIME_ENABLE_HOST_DIAGNOSTICS)
    add_cxxime_test(host_trace_test SOURCES shared/host_trace_test.cc DEPS cxxime-shared)
endif()
add_cxxime_test(mpscq_test SOURCES shared/mpscq_test.cc DEPS cxxime-shared)
add_cxxime_test(server_lifecycle_test
    SOURCES shared/server_lifecycle_test.cc
    DEPS cxxime-ipc
)
add_cxxime_test(server_startup_test SOURCES ipc/server_startup_test.cc DEPS cxxime-ipc)
add_cxxime_test(control_channel_test SOURCES ipc/control_channel_test.cc DEPS cxxime-ipc)
add_cxxime_test(control_lifecycle_test
    SOURCES ipc/control_lifecycle_test.cc
    DEPS cxxime-ipc
)
add_cxxime_test(ui_channel_test SOURCES ipc/ui_channel_test.cc DEPS cxxime-ipc)
add_cxxime_test(ui_presentation_router_test
    SOURCES server/ui_presentation_router_test.cc
    DEPS cxxime-ipc
)
add_cxxime_test(ui_candidate_page_conversion_test
    SOURCES
        server/ui_candidate_page_conversion_test.cc
        ${CMAKE_SOURCE_DIR}/server/src/ui_candidate_page_conversion.cc
    DEPS cxxime-ipc
)
target_include_directories(ui_candidate_page_conversion_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
)
target_sources(ui_presentation_router_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src/ui_presentation_router.cc
)
target_include_directories(ui_presentation_router_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
)
add_cxxime_test(ui_presentation_controller_test
    SOURCES
        server/ui_presentation_controller_test.cc
        server/ui_status_visibility_test.cc
        server/ui_status_menu_test.cc
        ${CMAKE_SOURCE_DIR}/server/src/config_store.cc
        ${CMAKE_SOURCE_DIR}/server/src/config_write_coordinator.cc
        ${CMAKE_SOURCE_DIR}/tsf/src/candidate_presentation.cpp
        ${CMAKE_SOURCE_DIR}/server/src/ui_presentation_controller.cc
        ${CMAKE_SOURCE_DIR}/server/src/ui_presentation_router.cc
        ${CMAKE_SOURCE_DIR}/server/src/ui_candidate_page_conversion.cc
    DEPS cxxime-engine cxxime-ui cxxime-ipc ole32
)
target_include_directories(ui_presentation_controller_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
)
set_tests_properties(ui_presentation_controller_test PROPERTIES RUN_SERIAL TRUE)
# These targets use real windows and transport with a controlled foreground sample.
# Limit the substitution to these executables, never the linked production libraries.
foreach(UI_FOCUS_TEST ui_presentation_router_test ui_presentation_controller_test)
    if(MSVC)
        target_compile_options(${UI_FOCUS_TEST} PRIVATE
            "/FI${CMAKE_CURRENT_SOURCE_DIR}/support/foreground_test.h")
    else()
        target_compile_options(${UI_FOCUS_TEST} PRIVATE
            -include "${CMAKE_CURRENT_SOURCE_DIR}/support/foreground_test.h")
    endif()
endforeach()
add_cxxime_test(system_lifecycle_monitor_test
    SOURCES server/system_lifecycle_monitor_test.cc
    DEPS cxxime-shared
)
target_sources(system_lifecycle_monitor_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src/system_lifecycle_monitor.cc
)
target_include_directories(system_lifecycle_monitor_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
)
target_link_libraries(system_lifecycle_monitor_test PRIVATE
    wtsapi32
)

add_cxxime_test(config_write_coordinator_test
    SOURCES
        server/config_write_coordinator_test.cc
        ${CMAKE_SOURCE_DIR}/server/src/config_store.cc
        ${CMAKE_SOURCE_DIR}/server/src/config_write_coordinator.cc
    DEPS cxxime-engine cxxime-ipc
)
target_include_directories(config_write_coordinator_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
)

add_cxxime_test(dictionary_monitor_test
    SOURCES shared/dictionary_monitor_test.cc
    DEPS cxxime-shared
)
add_cxxime_test(output_composer_test
    SOURCES engine/output_composer_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(engine_source_test SOURCES engine/engine_source_test.cc DEPS cxxime-engine)
add_cxxime_test(symbol_input_test SOURCES engine/symbol_input_test.cc DEPS cxxime-engine)
add_cxxime_test(custom_phrases_test SOURCES engine/custom_phrases_test.cc DEPS cxxime-engine)
add_cxxime_test(symbol_table_test SOURCES engine/symbol_table_test.cc DEPS cxxime-engine)
add_cxxime_test(system_lexicon_inspector_test
    SOURCES settings/system_lexicon_inspector_test.cc
    DEPS cxxime-engine cxxime-shared
)
target_sources(system_lexicon_inspector_test PRIVATE
    ${CMAKE_SOURCE_DIR}/settings/pinyin_code_paths.cc
    ${CMAKE_SOURCE_DIR}/settings/system_lexicon_inspector.cc
)
target_include_directories(system_lexicon_inspector_test PRIVATE
    ${CMAKE_SOURCE_DIR}/settings
)
add_cxxime_test(editor_apply_state_test
    SOURCES
        settings/editor_apply_state_test.cc
        ${CMAKE_SOURCE_DIR}/settings/editor_apply_state.cc
        ${CMAKE_SOURCE_DIR}/settings/editor_controls.cc
        ${CMAKE_SOURCE_DIR}/settings/custom_phrase_panel.cc
    DEPS cxxime-engine cxxime-ipc cxxime-ui comctl32.lib
)
target_include_directories(editor_apply_state_test
PRIVATE
    ${CMAKE_SOURCE_DIR}/settings
)
add_cxxime_test(lexicon_panel_model_test
    SOURCES settings/lexicon_panel_model_test.cc
    DEPS cxxime-engine cxxime-shared
)
target_sources(lexicon_panel_model_test PRIVATE
    ${CMAKE_SOURCE_DIR}/settings/lexicon_panel_model.cc
)
target_include_directories(lexicon_panel_model_test PRIVATE
    ${CMAKE_SOURCE_DIR}/settings
)
add_cxxime_test(wubi_engine_test
    SOURCES
        engine/wubi_engine_test.cc
        engine/wubi_engine_input_test.cc
        engine/wubi_engine_mixed_test.cc
    DEPS cxxime-engine cxxime-test-wubi-index-data
)
add_cxxime_test(processor_pagination_test
    SOURCES engine/processor_pagination_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(temporary_ascii_test
    SOURCES engine/temporary_ascii_test.cc
    DEPS cxxime-engine
)
add_cxxime_test(tsf_factory_test
    SOURCES tsf/tsf_factory_test.cc
    DEPS cxxime-shared ole32 uuid
)

add_cxxime_test(settings_launcher_util_test
    SOURCES shared/settings_launcher_test.cc
    DEPS cxxime-shared
)
target_include_directories(settings_launcher_util_test PRIVATE
    ${CMAKE_SOURCE_DIR}/shared/src
)
add_cxxime_test(settings_activation_test
    SOURCES shared/settings_activation_test.cc
    DEPS cxxime-shared imm32
)

add_cxxime_test(installer_lock_test
    SOURCES installer/installer_lock_test.cc
    DEPS cxxime-installer-lock
)
add_cxxime_test(installer_lifecycle_test
    SOURCES installer/installer_lifecycle_test.cc
    DEPS cxxime-installer-lock
)
add_cxxime_test(legacy_cleanup_test
    SOURCES
        installer/legacy_cleanup_test.cc
        ${CMAKE_SOURCE_DIR}/installer/src/legacy_cleanup.cc
    DEPS cxxime-installer-lock advapi32 version
)
target_include_directories(legacy_cleanup_test PRIVATE
    ${CMAKE_SOURCE_DIR}/installer/src
    ${CMAKE_SOURCE_DIR}/shared/include
)
# Use only version resources, without building or installing a legacy input method.
cxxime_add_version_resource(
    legacy_cleanup_test
    "CxxIME Legacy IME"
    "cxxime_ime_x64.ime"
    VFT_APP
)
add_cxxime_test(installer_version_test
    SOURCES installer/installer_version_test.cc
    DEPS cxxime-installer-lock
)

add_cxxime_test(candidate_preference_save_worker_test
    SOURCES
        server/candidate_preference_save_worker_test.cc
        ${CMAKE_SOURCE_DIR}/server/src/candidate_preference_save_worker.cc
    DEPS cxxime-engine
)
target_include_directories(candidate_preference_save_worker_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
)

add_cxxime_test(session_manager_status_test
    SOURCES
        server/session_manager_status_test.cc
        ${CMAKE_SOURCE_DIR}/server/src/session_manager.cc
    DEPS
        cxxime-engine
        cxxime-ipc
        cxxime-test-topn-data
        cxxime-test-wubi-index-data
)
target_include_directories(session_manager_status_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
)

add_cxxime_test(session_manager_integration_test
    SOURCES
        server/session_manager_integration_test.cc
        server/session_manager_language_test.cc
        server/session_manager_shortcut_test.cc
        server/session_manager_candidate_test.cc
        server/ipc_response_builder_test.cc
        server/session_manager_segmented_test.cc
        server/session_manager_pinyin_scheme_test.cc
        server/session_manager_lexicon_test.cc
        server/session_manager_custom_phrases_test.cc
        settings/custom_phrase_panel_test.cc
        ${CMAKE_SOURCE_DIR}/settings/custom_phrase_panel.cc
        ${CMAKE_SOURCE_DIR}/settings/editor_controls.cc
        server/session_manager_lifecycle_test.cc
        server/user_backup_service_test.cc
        server/session_manager_integration_test_support.cc
        ${CMAKE_SOURCE_DIR}/server/src/session_manager.cc
        ${CMAKE_SOURCE_DIR}/server/src/ipc_response_builder.cc
        ${CMAKE_SOURCE_DIR}/server/src/lexicon_control_handler.cc
        ${CMAKE_SOURCE_DIR}/server/src/config_store.cc
        ${CMAKE_SOURCE_DIR}/server/src/config_write_coordinator.cc
        ${CMAKE_SOURCE_DIR}/server/src/user_backup_service.cc
    DEPS
        cxxime-engine
        cxxime-ipc
        cxxime-test-topn-data
        cxxime-test-wubi-index-data
)
target_include_directories(session_manager_integration_test PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
    ${CMAKE_SOURCE_DIR}/settings
    ${CMAKE_CURRENT_SOURCE_DIR}/server
)
target_link_libraries(session_manager_integration_test PRIVATE cxxime-ui comctl32.lib)

find_package(Python3 3.10 COMPONENTS Interpreter REQUIRED)
add_test(
    NAME package_cancellation_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/scripts/package_cancellation_test.py
)
add_test(
    NAME build_entry_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_entry_test.py ${CMAKE_COMMAND}
)
add_test(
    NAME install_payload_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/installer/install_payload_test.py
)
add_test(
    NAME installer_flow_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/installer/installer_flow_test.py
)
add_test(
    NAME dictionary_format_verifier_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/dictionary_format_verifier_test.py
)
add_test(
    NAME reverse_index_pipeline_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/reverse_index_pipeline_test.py
)
add_test(
    NAME dictionary_symbol_policy_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/dictionary_symbol_policy_test.py
)
add_test(
    NAME symbol_catalog_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/symbol_catalog_test.py
)
add_test(
    NAME unicode_classification_generator_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/unicode_classification_generator_test.py
)
add_test(
    NAME wubi_prefix_index_test
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/data/wubi_prefix_index_test.py
)
add_test(
    NAME wubi_symbol_ranking_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/wubi_symbol_ranking_test.py
)
add_test(
    NAME pinyin_topn_pipeline_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/pinyin_topn_pipeline_test.py
            --topn-builder $<TARGET_FILE:topn_builder>
)
add_test(
    NAME pinyin_spelling_schema_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/pinyin_spelling_schema_test.py
)
add_test(
    NAME pinyin_source_validation_test
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/pinyin_source_validation_test.py
)
set(SHUANGPIN_SCHEMA_FIXTURE
    ${CMAKE_CURRENT_BINARY_DIR}/generated/pinyin.synthetic.spellings.bin
)
add_custom_command(
    OUTPUT ${SHUANGPIN_SCHEMA_FIXTURE}
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/data/generate_shuangpin_schema_fixture.py
            --schema
            ${CMAKE_CURRENT_SOURCE_DIR}/data/pinyin.synthetic-shuangpin.schema.json
            --syllable ni
            --syllable hao
            --output ${SHUANGPIN_SCHEMA_FIXTURE}
    DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/data/generate_shuangpin_schema_fixture.py
        ${CMAKE_CURRENT_SOURCE_DIR}/data/pinyin.synthetic-shuangpin.schema.json
        ${CMAKE_SOURCE_DIR}/data/tools/generate_pinyin_spellings.py
        ${CMAKE_SOURCE_DIR}/data/tools/dict_builder/pinyin_spellings.py
    VERBATIM
)
set(PRODUCTION_SHUANGPIN_SCHEMES microsoft xiaohe ziranma sogou)
set(PRODUCTION_SHUANGPIN_SCHEMA_FIXTURES)
foreach(SCHEME IN LISTS PRODUCTION_SHUANGPIN_SCHEMES)
    string(TOUPPER ${SCHEME} SCHEME_UPPER)
    set(${SCHEME_UPPER}_SHUANGPIN_SCHEMA_FIXTURE
        ${CMAKE_CURRENT_BINARY_DIR}/generated/pinyin.${SCHEME}-shuangpin.spellings.bin
    )
    add_custom_command(
        OUTPUT ${${SCHEME_UPPER}_SHUANGPIN_SCHEMA_FIXTURE}
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/data/generate_shuangpin_schema_fixture.py
                --schema
                ${CMAKE_SOURCE_DIR}/data/schemas/pinyin.${SCHEME}-shuangpin.schema.json
                --dictionary-archive ${CMAKE_SOURCE_DIR}/data/pinyin.dict.db.zip
                --output ${${SCHEME_UPPER}_SHUANGPIN_SCHEMA_FIXTURE}
        DEPENDS
            ${CMAKE_CURRENT_SOURCE_DIR}/data/generate_shuangpin_schema_fixture.py
            ${CMAKE_SOURCE_DIR}/data/schemas/pinyin.${SCHEME}-shuangpin.schema.json
            ${CMAKE_SOURCE_DIR}/data/pinyin.dict.db.zip
            ${CMAKE_SOURCE_DIR}/data/pinyin_source/manifest.json
            ${CMAKE_SOURCE_DIR}/data/pinyin_source/reading_corrections.tsv
            ${CMAKE_SOURCE_DIR}/data/tools/dict_builder/pinyin_source_repair.py
            ${CMAKE_SOURCE_DIR}/data/tools/dict_builder/pinyin_syllables.py
            ${CMAKE_SOURCE_DIR}/data/tools/dict_builder/source_archive.py
            ${CMAKE_SOURCE_DIR}/data/tools/generate_pinyin_spellings.py
            ${CMAKE_SOURCE_DIR}/data/tools/dict_builder/pinyin_spellings.py
        VERBATIM
    )
    list(APPEND PRODUCTION_SHUANGPIN_SCHEMA_FIXTURES
        ${${SCHEME_UPPER}_SHUANGPIN_SCHEMA_FIXTURE}
    )
endforeach()
add_custom_target(shuangpin_schema_fixture DEPENDS
    ${SHUANGPIN_SCHEMA_FIXTURE}
    ${PRODUCTION_SHUANGPIN_SCHEMA_FIXTURES}
)
add_cxxime_test(shuangpin_schema_runtime_test
    SOURCES
        engine/shuangpin_schema_runtime_test.cc
        engine/shuangpin_fallback_test.cc
        engine/shuangpin_fallback_paging_test.cc
        engine/shuangpin_fallback_lifecycle_test.cc
        engine/pinyin_candidate_order_test.cc
        engine/shuangpin_graph_test.cc
        engine/pinyin_query_reuse_test.cc
    DEPS cxxime-engine
)
add_dependencies(shuangpin_schema_runtime_test shuangpin_schema_fixture)
target_include_directories(shuangpin_schema_runtime_test PRIVATE ${CMAKE_SOURCE_DIR}/engine/src)
target_compile_definitions(shuangpin_schema_runtime_test PRIVATE
    CXXIME_SYNTHETIC_SHUANGPIN_PATH="${SHUANGPIN_SCHEMA_FIXTURE}"
    CXXIME_MICROSOFT_SHUANGPIN_PATH="${MICROSOFT_SHUANGPIN_SCHEMA_FIXTURE}"
    CXXIME_XIAOHE_SHUANGPIN_PATH="${XIAOHE_SHUANGPIN_SCHEMA_FIXTURE}"
    CXXIME_ZIRANMA_SHUANGPIN_PATH="${ZIRANMA_SHUANGPIN_SCHEMA_FIXTURE}"
    CXXIME_SOGOU_SHUANGPIN_PATH="${SOGOU_SHUANGPIN_SCHEMA_FIXTURE}"
)
find_program(POWERSHELL_EXECUTABLE powershell)
if(POWERSHELL_EXECUTABLE)
    add_test(
        NAME host_trace_tools_test
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/host_trace_tools_test.py
                --powershell ${POWERSHELL_EXECUTABLE}
    )
endif()
