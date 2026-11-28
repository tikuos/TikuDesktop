test_settings_SRCS := system/shared/core/tiku_trk_desktop_settings.c system/shared/core/tiku_trk_deskprefs.c system/shared/core/tiku_trk_background.c system/shared/core/tiku_trk_frame.c system/shared/core/tiku_trk_type_settings.c system/shared/core/tiku_trk_catalog_settings.c system/shared/core/tiku_trk_associations.c system/shared/core/tiku_trk_launch.c system/shared/core/tiku_trk_types.c system/shared/core/tiku_trk_settings.c system/shared/core/tiku_trk_prefs.c system/shared/core/tiku_trk_record_settings.c system/deskbar/tiku_trk_deskbar_prefs.c system/deskbar/tiku_trk_fontprefs.c
test_record_settings_SRCS := $(test_settings_SRCS)
test_default_settings_SRCS := $(test_settings_SRCS)
test_catalog_settings_SRCS := $(test_settings_SRCS)
test_type_settings_SRCS := $(filter-out system/shared/core/tiku_trk_type_settings.c,$(test_settings_SRCS))
test_resource_session_SRCS := system/shared/core/tiku_trk_resource_session.c system/shared/core/tiku_trk_resource_discovery.c
TEST_SOURCE_FLAGS := -DTIKU_TEST_SOURCE_ROOT=\"$(FOUNDATION_VIEW)\"
# Suites are discovered from the four ownership groups and run by make test.
TEST_SOURCES := $(sort $(call foundation_wildcard,tests/system/test_*.c tests/kits/test_*.c \
                                tests/apps/test_*.c tests/integration/test_*.c))
ifeq ($(strip $(TEST_SOURCES)),)
$(error No test sources found under tests/)
endif
TESTS := $(filter-out test_app,$(basename $(notdir $(TEST_SOURCES))))
ifneq ($(words $(TESTS)),$(words $(sort $(TESTS))))
$(error Test names must be unique across tests/system, kits, apps and integration)
endif
$(foreach src,$(TEST_SOURCES),$(eval $(basename $(notdir $(src)))_FILE := $(src)))
# Keep test objects between builds; implicit link rules otherwise discard them.
.SECONDARY: $(call objs,$(TEST_SOURCES))
# Two suites look at the X window from outside through Xlib and one
# opens the Mac's; each is a suite only where its host is the host.
ifeq ($(TIKU_HOST),x11)
TESTS    := $(filter-out test_host_cocoa,$(TESTS))
else
TESTS    := $(filter-out test_host_render test_host_clipboard test_clipboard_offer,$(TESTS))
endif
TESTBINS := $(addprefix $(BUILD)/tests/,$(TESTS))

# One line per test: the sources it links besides its own object, and
# any library past the six kits, which every test links.  A test with
# no line here is its own object and the kits, nothing else.
test_task_SRCS   := system/shared/core/tiku_trk_task.c
test_repaint_SRCS   := system/shared/core/tiku_trk_repaint.c
test_drop_protocol_SRCS   := system/shared/core/tiku_trk_drop_protocol.c
test_springmenu_SRCS   := system/shared/ui/tiku_trk_springmenu.c
test_responders_SRCS   := system/shared/ui/tiku_trk_responder.c
test_color_SRCS   := system/shared/core/tiku_trk_color.c
test_addon_SRCS   := system/shared/shell/tiku_trk_addon.c
test_addon_reap_SRCS := $(test_addon_SRCS)
test_script_engine_SRCS := $(SCRIPT_ENGINE)
test_script_stub_SRCS := $(SCRIPT_STUB)
test_state_pipeline_SRCS   := system/shared/core/tiku_trk_state_pipeline.c
test_model_SRCS   := $(COMMON)
test_poseview_SRCS   := $(COMMON) $(POSEVIEW)
test_pose_state_audit_SRCS := $(test_poseview_SRCS)
test_fs_SRCS   := $(COMMON)
test_types_SRCS   := $(COMMON)
test_scroll_SRCS   := $(COMMON)
test_launch_SRCS   := $(COMMON)
test_launch_reports_SRCS := system/shared/core/tiku_trk_launch.c
test_query_SRCS   := system/shared/ui/tiku_trk_find.c system/shared/core/tiku_trk_types.c
test_notify_SRCS   := $(POSEVIEW) system/shared/ui/poseview/tiku_trk_native_record.c system/shared/core/tiku_trk_match.c system/shared/core/tiku_trk_clip.c system/shared/core/tiku_trk_task.c system/shared/core/tiku_trk_repaint.c system/shared/ui/tiku_trk_nodeicon.c system/shared/core/tiku_trk_types.c
test_title_SRCS   := $(COMMON) $(POSEVIEW) system/shared/ui/tiku_trk_titleview.c
test_match_SRCS   := system/shared/core/tiku_trk_match.c
test_deskbar_dock_SRCS   := $(COMMON) $(ICONS) $(DESKBAR)
test_deskbar_hover_SRCS := $(test_deskbar_dock_SRCS)
test_deskbar_motion_SRCS := $(test_deskbar_dock_SRCS)
test_deskbar_motion_LDLIBS := $(X11_LIBS) -lm
# The browser's outline against the Tracker shell as it is linked, less
# the launcher for its main.
test_tracker_motion_SRCS := $(SCRIPT_ENGINE_TRACKER) $(filter-out \
    system/shared/shell/tiku_trk_launcher.c,$(TRACKER_SRC))
test_tracker_motion_LDLIBS := $(X11_LIBS) -lm
# The list rows against the columns as placed, on the same Tracker shell.
test_tracker_columns_SRCS := $(test_tracker_motion_SRCS)
test_tracker_columns_LDLIBS := $(X11_LIBS) -lm
test_deskbar_hover_LDLIBS := $(X11_LIBS) -lm
test_deskbar_teams_SRCS := $(test_deskbar_dock_SRCS)
test_deskbar_teams_CFLAGS := -ffunction-sections -fdata-sections
test_deskbar_teams_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_deskbar_geometry_SRCS := $(test_deskbar_dock_SRCS)
test_desk_cursor_SRCS := system/shared/core/tiku_trk_drag.c
test_desk_cursor_LDLIBS := $(X11_LIBS) -lm
test_fontprefs_SRCS   := system/deskbar/tiku_trk_deskbar_prefs.c system/deskbar/tiku_trk_fontprefs.c
test_help_window_SRCS := $(READER_CORE_SRC)
test_help_reader_SRCS := $(READER_CORE_SRC)
test_document_reader_SRCS := $(READER_CORE_SRC)
test_marker_SRCS := $(READER_CORE_SRC) $(MARKER_SRC)
test_marker_LDLIBS := $(X11_LIBS) -lm
test_circuit_viewer_SRCS := $(CIRCUIT_SRC)
test_circuit_viewer_LDLIBS := $(X11_LIBS) -lm
.SECONDARY: $(call objs,$(CIRCUIT_SRC))
# The fault suites link their own copies of the vector rasteriser and of
# the circuit importers, built to take the suites' failing allocator.
$(OBJ)/tests/fixtures/vector_faults.o: $(FOUNDATION_VIEW)/kits/interface/tiku_vector_raster.c \
        $(FOUNDATION_VIEW)/kits/translation/tiku_vector_raster.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(KIT_INC) -DTIKU_VECTOR_TEST_ALLOC -MMD -MP -c -o $@ $(call kit_source,$<)
$(BUILD)/tests/test_vector_faults: $(OBJ)/tests/fixtures/vector_faults.o
test_vector_faults_LIBS := $(OBJ)/tests/fixtures/vector_faults.o
CIRCUIT_FAULT_SRCS := $(filter kits/translation/tiku_circuit%.c,\
                               $(TRANSLATION) $(DOCUMENT_FORMATS) $(DECK_FORMATS)) kits/translation/tiku_xml.c
CIRCUIT_FAULT_OBJS := $(patsubst kits/translation/%.c,\
                          $(OBJ)/tests/fixtures/circuit_faults/%.o,\
                          $(CIRCUIT_FAULT_SRCS))
$(OBJ)/tests/fixtures/circuit_faults/%.o: $(FOUNDATION_VIEW)/kits/translation/%.c \
        $(FOUNDATION_VIEW)/tests/fixtures/circuit_alloc.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(KIT_INC) -include $(FOUNDATION_VIEW)/tests/fixtures/circuit_alloc.h \
	      -MMD -MP -c -o $@ $(call kit_source,$<)
$(BUILD)/tests/test_circuit_faults: $(CIRCUIT_FAULT_OBJS)
test_circuit_faults_LIBS := $(CIRCUIT_FAULT_OBJS)
# Graphics allocation failures use an isolated allocator in the fixture.
$(OBJ)/tests/fixtures/surface_alloc.o: $(FOUNDATION_VIEW)/kits/interface/tiku_gfx.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(KIT_INC) -Dmalloc=tiku_test_surface_malloc \
	      -MMD -MP -c -o $@ $(call kit_source,$<)
test_surface_alloc_LIBS := $(OBJ)/tests/fixtures/surface_alloc.o
test_reader_large_SRCS := $(READER_CORE_SRC)
test_reader_reliability_SRCS := $(READER_CORE_SRC)
test_reader_reliability_LDLIBS := $(X11_LIBS) -lm
test_reader_search_faults_SRCS := $(READER_CORE_SRC)
test_reader_search_faults_LDLIBS := $(X11_LIBS) -lm
test_reader_allocations_SRCS := apps/reader/tiku_reader_document.c
.SECONDARY: $(call objs,$(READER_CORE_SRC) $(MARKER_SRC))
test_help_window_LDLIBS := $(X11_LIBS) -lm
test_vfs_rpc_LDLIBS := -pthread
test_help_reader_LDLIBS := $(X11_LIBS) -lm
test_document_reader_LDLIBS := $(X11_LIBS) -lm
test_image_viewer_LDLIBS := $(X11_LIBS) -lm
test_pdf_viewer_LDLIBS := $(X11_LIBS) -lm
test_fontset_LDLIBS := -lpthread
test_richfont_LIBS := $(LIB_DOCUMENT)
test_richfont_LDLIBS := $(X11_LIBS) -lpthread
test_richperformance_LIBS := $(LIB_DOCUMENT)
test_richperformance_LDLIBS := $(X11_LIBS) -lpthread
test_richoutput_LDLIBS := $(X11_LIBS) -lpthread
test_richmedia_LDLIBS := $(X11_LIBS) -lpthread
test_richtables_LDLIBS := $(X11_LIBS) -lpthread
test_richcontinuation_LDLIBS := $(X11_LIBS) -lpthread
test_richrowoutput_LDLIBS := $(X11_LIBS) -lpthread
test_fontscan_audit_LDLIBS := -lpthread
test_office_caps_LDLIBS := -lpthread
test_office_piebar_LDLIBS := -lpthread
test_office_merged_pages_LDLIBS := -lpthread
test_pdf_writer_LDLIBS := -lpthread
test_office_LDLIBS := -lpthread
test_office_viewer_LDLIBS := $(X11_LIBS) -lm -lpthread
test_archive_viewer_LDLIBS := $(X11_LIBS) -lm
test_diff_viewer_LDLIBS := $(X11_LIBS) -lm
test_grab_app_LDLIBS := $(X11_LIBS) -lm
test_image_association_SRCS := $(COMMON) $(POSEVIEW)
test_image_association_LDLIBS := $(X11_LIBS) -lm
test_pdf_association_SRCS := $(COMMON) $(POSEVIEW)
test_pdf_association_LDLIBS := $(X11_LIBS) -lm
test_circuit_association_SRCS := $(COMMON) $(POSEVIEW) \
    system/shared/ui/commands/tiku_trk_launch_controller.c
test_circuit_association_LDLIBS := $(X11_LIBS) -lm
test_archive_association_SRCS := $(COMMON) $(POSEVIEW)
test_archive_association_LDLIBS := $(X11_LIBS) -lm
test_document_association_SRCS := $(COMMON) $(POSEVIEW)
test_document_association_LDLIBS := $(X11_LIBS) -lm
test_sdr_association_SRCS := $(COMMON) $(POSEVIEW)
test_sdr_association_LDLIBS := $(X11_LIBS) -lm
test_editor_document_LDLIBS := $(X11_LIBS) -lm
test_editor_resize_LDLIBS := $(X11_LIBS) -lm
test_editor_document_SRCS := $(EDITOR_SRC)
test_editor_resize_SRCS := $(EDITOR_SRC)
test_editor_document_LIBS := $(LIB_EDITOR)
test_editor_resize_LIBS := $(LIB_EDITOR)
.SECONDARY: $(call objs,$(EDITOR_SRC) $(IDE_SRC))
test_tracker_image_LDLIBS := $(X11_LIBS) -lm
test_tracker_image_SRCS := system/shared/core/tiku_trk_task.c
test_host_render_LDLIBS := $(X11_LIBS) -lm
test_host_render_SRCS := system/shared/shell/tiku_trk_splash.c
test_reader_large_LDLIBS := $(X11_LIBS) -lm
test_fonts_window_SRCS := $(test_deskbar_dock_SRCS)
test_fonts_window_LDLIBS := $(X11_LIBS) -lm
test_app_groups_SRCS := $(COMMON) $(ICONS) $(DESKBAR)
test_app_groups_LDLIBS := $(X11_LIBS) -lm
test_openwith_apps_SRCS := $(COMMON) system/shared/ui/windows/tiku_trk_open_with_window.c
test_openwith_apps_LDLIBS := $(X11_LIBS) -lm
test_app_discovery_CFLAGS := -ffunction-sections -fdata-sections
test_app_discovery_SRCS := system/shared/core/tiku_trk_launch.c
test_app_discovery_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_app_picker_CFLAGS := -ffunction-sections -fdata-sections
test_app_picker_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_grab_service_CFLAGS := -ffunction-sections -fdata-sections
test_grab_service_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_devtray_CFLAGS := -ffunction-sections -fdata-sections
test_devtray_SRCS := system/shared/core/tiku_trk_drag.c \
                     system/shared/ui/tiku_trk_responder.c
test_devtray_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_runner_CFLAGS := -ffunction-sections -fdata-sections
test_runner_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
$(BUILD)/tests/test_runner: | $(RUNTIME)/apps/image/TikuImage.so \
                             $(RUNTIME)/apps/image/app.manifest
test_soundprefs_SRCS  := system/shared/core/tiku_trk_prefs.c system/shared/core/tiku_trk_soundprefs.c
test_deskbar_prefs_SRCS   := system/deskbar/tiku_trk_deskbar_prefs.c
test_frame_SRCS   := $(COMMON)
test_copybits_SRCS   := $(COMMON)
test_background_SRCS   := $(COMMON)
test_iconview_SRCS   := $(COMMON) $(POSEVIEW)
test_poseview_layout_SRCS := $(COMMON) $(POSEVIEW)
test_tracker_audit_SRCS := $(sort $(COMMON) $(POSEVIEW) system/shared/ui/tiku_trk_shortcuts.c system/shared/core/tiku_trk_alert.c)
test_info_SRCS   := $(COMMON)
test_panel_SRCS   := $(COMMON) $(POSEVIEW)
test_nodeicon_SRCS   := $(COMMON)
test_navmenu_SRCS   := $(COMMON)
test_navigator_SRCS   := system/shared/ui/tiku_trk_navigator.c
test_dbdrop_SRCS   := $(COMMON) $(ICONS) $(DESKBAR) system/shared/ui/tiku_trk_shortcuts.c
test_drop_controller_SRCS := $(test_dbdrop_SRCS) $(POSEVIEW) \
    system/shared/ui/commands/tiku_trk_drop_controller.c \
    system/shared/ui/tiku_trk_cwmenu.c system/deskbar/tiku_trk_desktop_view.c \
    system/shared/ui/windows/tiku_trk_folder_window.c \
    system/deskbar/tiku_trk_deskicons.c system/shared/ui/tiku_trk_titleview.c
test_drop_controller_LDLIBS := $(X11_LIBS) -lm
test_deskbar_menus_SRCS := $(test_drop_controller_SRCS)
test_deskbar_menus_LDLIBS := $(X11_LIBS) -lm
test_switcher_SRCS   := system/shared/core/tiku_trk_switcher.c
test_deskicons_SRCS   := $(COMMON) system/deskbar/tiku_trk_deskicons.c $(POSEVIEW)
test_scripting_SRCS   := $(COMMON) $(POSEVIEW) system/shared/shell/tiku_trk_script_api.c
test_prefs_SRCS   := system/shared/core/tiku_trk_prefs.c
test_volume_SRCS   := $(COMMON) system/deskbar/tiku_trk_deskicons.c
test_vdir_SRCS   := $(COMMON)
test_alert_SRCS   := system/shared/core/tiku_trk_alert.c system/shared/core/tiku_trk_match.c system/shared/core/tiku_trk_task.c system/shared/core/tiku_trk_clip.c system/shared/core/tiku_trk_drag.c
test_inflate_CFLAGS := -I$(FOUNDATION_VIEW)/tests/fixtures
test_thumb_CFLAGS := -I$(FOUNDATION_VIEW)/tests/fixtures
test_drag_SRCS   := system/shared/core/tiku_trk_drag.c
test_clip_SRCS   := system/shared/core/tiku_trk_clip.c
test_edit_SRCS   := system/shared/core/tiku_trk_select.c system/shared/core/tiku_trk_match.c
test_menu_SRCS   := system/shared/ui/tiku_trk_shortcuts.c system/shared/ui/tiku_trk_cwmenu.c
test_folder_menu_SRCS := $(COMMON) $(POSEVIEW) \
    system/shared/ui/commands/tiku_trk_folder_menu.c \
    system/shared/ui/commands/tiku_trk_launch_controller.c \
    system/shared/ui/tiku_trk_cwmenu.c system/shared/ui/tiku_trk_shortcuts.c
test_splash_SRCS   := system/shared/shell/tiku_trk_splash.c
test_conduct_LDLIBS := $(X11_LIBS) -lm
# A thread stands in for the desktop's own process, reading the line.
test_remote_LDLIBS := -lpthread
test_client_wake_LDLIBS := $(X11_LIBS) -lm
test_client_reports_LDLIBS := $(X11_LIBS) -lm
test_client_present_LDLIBS := $(X11_LIBS) -lm
test_client_clipboard_LDLIBS := $(X11_LIBS) -lm
test_appload_LDLIBS := $(X11_LIBS) -lm -ldl
test_appload_CFLAGS := -DTIKU_KITS_DIR=\"$(FOUNDATION_VIEW)/kits\"
test_shm_LDLIBS := $(X11_LIBS) -lm $(RT_LIBS)
test_remote_snapshot_LDLIBS := $(RT_LIBS)
ifeq ($(UNAME_S),Linux)
test_shm_LDLIBS += -Wl,--wrap=posix_fallocate
test_remote_snapshot_LDLIBS += -Wl,--wrap=realloc
endif
test_channel_LDLIBS := -lutil -lpthread
# A thread stands in for the desktop's worker, reading the shell road.
test_link_tcp_LDLIBS := -lpthread
test_trail_CFLAGS := -I$(FOUNDATION_VIEW)/kits/support
test_report_CFLAGS := -I$(FOUNDATION_VIEW)/kits/support
test_watchdog_CFLAGS := -I$(FOUNDATION_VIEW)/kits/support
test_watchdog_LDLIBS := -rdynamic
test_work_CFLAGS := -I$(FOUNDATION_VIEW)/kits/support
test_work_LDLIBS := -lpthread
# Thread creation replaced by the test's own, which can fail.
test_work_start_CFLAGS := -I$(FOUNDATION_VIEW)/kits/support
test_work_start_LDLIBS := -lpthread
ifeq ($(UNAME_S),Linux)
test_work_start_LDLIBS += -Wl,--wrap=pthread_create
endif
# stat() routed through the test, which counts the calls a freshness
# check makes.
ifeq ($(UNAME_S),Linux)
test_thumb_freshness_LDLIBS := -Wl,--wrap=stat
endif
test_report_LDLIBS := -rdynamic
test_reap_CFLAGS := -I$(FOUNDATION_VIEW)/kits/support -I$(FOUNDATION_VIEW)/system/shared/core
test_reap_SRCS := system/shared/core/tiku_trk_launch.c
test_lease_LDLIBS := -lutil -lpthread
test_reclaim_LDLIBS := -lutil -lpthread
test_link_LDLIBS := -lutil
test_menutext_LDLIBS := $(X11_LIBS) -lm
test_ide_default_LDLIBS := $(X11_LIBS) -lm
test_ide_deadboard_LDLIBS := $(X11_LIBS) -lm
test_ide_workflow_LDLIBS := $(X11_LIBS) -lm
test_sensor_LDLIBS := $(X11_LIBS) -lm
test_bench_LDLIBS := $(X11_LIBS) -lm
test_console_LDLIBS := $(X11_LIBS) -lm
test_sdr_LDLIBS := $(X11_LIBS) -lm
test_bench_SRCS := $(BENCH_SRC)
test_console_SRCS := $(CONSOLE_SRC)
.SECONDARY: $(call objs,$(BENCH_SRC) $(CONSOLE_SRC))
test_ide_debug_LDLIBS := $(X11_LIBS) -lm
test_ide_default_SRCS := $(IDE_SRC)
test_ide_deadboard_SRCS := $(IDE_SRC)
test_ide_workflow_SRCS := $(IDE_SRC)
test_ide_debug_SRCS := $(IDE_SRC)
test_ide_default_LIBS := $(LIB_EDITOR)
test_ide_deadboard_LIBS := $(LIB_EDITOR)
test_ide_workflow_LIBS := $(LIB_EDITOR)
test_ide_debug_LIBS := $(LIB_EDITOR)
$(OBJ)/apps/ide/tiku_ide_app.o: override CFLAGS += -DTIKU_APP_EMBED
test_source_models_SRCS := apps/ide/tiku_ide_project.c \
    apps/reader/tiku_reader_document.c
test_module_exports_LDLIBS := -ldl
test_module_exports_CFLAGS := -DTIKU_TEST_APPS=\"$(APPS_D)\"
$(BUILD)/tests/test_module_exports: | $(APPS_D)/resource-inspector/ResourceInspector.so $(APPS_D)/basic/TikuBasic.so \
    $(APPS_D)/c/TikuC.so $(APPS_D)/editor/editor.so $(APPS_D)/reader/TikuReader.so \
    $(APPS_D)/marker/TikuMarker.so \
    $(APPS_D)/circuit/TikuCircuit.so \
    $(APPS_D)/bench/Bench.so $(APPS_D)/console/TikuConsole.so
test_deviceprefs_LDLIBS := $(X11_LIBS) -lm
test_deviceprefs_SRCS := system/desktop/tiku_desktop_device_config.c
test_device_resources_SRCS := system/desktop/tiku_desktop_device_config.c \
    system/shared/core/tiku_trk_resource_arguments.c
test_device_resources_LDLIBS := $(X11_LIBS) -lm -pthread
test_device_resources_CFLAGS := -I$(FOUNDATION_VIEW)/system/desktop
test_device_resources_fixture_FILE := tests/integration/device_resources_fixture.c
test_device_resources_fixture_SRCS := $(test_device_resources_SRCS) \
    system/shared/core/tiku_trk_resource_session.c
test_device_resources_fixture_CFLAGS := $(test_device_resources_CFLAGS)
test_device_resources_fixture_LDLIBS := $(test_device_resources_LDLIBS)
test_calculator_LDLIBS := $(X11_LIBS) -lm
test_look_LDLIBS := $(X11_LIBS) -lm
test_notes_SRCS := $(filter-out apps/notes/tiku_notes.c,$(NOTES_SRC))
test_notes_LDLIBS := $(X11_LIBS) -lm -pthread
test_write_SRCS := $(filter-out apps/write/tiku_write.c,$(WRITE_SRC))
test_write_LDLIBS := $(X11_LIBS) -lm -pthread
.SECONDARY: $(call objs,$(WRITE_SRC))
test_hex_SRCS := apps/hex/tiku_hex_model.c
test_hex_LDLIBS := $(X11_LIBS) -lm
test_forcequit_LDLIBS := $(X11_LIBS) -lm
# The real draw_all() against a bare desktop, so the frame loop's own
# contract is the thing under test; the launcher is left out for its main.
test_frames_CFLAGS := -ffunction-sections -fdata-sections
test_frames_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/desktop/tiku_trk_desktop_draw.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) \
    $(SCRIPT_STUB)
test_frames_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
test_screenshot_release_CFLAGS := -ffunction-sections -fdata-sections
test_screenshot_release_LDLIBS := $(GC_SECTIONS)
test_roster_self_SRCS := $(filter-out system/deskbar/tiku_trk_deskbar_roster.c,$(test_deskbar_dock_SRCS))
test_roster_self_LDLIBS := $(X11_LIBS) -lm
# The drop controller as the desktop links it, its shell left out.
test_drop_trash_CFLAGS := -ffunction-sections -fdata-sections
test_drop_trash_SRCS := $(test_frames_SRCS)
test_drop_trash_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
# The folder windows' slots, row hash and drag target as the desktop
# links them; the window's file is compiled into the test itself.
test_folder_slots_CFLAGS := -ffunction-sections -fdata-sections \
    -Wno-unused-parameter
test_folder_slots_SRCS := $(filter-out \
    system/shared/ui/windows/tiku_trk_folder_window.c,$(test_frames_SRCS))
test_folder_slots_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
# The folder window's list rows against the columns as placed; the
# window's file is compiled into the test itself.
test_folder_columns_CFLAGS := $(test_folder_slots_CFLAGS)
test_folder_columns_SRCS := $(test_folder_slots_SRCS)
test_folder_columns_LDLIBS := $(test_folder_slots_LDLIBS)
# The Info window's file is compiled into the test itself.
test_info_panel_CFLAGS := -ffunction-sections -fdata-sections
test_info_panel_SRCS := $(filter-out \
    system/shared/ui/windows/tiku_trk_info_window.c,$(test_frames_SRCS))
test_info_panel_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
# The desktop's board jobs and dial-ins as linked, less main's file and
# the launcher; the test stands in for the workers.
test_board_jobs_CFLAGS := -ffunction-sections -fdata-sections
test_board_jobs_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) $(SCRIPT_STUB)
test_board_jobs_LDLIBS := $(X11_LIBS) -lm -ldl -lpthread $(GC_SECTIONS)
# The same, with the port scan replaced by the test's own.
test_board_looks_CFLAGS := $(test_board_jobs_CFLAGS)
test_board_looks_SRCS := $(test_board_jobs_SRCS)
test_board_looks_LDLIBS := $(test_board_jobs_LDLIBS)
ifeq ($(UNAME_S),Linux)
test_board_looks_LDLIBS += -Wl,--wrap=tiku_tx_scan_serial \
    -Wl,--wrap=tiku_channel_open_port
endif
# The supervisor's file is included by the test, with its warnings
# reported by its own build.
test_desk_exit_CFLAGS := -Wno-unused-result -Wno-format-truncation
# The window responder's and the Deskbar's files, included by the test.
test_desktop_closes_CFLAGS := -ffunction-sections -fdata-sections \
    -Wno-unused-parameter -Wno-format-truncation
test_desktop_closes_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/desktop/tiku_trk_desktop_windows.c \
    system/desktop/tiku_trk_desktop_deskbar.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) $(SCRIPT_STUB)
test_desktop_closes_LDLIBS := $(X11_LIBS) -lm -ldl -lpthread $(GC_SECTIONS)
# The hosted applications' file, included by the test.
test_pick_refusal_CFLAGS := -ffunction-sections -fdata-sections \
    -Wno-unused-parameter
test_pick_refusal_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/desktop/tiku_trk_desktop_embed.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) $(SCRIPT_STUB)
test_pick_refusal_LDLIBS := $(X11_LIBS) -lm -ldl -lpthread $(GC_SECTIONS)
# The Info window's responder file, included by the test.
test_info_icon_press_CFLAGS := -ffunction-sections -fdata-sections \
    -Wno-unused-parameter
test_info_icon_press_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/desktop/tiku_trk_desktop_infowin.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) $(SCRIPT_STUB)
test_info_icon_press_LDLIBS := $(X11_LIBS) -lm -ldl -lpthread $(GC_SECTIONS)
# The panel window's file is compiled into the test itself.
test_newfolder_backend_CFLAGS := -ffunction-sections -fdata-sections \
    -Wno-format-truncation
test_newfolder_backend_SRCS := $(filter-out \
    system/shared/ui/windows/tiku_trk_panel_window.c,$(test_frames_SRCS))
test_newfolder_backend_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
# The desktop as linked, less main's file and the launcher.
test_builtin_addons_CFLAGS := -ffunction-sections -fdata-sections
test_builtin_addons_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) $(SCRIPT_STUB)
test_builtin_addons_LDLIBS := $(X11_LIBS) -lm -ldl -lpthread $(GC_SECTIONS)
test_port_label_CFLAGS := -ffunction-sections -fdata-sections
test_port_label_SRCS := $(test_board_jobs_SRCS)
test_port_label_LDLIBS := $(test_board_jobs_LDLIBS)
# The desk's key responder as linked, its file included by the test.
test_switcher_keys_CFLAGS := -ffunction-sections -fdata-sections \
    -Wno-unused-parameter
test_switcher_keys_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/desktop/tiku_trk_desktop_keys.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) $(SCRIPT_STUB)
test_switcher_keys_LDLIBS := $(X11_LIBS) -lm -ldl -lpthread $(GC_SECTIONS)
# The desktop's boot stages as linked, their file included by the test;
# the file's own truncation warnings are reported by its own build.
test_desktop_boot_CFLAGS := -ffunction-sections -fdata-sections \
    -Wno-unused-parameter -Wno-unused-function -Wno-format-truncation
test_desktop_boot_SRCS := $(filter-out system/desktop/tiku_trk_desktop.c \
    system/desktop/tiku_trk_desktop_lifecycle.c \
    system/shared/shell/tiku_trk_launcher.c,$(DESKTOP_SRC)) $(SCRIPT_STUB)
test_desktop_boot_LDLIBS := $(X11_LIBS) -lm -ldl -lpthread $(GC_SECTIONS)
test_device_utilities_SRCS := system/shared/core/tiku_trk_task.c
test_device_utilities_LDLIBS := $(X11_LIBS) -lm
test_about_memory_CFLAGS := -ffunction-sections -fdata-sections
test_board_mcu_CFLAGS := -ffunction-sections -fdata-sections
test_board_mcu_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_about_memory_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_registry_SRCS := system/shared/core/tiku_trk_task.c
test_registry_LDLIBS := $(X11_LIBS) -lm
test_startup_CFLAGS := -ffunction-sections -fdata-sections
test_associations_CFLAGS := -ffunction-sections -fdata-sections
test_associations_SRCS := system/shared/core/tiku_trk_type_settings.c system/shared/core/tiku_trk_catalog_settings.c system/shared/core/tiku_trk_associations.c \
    system/shared/core/tiku_trk_launch.c system/shared/core/tiku_trk_types.c
test_associations_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_startup_SRCS := system/shared/core/tiku_trk_frame.c
test_startup_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
test_controls_LDLIBS := $(X11_LIBS) -lm
test_text_input_LDLIBS := $(X11_LIBS) -lm
test_legacy_input_CFLAGS := -ffunction-sections -fdata-sections
test_legacy_input_SRCS := $(COMMON) $(POSEVIEW) \
    system/shared/core/tiku_trk_select.c system/shared/ui/tiku_trk_find.c \
    system/shared/ui/tiku_trk_titleview.c \
    system/shared/ui/windows/tiku_trk_folder_window.c \
    system/shared/ui/windows/tiku_trk_folder_edit.c \
    system/shared/ui/windows/tiku_trk_find_window.c \
    system/shared/ui/windows/tiku_trk_select_window.c \
    system/shared/ui/windows/tiku_trk_info_window.c \
    system/shared/ui/windows/tiku_trk_panel_window.c \
    system/shared/ui/overlays/tiku_trk_status_overlay.c
test_legacy_input_LDLIBS := $(X11_LIBS) -lm -ldl $(GC_SECTIONS)
test_preferences_kit_LDLIBS := $(X11_LIBS) -lm
test_clipboard_text_LDLIBS := $(X11_LIBS) -lm
test_host_clipboard_LDLIBS := $(X11_LIBS) -lm
test_clipboard_offer_LDLIBS := $(X11_LIBS) -lm
test_formrow_LDLIBS := $(X11_LIBS) -lm
test_gui_CFLAGS := -I$(FOUNDATION_VIEW)/tests/fixtures/boardstub -Iboard/gui -Wno-unused-function
test_deskprefs_SRCS := $(test_drop_controller_SRCS) \
    system/shared/ui/windows/tiku_trk_desktop_prefs_window.c
test_deskprefs_LDLIBS := $(test_drop_controller_LDLIBS)

# The editor kit's suites link the kit, which is not one of the seven
# every test takes.
test_editdoc_storage_LIBS := $(LIB_EDITOR)
test_editor_regressions_LIBS := $(LIB_EDITOR)
test_editdoc_lines_LIBS := $(LIB_EDITOR)
test_editdoc_LIBS := $(LIB_EDITOR)
test_editdoc_history_LIBS := $(LIB_EDITOR)
test_editdoc_marks_LIBS := $(LIB_EDITOR)
test_editdoc_model_LIBS := $(LIB_EDITOR)
test_editdoc_faults_LIBS := $(LIB_EDITOR)
test_editdoc_fixtures_LIBS := $(LIB_EDITOR)
test_editdoc_decorations_LIBS := $(LIB_EDITOR)
test_codeview_layout_LIBS := $(LIB_EDITOR)
test_codeview_paint_LIBS := $(LIB_EDITOR)
test_codeview_input_LIBS := $(LIB_EDITOR)
test_codeview_display_LIBS := $(LIB_EDITOR)
test_codeview_edit_LIBS := $(LIB_EDITOR)
test_codeview_find_LIBS := $(LIB_EDITOR)
test_codeview_style_LIBS := $(LIB_EDITOR)
test_codeview_extensions_LIBS := $(LIB_EDITOR)
test_codeview_regex_LIBS := $(LIB_EDITOR)
test_codeview_advanced_LIBS := $(LIB_EDITOR)
test_codeview_tools_LIBS := $(LIB_EDITOR)
test_codeview_host_LIBS := $(LIB_EDITOR)
test_codeview_assist_LIBS := $(LIB_EDITOR)
test_codeview_lines_LIBS := $(LIB_EDITOR)
test_codeview_wrap_LIBS := $(LIB_EDITOR)
test_editdoc_notes_LIBS := $(LIB_EDITOR)
test_editdoc_selections_LIBS := $(LIB_EDITOR)
test_codeview_notes_LIBS := $(LIB_EDITOR)
test_codeview_folds_LIBS := $(LIB_EDITOR)
test_codeview_carets_LIBS := $(LIB_EDITOR)
test_codeview_caretlook_LIBS := $(LIB_EDITOR)
test_codeview_inkstyles_LIBS := $(LIB_EDITOR)
test_codeview_hotspots_LIBS := $(LIB_EDITOR)
test_codeview_host_LDLIBS := $(X11_LIBS) -lm
test_codeview_speed_LIBS := $(LIB_EDITOR)
test_codeview_speed_LDLIBS := $(X11_LIBS) -lm
# The baselines open their fixtures through Editor's and the IDE's own code.
test_editor_baseline_SRCS := $(EDITOR_SRC)
test_editor_baseline_LIBS := $(LIB_EDITOR)
test_editor_baseline_LDLIBS := $(X11_LIBS) -lm
test_ide_baseline_SRCS := $(IDE_SRC)
# The terminal's file is included by the test, with its warnings
# reported by its own build.
test_terminal_CFLAGS := -Wno-unused-result
test_ide_page_SRCS := $(IDE_SRC)
test_ide_page_LIBS := $(LIB_EDITOR)
test_ide_page_LDLIBS := $(X11_LIBS) -lm
test_ide_baseline_LIBS := $(LIB_EDITOR)
test_ide_baseline_LDLIBS := $(X11_LIBS) -lm

# The one link rule.  A test's object, the objects of the sources it
# names, the kits it asks for before the seven every test takes, and its
# own libraries.
.SECONDEXPANSION:
$(BUILD)/tests/test_%: $$(call objs,$$(test_$$*_FILE)) $$(call objs,$$(test_$$*_SRCS)) $$(test_$$*_LIBS) $(OPTIONAL_LIBS) $(DESK_LIBS) | $(BUILD)/tests
	$(CC) $(CFLAGS) -o $@ $(call objs,$(test_$*_FILE)) $(call objs,$(test_$*_SRCS)) \
	      $(test_$*_LIBS) $(OPTIONAL_LIBS) $(DESK_LIBS) $(LDFLAGS) -lm $(test_$*_LDLIBS)

.PHONY: tests
tests: $(TESTBINS)

# Document suites link the model alone and never start desktop scripts.
DOCUMENT_TESTS := test_richdoc_model test_richdoc_styles test_richdoc_faults \
                 test_richdoc_edit test_richdoc_structure test_richdoc_anchors
DOCUMENT_TESTS += test_richdoc_ranges
DOCUMENT_TESTS += test_richdoc_formatting test_richdoc_search
DOCUMENT_TESTS += test_richoutline
DOCUMENT_TESTS += test_richlinkscan
DOCUMENT_TESTS += test_richdoc_lists test_richdoc_links
DOCUMENT_TESTS += test_richdoc_selection test_richdoc_fragments
DOCUMENT_TESTS += test_richcmd
DOCUMENT_TESTS += test_richsession test_richwatch test_richsession_faults
DOCUMENT_TESTS += test_richsession_observer
DOCUMENT_TESTS += test_richtext
DOCUMENT_TESTS += test_richdoc_typing
DOCUMENT_TESTS += test_richhistory
DOCUMENT_TESTS += test_richbookmarks
DOCUMENT_TESTS += test_richlayout
DOCUMENT_TESTS += test_richlayout_cache
DOCUMENT_TESTS += test_richlayout_faults
DOCUMENT_TESTS += test_richview
DOCUMENT_TESTS += test_richruler
DOCUMENT_TESTS += test_richview_input
DOCUMENT_TESTS += test_richpages
DOCUMENT_TESTS += test_richdoc_images
DOCUMENT_TESTS += test_richdoc_tables
DOCUMENT_TESTS += test_richdoc_grid
DOCUMENT_TESTS += test_richdoc_table_props
DOCUMENT_TESTS += test_richdoc_cell_drag
DOCUMENT_TESTS += test_richdoc_pagination
DOCUMENT_TESTS += test_richrowpages
DOCUMENT_TESTS += test_richcells
DOCUMENT_TESTS += test_richcells_navigation
DOCUMENT_TESTS += test_richcells_paste
DOCUMENT_TESTS += test_richcells_rich
DOCUMENT_TESTS += test_richcells_nested
DOCUMENT_TESTBINS := $(addprefix $(BUILD)/tests/,$(DOCUMENT_TESTS))
$(DOCUMENT_TESTBINS): $(BUILD)/tests/%: $(OBJ)/tests/kits/%.o $(LIB_DOCUMENT) \
        $(LIB_INTERFACE)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ -pthread -lm

.PHONY: test-document
test-document: $(DOCUMENT_TESTBINS)
	@for suite in $(DOCUMENT_TESTBINS); do $$suite || exit 1; done

.PHONY: test-document-performance
test-document-performance: $(BUILD)/tests/test_richperformance
	$(BUILD)/tests/test_richperformance

# Native persistence faults use separate objects with counted heap/I/O calls.
RICHIO_SRCS := $(filter kits/translation/tiku_richio%.c \
    kits/translation/tiku_richhtml%.c \
    kits/translation/tiku_richimport.c kits/translation/tiku_richmarkup%.c \
    kits/translation/tiku_png_stream.c \
    kits/translation/tiku_image.c kits/translation/tiku_jpeg.c \
    kits/translation/tiku_richclip.c \
    kits/translation/tiku_richcellclip.c \
    %/tiku_zip_write.c kits/translation/tiku_archive%.c \
    %/tiku_xml.c %/tiku_inflate.c %/tiku_inflate_stream.c,$(TRANSLATION) $(DOCUMENT_FORMATS) $(DECK_FORMATS)) \
    kits/storage/tiku_atomic_file.c kits/support/tiku_digest.c \
    kits/interface/tiku_markdown.c
RICHIO_FAULT_SRCS := $(DOCUMENT) $(RICHIO_SRCS) \
    kits/interface/tiku_text_input.c
RICHIO_FAULT_OBJS := $(patsubst %.c,\
    $(OBJ)/tests/fixtures/richio/%.o,$(RICHIO_FAULT_SRCS))
$(OBJ)/tests/fixtures/richio/%.o: $(FOUNDATION_VIEW)/%.c $(FOUNDATION_VIEW)/tests/fixtures/richio_alloc.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(KIT_INC) -include $(FOUNDATION_VIEW)/tests/fixtures/richio_alloc.h \
	      -MMD -MP -c -o $@ $(call kit_source,$<)
test_richio_faults_LIBS := $(RICHIO_FAULT_OBJS)
$(BUILD)/tests/test_richio_faults: $(RICHIO_FAULT_OBJS)

.PHONY: test-document-files
test-document-files: $(BUILD)/tests/test_richbookmarksio $(BUILD)/tests/test_richmarkup $(addprefix $(BUILD)/tests/,\
        test_richio_native test_richio_faults test_richclip test_richcellclip test_zip_write test_richhtml test_png_stream)
	$(BUILD)/tests/test_png_stream
	$(BUILD)/tests/test_richmarkup
	$(BUILD)/tests/test_richbookmarksio
	$(BUILD)/tests/test_richhtml
	python3 tests/integration/test_richhtml.py $(BUILD)/tests/test_richhtml
	$(BUILD)/tests/test_richio_native
	$(BUILD)/tests/test_richio_faults
	$(BUILD)/tests/test_richclip
	$(BUILD)/tests/test_richcellclip
	$(BUILD)/tests/test_zip_write

.PHONY: test-host-clipboard
test-host-clipboard: $(BUILD)/tests/test_host_clipboard
	python3 tests/integration/run_host_clipboard.py

.PHONY: test-host-clipboard-cocoa
ifeq ($(TIKU_HOST),cocoa)
$(BUILD)/tests/test_cocoa_clipboard: $(FOUNDATION_VIEW)/tests/kits/test_cocoa_clipboard.m \
        $(FOUNDATION_VIEW)/kits/interface/tiku_cocoa.m $(LIB_INTERFACE) $(LIB_SUPPORT)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(KIT_INC) -o $@ $< $(LIB_INTERFACE) $(LIB_SUPPORT) $(LDFLAGS) -lm -pthread
test-host-clipboard-cocoa: $(BUILD)/tests/test_cocoa_clipboard
	$(BUILD)/tests/test_cocoa_clipboard
else
test-host-clipboard-cocoa:
	@echo 'SKIP: Cocoa clipboard requires a native macOS build'
endif

.PHONY: test-host-render
test-host-render: $(BUILD)/tests/test_host_render
	python3 tests/integration/run_host_clipboard.py $(BUILD)/tests/test_host_render

ifeq ($(UNAME_S),Linux)
test_print_rpc_LDLIBS := -Wl,--wrap=tiku_remote_session_tell
endif

test_catalog_window_CFLAGS := $(test_associations_CFLAGS)
test_catalog_window_SRCS := $(sort $(test_associations_SRCS) $(test_deskbar_dock_SRCS))
test_catalog_window_LDLIBS := $(test_associations_LDLIBS)

test_openwith_settings_SRCS := $(test_settings_SRCS) system/shared/core/tiku_trk_alert.c
test_openwith_settings_LDLIBS := $(X11_LIBS) -lm

test_info_preferences_CFLAGS := -ffunction-sections -fdata-sections
test_info_preferences_SRCS := $(test_settings_SRCS)
test_info_preferences_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)

test_rename_focus_CFLAGS := -ffunction-sections -fdata-sections
test_rename_focus_SRCS := $(COMMON) $(POSEVIEW) system/shared/ui/windows/tiku_trk_folder_edit.c
test_rename_focus_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)

test_desktop_settings_SRCS := $(test_settings_SRCS)
test_resource_observer_SRCS := system/shared/core/tiku_trk_resource_observer.c
test_native_record_SRCS := system/shared/ui/poseview/tiku_trk_native_record.c
test_native_settings_SRCS := $(test_settings_SRCS) system/shared/core/tiku_trk_native_settings.c system/shared/ui/poseview/tiku_trk_native_record.c
test_session_records_SRCS := system/shared/core/tiku_trk_frame.c system/shared/shell/session/tiku_trk_session_controller.c
ifeq ($(UNAME_S),Linux)
test_native_settings_LDLIBS := -Wl,--wrap=tiku_store_update_run
endif
test_poseview_records_SRCS := $(COMMON) $(POSEVIEW)

test_window_resources_SRCS := system/shared/core/tiku_trk_window_resources.c

test_lifecycle_resources_SRCS := system/shared/core/tiku_trk_lifecycle_resources.c

test_app_resources_SRCS := system/shared/core/tiku_trk_app_resources.c

test_resource_arguments_SRCS := system/shared/core/tiku_trk_resource_arguments.c
test_controlled_observer_SRCS := system/shared/core/tiku_trk_resource_observer.c system/shared/core/tiku_trk_resource_arguments.c
test_clipboard_resources_SRCS := $(test_controlled_observer_SRCS) system/shared/core/tiku_trk_clipboard_resources.c
test_volume_resources_SRCS := $(test_controlled_observer_SRCS) system/shared/core/tiku_trk_volume_resources.c
test_volume_requests_CFLAGS := -ffunction-sections -fdata-sections -I$(FOUNDATION_VIEW)/system/desktop
test_volume_requests_LDLIBS := -lm $(GC_SECTIONS)
test_access_dispatch_CFLAGS := -ffunction-sections -fdata-sections -I$(FOUNDATION_VIEW)/system/desktop
test_access_dispatch_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)

test_volume_resources_LDLIBS := -lm

.PHONY: test-host-resources-sdk
test-host-resources-sdk: core sdk apps shells
	python3 $(FOUNDATION_ROOT)/tests/integration/run_host_resources_sdk.py --sdk $(BUILD)/sdk --desktop $(SYSTEM)/TikuDesktop --evidence $(BUILD)/host-resources-sdk

test_native_observations_LDLIBS := $(X11_LIBS) -lm

test_application_provider_SRCS := system/desktop/tiku_desktop_app_vfs.c
test_application_provider_CFLAGS := -I$(FOUNDATION_VIEW)/system/desktop
test_application_provider_LDLIBS := $(X11_LIBS) -lm

test_editor_resources_SRCS := apps/editor/tiku_editor_resources.c apps/editor/tiku_editor_preferences.c apps/editor/tiku_editor_file.c
test_editor_resources_CFLAGS := -I$(FOUNDATION_VIEW)/apps/editor -I$(FOUNDATION_VIEW)/apps/shared -ffunction-sections -fdata-sections
test_editor_resources_LIBS := $(LIB_EDITOR)
test_editor_resources_LDLIBS := $(X11_LIBS) -lm $(GC_SECTIONS)
test_document_resources_CFLAGS := -I$(FOUNDATION_VIEW)/apps/shared
test_document_resources_LIBS := $(LIB_DOCUMENT)
test_document_resources_LDLIBS := $(X11_LIBS) -lm

.PHONY: test-application-resources-sdk
test-application-resources-sdk: core sdk apps shells
	python3 $(FOUNDATION_ROOT)/tests/integration/run_application_resources_sdk.py --sdk $(BUILD)/sdk --evidence $(BUILD)/application-resources-sdk

.PHONY: test-application-models-sdk
test-application-models-sdk: core sdk apps shells
	python3 $(FOUNDATION_ROOT)/tests/integration/run_application_models_sdk.py --sdk $(SDK_DIR) --desktop $(SYSTEM)/TikuDesktop --apps $(BUILD)/runtime/apps --evidence $(BUILD)/application-models-sdk

# The inspector model and its isolated native transport mailbox.
test_resource_inspector_SRCS := apps/resource-inspector/tiku_inspector_transport.c
test_resource_inspector_CFLAGS := -I$(FOUNDATION_VIEW)/apps/resource-inspector
test_resource_inspector_LIBS := $(LIB_EDITOR)
test_resource_inspector_LDLIBS := $(X11_LIBS) -lm -pthread
