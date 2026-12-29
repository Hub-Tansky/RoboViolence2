add_executable(test_netpacket test_netpacket.cpp)
target_include_directories(test_netpacket PRIVATE ${CMAKE_SOURCE_DIR}/game/src ${CMAKE_SOURCE_DIR}/engine/babonet/include)
target_link_libraries(test_netpacket PRIVATE credentials)
bv2_target_defaults(test_netpacket)
add_test(NAME netpacket COMMAND test_netpacket)

add_executable(test_cstring test_cstring.cpp)
target_link_libraries(test_cstring PRIVATE zeven_core)
bv2_target_defaults(test_cstring)
add_test(NAME cstring COMMAND test_cstring)

add_executable(test_view_geometry test_view_geometry.cpp)
target_include_directories(test_view_geometry PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_view_geometry)
add_test(NAME view_geometry COMMAND test_view_geometry)
add_executable(test_ui_grid test_ui_grid.cpp)
target_include_directories(test_ui_grid PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_ui_grid)
add_test(NAME ui_grid COMMAND test_ui_grid)

add_executable(test_flag_trail test_flag_trail.cpp)
target_include_directories(test_flag_trail PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_flag_trail)
add_test(NAME flag_trail COMMAND test_flag_trail)

add_executable(test_shot_ray test_shot_ray.cpp)
target_include_directories(test_shot_ray PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_shot_ray)
add_test(NAME shot_ray COMMAND test_shot_ray)

# ROBO-275: the first-run splash keeps its shape and covers the window
add_executable(test_splash_fit test_splash_fit.cpp)
target_include_directories(test_splash_fit PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_splash_fit)
add_test(NAME splash_fit COMMAND test_splash_fit)

add_executable(test_spawn_overlay test_spawn_overlay.cpp)
target_include_directories(test_spawn_overlay PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_spawn_overlay)
add_test(NAME spawn_overlay COMMAND test_spawn_overlay)

add_executable(test_secondary_menu test_secondary_menu.cpp)
target_include_directories(test_secondary_menu PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_secondary_menu)
add_test(NAME secondary_menu COMMAND test_secondary_menu)

add_executable(test_crash_report test_crash_report.cpp ${CMAKE_SOURCE_DIR}/game/src/CrashReport.cpp)
target_include_directories(test_crash_report PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
target_link_libraries(test_crash_report PRIVATE zeven_core)  # platform.h
bv2_target_defaults(test_crash_report)

add_executable(test_config test_config.cpp)
target_link_libraries(test_config PRIVATE zeven_core)
bv2_target_defaults(test_config)
set(BV2_TEST_SCRATCH "${CMAKE_BINARY_DIR}/test-scratch")
file(MAKE_DIRECTORY "${BV2_TEST_SCRATCH}")
add_test(NAME config COMMAND test_config "${BV2_TEST_SCRATCH}")
add_test(NAME crash_report COMMAND test_crash_report "${BV2_TEST_SCRATCH}/crash-report")

if(BV2_BUILD_SERVER)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_test(NAME smoke_server
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/smoke_server.py $<TARGET_FILE:bv2dedicated> "${BV2_TEST_SCRATCH}/smoke-pref")
  set_tests_properties(smoke_server PROPERTIES TIMEOUT 60 RESOURCE_LOCK bv2_server_port)
  add_test(NAME server_udp_packets
    COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_server_udp.py $<TARGET_FILE:bv2dedicated> "${BV2_TEST_SCRATCH}/server-udp-pref")
  set_tests_properties(server_udp_packets PROPERTIES TIMEOUT 90 RESOURCE_LOCK bv2_server_port)
  if(BV2_SANITIZE)  # the test measures no memory when this is set
    set_tests_properties(server_udp_packets PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
  endif()
  if(WIN32)  # non-ASCII install path needs the UTF-8 code page manifest (ADR 0012)
    add_test(NAME smoke_server_utf8_path
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/smoke_server.py $<TARGET_FILE:bv2dedicated> "${BV2_TEST_SCRATCH}/utf8-pref"
        --install-under "${BV2_TEST_SCRATCH}/utf8-path")
    set_tests_properties(smoke_server_utf8_path PROPERTIES TIMEOUT 60 RESOURCE_LOCK bv2_server_port)
  endif()
endif()

if(TARGET bv2server_lib)
  # In-process server on a fake babonet (tests/harness): an OBJECT library, so its bb_* win over babonet's archive.
  add_library(bv2_server_harness OBJECT harness/fake_babonet.cpp harness/server_harness.cpp)
  target_include_directories(bv2_server_harness PUBLIC harness)
  target_link_libraries(bv2_server_harness PUBLIC bv2server_lib)
  bv2_target_defaults(bv2_server_harness)

  add_executable(test_server_harness test_server_harness.cpp)
  target_link_libraries(test_server_harness PRIVATE bv2_server_harness)
  bv2_target_defaults(test_server_harness)
  if(TARGET bv2_placeholder_content)
    add_dependencies(bv2_server_harness bv2_placeholder_content)
  endif()
  add_test(NAME server_harness COMMAND test_server_harness)
  set_tests_properties(server_harness PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/harness-pref")

  add_executable(test_packet_hygiene test_packet_hygiene.cpp)
  target_link_libraries(test_packet_hygiene PRIVATE bv2_server_harness)
  bv2_target_defaults(test_packet_hygiene)
  add_test(NAME packet_hygiene COMMAND test_packet_hygiene)
  set_tests_properties(packet_hygiene PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/hygiene-pref")
  add_executable(test_server_text test_server_text.cpp)
  target_link_libraries(test_server_text PRIVATE bv2_server_harness)
  bv2_target_defaults(test_server_text)
  add_test(NAME server_text COMMAND test_server_text)

  add_executable(test_browsable_game test_browsable_game.cpp)
  target_link_libraries(test_browsable_game PRIVATE bv2server_lib)
  bv2_target_defaults(test_browsable_game)
  add_test(NAME browsable_game COMMAND test_browsable_game)

  add_executable(test_lan_games test_lan_games.cpp)
  target_link_libraries(test_lan_games PRIVATE bv2server_lib)
  bv2_target_defaults(test_lan_games)
  add_test(NAME lan_games COMMAND test_lan_games)
  set_tests_properties(lan_games PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77 RESOURCE_LOCK bv2_lan_port
    ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/lan-games-pref;BV2_MASTER_SERVERS=none")

  add_executable(test_crash_fixes test_crash_fixes.cpp)
  target_link_libraries(test_crash_fixes PRIVATE bv2_server_harness)
  target_include_directories(test_crash_fixes PRIVATE ${CMAKE_SOURCE_DIR}/engine/dko/src)  # ePTexture (R18)
  bv2_target_defaults(test_crash_fixes)
  add_test(NAME crash_fixes COMMAND test_crash_fixes)
  set_tests_properties(crash_fixes PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/crash-pref")

  if(NOT WIN32) # POSIX sockets in the test
    add_executable(test_admin_api test_admin_api.cpp)
    target_link_libraries(test_admin_api PRIVATE bv2_server_harness)
    bv2_target_defaults(test_admin_api)
    add_test(NAME admin_api COMMAND test_admin_api)
    set_tests_properties(admin_api PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/admin-api-pref")
  endif()

  add_executable(test_admin_login test_admin_login.cpp)
  target_link_libraries(test_admin_login PRIVATE bv2_server_harness)
  bv2_target_defaults(test_admin_login)
  add_test(NAME admin_login COMMAND test_admin_login)
  set_tests_properties(admin_login PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/admin-pref")

  add_executable(test_join_password test_join_password.cpp)
  target_link_libraries(test_join_password PRIVATE bv2_server_harness)
  bv2_target_defaults(test_join_password)
  add_test(NAME join_password COMMAND test_join_password)
  set_tests_properties(join_password PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/join-pref")

  add_executable(test_join_team test_join_team.cpp)
  target_link_libraries(test_join_team PRIVATE bv2_server_harness)
  bv2_target_defaults(test_join_team)
  add_test(NAME join_team COMMAND test_join_team)
  set_tests_properties(join_team PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/join-team-pref")

  add_executable(test_vote_target test_vote_target.cpp)
  target_link_libraries(test_vote_target PRIVATE bv2_server_harness)
  bv2_target_defaults(test_vote_target)
  add_test(NAME vote_target COMMAND test_vote_target)
  set_tests_properties(vote_target PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/vote-target-pref")

  add_executable(test_position_rate test_position_rate.cpp)
  target_link_libraries(test_position_rate PRIVATE bv2_server_harness)
  bv2_target_defaults(test_position_rate)
  add_test(NAME position_rate COMMAND test_position_rate)
  set_tests_properties(position_rate PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/position-rate-pref")

  add_executable(test_hit_radius test_hit_radius.cpp)
  target_link_libraries(test_hit_radius PRIVATE bv2_server_harness)
  bv2_target_defaults(test_hit_radius)
  add_test(NAME hit_radius COMMAND test_hit_radius)
  set_tests_properties(hit_radius PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/hit-radius-pref")

  add_executable(test_score_table_time test_score_table_time.cpp)
  target_link_libraries(test_score_table_time PRIVATE bv2_server_harness)
  bv2_target_defaults(test_score_table_time)
  add_test(NAME score_table_time COMMAND test_score_table_time)
  set_tests_properties(score_table_time PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/score-table-pref")

  add_executable(test_player_privacy test_player_privacy.cpp)
  target_link_libraries(test_player_privacy PRIVATE bv2_server_harness)
  bv2_target_defaults(test_player_privacy)
  add_test(NAME player_privacy COMMAND test_player_privacy)
  set_tests_properties(player_privacy PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/privacy-pref")

  add_executable(test_bans test_bans.cpp)
  target_link_libraries(test_bans PRIVATE bv2_server_harness)
  bv2_target_defaults(test_bans)
  foreach(mode legacy expired)
    add_test(NAME bans_${mode} COMMAND test_bans ${mode})
    set_tests_properties(bans_${mode} PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/bans-${mode}-pref")
  endforeach()

  add_executable(test_bots test_bots.cpp)
  target_link_libraries(test_bots PRIVATE bv2_server_harness)
  bv2_target_defaults(test_bots)
  add_test(NAME bots COMMAND test_bots)
  set_tests_properties(bots PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/bots-pref")
  # A seeded bots-only match per mode: JSON summary, fails when bots stop capturing, killing or moving (ADR 0049)
  add_executable(bot_sim bot_sim.cpp)
  target_link_libraries(bot_sim PRIVATE bv2_server_harness)
  bv2_target_defaults(bot_sim)
  add_test(NAME bot_sim_TDM COMMAND bot_sim --mode TDM --map DirtyTroll --seed 1)
  set_tests_properties(bot_sim_TDM PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/bot-sim-TDM-pref")
  # Every map of the public CTF rotation, so a layout the brain can't play fails (ROBO-332). 60 min of match (about 6 s, 45 s under ASan):
  # shorter matches on Rig can end without a capture by bad luck (float rounding differs per platform); a broken brain fails 60 min too.
  set(ctf_cfg "${CMAKE_SOURCE_DIR}/content/LaunchScript/CTF.cfg")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ctf_cfg}")
  file(STRINGS "${ctf_cfg}" ctf_maps REGEX "^addmap ")
  foreach(line IN LISTS ctf_maps)
    string(REGEX REPLACE "^addmap +([^ \r]+).*" "\\1" map "${line}")
    add_test(NAME bot_sim_CTF_${map} COMMAND bot_sim --mode CTF --map ${map} --seconds 3600 --seed 1)
    set_tests_properties(bot_sim_CTF_${map} PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/bot-sim-CTF-${map}-pref")
  endforeach()

  add_executable(test_join_timeout test_join_timeout.cpp)
  target_link_libraries(test_join_timeout PRIVATE bv2_server_harness)
  bv2_target_defaults(test_join_timeout)
  add_test(NAME join_timeout COMMAND test_join_timeout)
  set_tests_properties(join_timeout PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/join-timeout-pref")

  add_executable(test_sim_core test_sim_core.cpp)
  target_link_libraries(test_sim_core PRIVATE bv2_server_harness)
  bv2_target_defaults(test_sim_core)
  set(match "${BV2_TEST_SCRATCH}/recorded-match.bin")
  add_test(NAME sim_core_move COMMAND test_sim_core move)
  add_test(NAME sim_core_record COMMAND test_sim_core record "${match}")
  add_test(NAME sim_core_replay COMMAND test_sim_core replay "${match}")
  foreach(mode move record replay)
    set_tests_properties(sim_core_${mode} PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/sim-core-${mode}-pref")
  endforeach()
  set_tests_properties(sim_core_record PROPERTIES FIXTURES_SETUP recorded_match)
  set_tests_properties(sim_core_replay PROPERTIES FIXTURES_REQUIRED recorded_match)

  add_executable(test_validator test_validator.cpp)
  target_link_libraries(test_validator PRIVATE bv2_server_harness)
  bv2_target_defaults(test_validator)
  add_test(NAME validator COMMAND test_validator)
  set_tests_properties(validator PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/validator-pref")

  # Corpus (tests/corpus/<type>/*.bin): gen_corpus writes valid.bin per type; replay runs every file except crash-*.
  add_executable(gen_corpus gen_corpus.cpp)
  target_include_directories(gen_corpus PRIVATE ${CMAKE_SOURCE_DIR}/game/src ${CMAKE_SOURCE_DIR}/engine/babonet/include)
  target_link_libraries(gen_corpus PRIVATE credentials)
  bv2_target_defaults(gen_corpus)
  add_executable(test_replay test_replay.cpp)
  target_link_libraries(test_replay PRIVATE bv2_server_harness)
  bv2_target_defaults(test_replay)
  set(BV2_CORPUS "${CMAKE_CURRENT_SOURCE_DIR}/corpus")
  add_test(NAME replay COMMAND test_replay "${BV2_CORPUS}")
  set_tests_properties(replay PROPERTIES ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/replay-pref")
  # Fuzzer (not a ctest; CI job `fuzz` runs it per type): fuzz_server <corpus> <type> <seconds> <seed> <out>
  add_executable(fuzz_server fuzz_server.cpp)
  target_link_libraries(fuzz_server PRIVATE bv2_server_harness)
  bv2_target_defaults(fuzz_server)
  # Known defects (crash-*.bin): passes only while ASan reports the defect; its fix step deletes the file.
  if(BV2_SANITIZE)
    file(GLOB BV2_CRASH_INPUTS CONFIGURE_DEPENDS "${BV2_CORPUS}/*/crash-*.bin")
    foreach(input ${BV2_CRASH_INPUTS})
      get_filename_component(dir "${input}" DIRECTORY)
      get_filename_component(type "${dir}" NAME)
      get_filename_component(name "${input}" NAME_WE)
      add_test(NAME replay_${type}_${name} COMMAND test_replay "${BV2_CORPUS}" "${input}")
      set_tests_properties(replay_${type}_${name} PROPERTIES PASS_REGULAR_EXPRESSION "delivering crash input.*ERROR: AddressSanitizer"
        ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/replay-pref;ASAN_OPTIONS=abort_on_error=0:detect_leaks=0")
    endforeach()
  endif()
endif()

# The game and the master each have a copy of SqlStatement.h (Phase B step 6); they must stay the same
add_test(NAME sql_statement_copies COMMAND ${CMAKE_COMMAND} -E compare_files
  ${CMAKE_SOURCE_DIR}/game/src/SqlStatement.h ${CMAKE_SOURCE_DIR}/masterserver/src/SqlStatement.h)

if(TARGET bv2master_lib)
  add_executable(test_master test_master.cpp)
  target_link_libraries(test_master PRIVATE bv2master_lib)
  bv2_target_defaults(test_master)
  add_dependencies(test_master bv2_seed_master_db)
  add_test(NAME master COMMAND test_master "${BV2_RUNTIME_DIR}" "${BV2_TEST_SCRATCH}/master")
  set_tests_properties(master PROPERTIES TIMEOUT 60 RESOURCE_LOCK bv2_master_port)

  # The browser's Refresh after the master session went silent (ROBO-217): the game's CMaster against the real master
  if(TARGET bv2server_lib)
    add_executable(test_master_refresh test_master_refresh.cpp)
    target_link_libraries(test_master_refresh PRIVATE bv2server_lib bv2master_lib)
    bv2_target_defaults(test_master_refresh)
    add_dependencies(test_master_refresh bv2_seed_master_db)
    add_test(NAME master_refresh COMMAND test_master_refresh "${BV2_RUNTIME_DIR}" "${BV2_TEST_SCRATCH}/master-refresh")
    set_tests_properties(master_refresh PROPERTIES TIMEOUT 60 RESOURCE_LOCK bv2_master_port
      ENVIRONMENT "BV2_PREF_DIR=${BV2_TEST_SCRATCH}/master-refresh-pref")
  endif()
endif()

if(TARGET zeven_client)
  add_executable(test_dks test_dks.cpp)
  target_link_libraries(test_dks PRIVATE zeven_client)
  bv2_target_defaults(test_dks)
  add_test(NAME dks COMMAND test_dks "${CMAKE_CURRENT_SOURCE_DIR}/data/silence-30s.ogg")

  # ROBO-233: PNG decodes to bottom-up rows
  add_executable(test_dkt_image test_dkt_image.cpp)
  target_link_libraries(test_dkt_image PRIVATE zeven_client)
  target_include_directories(test_dkt_image SYSTEM PRIVATE "${BV2_STB_IMAGE_DIR}")
  bv2_target_defaults(test_dkt_image)
  add_test(NAME dkt_image COMMAND test_dkt_image "${BV2_TEST_SCRATCH}")

  # ROBO-161: Ctrl/Cmd+V paste, on SDL's own clipboard (dummy video driver)
  add_executable(test_paste test_paste.cpp)
  target_link_libraries(test_paste PRIVATE zeven_client)
  bv2_target_defaults(test_paste)
  add_test(NAME paste COMMAND test_paste)
  set_tests_properties(paste PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

  # ROBO-238: a TTF bakes to a CFont atlas with every font byte's glyph
  add_executable(test_dkf_ttf test_dkf_ttf.cpp)
  target_link_libraries(test_dkf_ttf PRIVATE zeven_client)
  bv2_target_defaults(test_dkf_ttf)
  add_test(NAME dkf_ttf COMMAND test_dkf_ttf "${CMAKE_CURRENT_SOURCE_DIR}/data/DejaVuSans-subset.ttf")
  # ROBO-264, ROBO-265: Teko, the new art's font, keeps every string within 20 % of BV2's text widths and bakes every font byte
  add_executable(test_text_fit test_text_fit.cpp)
  target_link_libraries(test_text_fit PRIVATE zeven_client)
  bv2_target_defaults(test_text_fit)
  add_test(NAME text_fit COMMAND test_text_fit "${CMAKE_SOURCE_DIR}/content/languages/en.pot"
    "${CMAKE_CURRENT_SOURCE_DIR}/data/Teko-SemiBold-subset.ttf" "${CMAKE_CURRENT_SOURCE_DIR}/data/Teko-Bold-subset.ttf"
    "${CMAKE_SOURCE_DIR}/content/fonts/Teko-Medium.ttf")
  # ROBO-319: boxed labels (en.pot `#. box:`, ROBO-318) fit their box in English and every shipped translation; the
  # pseudo-locale must overflow some, which shows the check measures
  add_executable(test_box_fit test_box_fit.cpp ${CMAKE_SOURCE_DIR}/game/src/Lang.cpp)
  target_include_directories(test_box_fit PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
  target_link_libraries(test_box_fit PRIVATE zeven_client)
  bv2_target_defaults(test_box_fit)
  set(BV2_BOX_FIT_FONTS "title=${CMAKE_CURRENT_SOURCE_DIR}/data/Teko-SemiBold-subset.ttf"
    "title-bold=${CMAKE_CURRENT_SOURCE_DIR}/data/Teko-Bold-subset.ttf"
    "body=${CMAKE_CURRENT_SOURCE_DIR}/data/BarlowSemiCondensed-Medium-subset.ttf"
    "body-strong=${CMAKE_CURRENT_SOURCE_DIR}/data/BarlowSemiCondensed-SemiBold-subset.ttf")
  file(GLOB BV2_SHIPPED_PO CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/content/languages/*.po")
  # ROBO-356: minus the overruns the owner accepted (data/box-fit-accepted.po); a changed or stale entry fails
  add_test(NAME box_fit COMMAND test_box_fit "${CMAKE_SOURCE_DIR}/content/languages/en.pot" ${BV2_BOX_FIT_FONTS}
    --accepted "${CMAKE_CURRENT_SOURCE_DIR}/data/box-fit-accepted.po" -- ${BV2_SHIPPED_PO})
  add_test(NAME box_fit_stale COMMAND test_box_fit "${CMAKE_SOURCE_DIR}/content/languages/en.pot" ${BV2_BOX_FIT_FONTS}
    --accepted "${CMAKE_CURRENT_SOURCE_DIR}/data/box-fit-accepted-stale.po" -- "${CMAKE_SOURCE_DIR}/content/languages/ro.po")
  set_tests_properties(box_fit_stale PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL: ro.po: lang_editor_file is .*accepted overrun ro.po lang_editor_file matches no text.*accepted overrun ro.po lang_nope matches no text")
  add_test(NAME box_fit_qps COMMAND test_box_fit "${CMAKE_SOURCE_DIR}/content/languages/en.pot" ${BV2_BOX_FIT_FONTS} --
    "${CMAKE_CURRENT_SOURCE_DIR}/data/qps.po")
  set_tests_properties(box_fit_qps PROPERTIES PASS_REGULAR_EXPRESSION "FAIL: qps.po: ")
endif()

if(TARGET bv2_app_icon)
  add_executable(test_window_icon test_window_icon.cpp)
  target_link_libraries(test_window_icon PRIVATE zeven_client bv2_app_icon)
  bv2_target_defaults(test_window_icon)
  add_test(NAME window_icon COMMAND test_window_icon)
endif()
if(UNIX AND NOT APPLE)
  add_test(NAME sodium_fallback COMMAND ${CMAKE_COMMAND} --fresh -S ${CMAKE_CURRENT_SOURCE_DIR}/sodium_fallback
    -B ${BV2_TEST_SCRATCH}/sodium-fallback -G ${CMAKE_GENERATOR} -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM})
  # The hicolor tree installs where desktop environments look for the .desktop file's Icon=com.roboviolence.RoboViolence2
  set(icon_prefix "${BV2_TEST_SCRATCH}/install-icons")
  add_test(NAME install_hicolor_icons COMMAND sh -c "rm -rf '${icon_prefix}' && '${CMAKE_COMMAND}' --install '${CMAKE_BINARY_DIR}' --component icons --prefix '${icon_prefix}' > /dev/null && test -f '${icon_prefix}/share/icons/hicolor/128x128/apps/com.roboviolence.RoboViolence2.png'")
endif()

add_executable(test_babonet test_babonet.cpp)
target_link_libraries(test_babonet PRIVATE babonet)
bv2_target_defaults(test_babonet)
add_test(NAME babonet_large_message COMMAND test_babonet)
set_tests_properties(babonet_large_message PROPERTIES TIMEOUT 60)

add_executable(test_babonet_bad_key test_babonet_bad_key.cpp)
target_link_libraries(test_babonet_bad_key PRIVATE babonet)
bv2_target_defaults(test_babonet_bad_key)
add_test(NAME babonet_bad_partial_key COMMAND test_babonet_bad_key)
set_tests_properties(babonet_bad_partial_key PROPERTIES TIMEOUT 60)

add_executable(test_babonet_websocket test_babonet_websocket.cpp)
target_link_libraries(test_babonet_websocket PRIVATE babonet)
bv2_target_defaults(test_babonet_websocket)
add_test(NAME babonet_websocket COMMAND test_babonet_websocket)
set_tests_properties(babonet_websocket PROPERTIES TIMEOUT 60)

add_executable(test_babonet_udp test_babonet_udp.cpp)
target_link_libraries(test_babonet_udp PRIVATE babonet)
bv2_target_defaults(test_babonet_udp)
add_test(NAME babonet_udp_packets COMMAND test_babonet_udp)
set_tests_properties(babonet_udp_packets PROPERTIES TIMEOUT 60 RESOURCE_LOCK bv2_lan_port)

add_executable(test_babonet_ping test_babonet_ping.cpp)
target_link_libraries(test_babonet_ping PRIVATE babonet)
bv2_target_defaults(test_babonet_ping)
add_test(NAME babonet_ping_lan_port_taken COMMAND test_babonet_ping)
set_tests_properties(babonet_ping_lan_port_taken PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77 RESOURCE_LOCK bv2_lan_port)

add_executable(test_babonet_lan test_babonet_lan.cpp)
target_link_libraries(test_babonet_lan PRIVATE babonet)
bv2_target_defaults(test_babonet_lan)
add_test(NAME babonet_lan_port_shared COMMAND test_babonet_lan)
set_tests_properties(babonet_lan_port_shared PROPERTIES TIMEOUT 60 RESOURCE_LOCK bv2_lan_port)

if(UNIX AND NOT APPLE)
  add_executable(test_babonet_no_network test_babonet_no_network.cpp)
  target_link_libraries(test_babonet_no_network PRIVATE babonet)
  bv2_target_defaults(test_babonet_no_network)
  add_test(NAME babonet_no_network COMMAND test_babonet_no_network)
endif()

add_executable(test_credentials test_credentials.cpp)
target_link_libraries(test_credentials PRIVATE credentials)
bv2_target_defaults(test_credentials)
add_test(NAME credentials COMMAND test_credentials)

add_executable(test_retention test_retention.cpp ${CMAKE_SOURCE_DIR}/game/src/Retention.cpp)
target_include_directories(test_retention PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_retention)
add_test(NAME retention COMMAND test_retention "${BV2_TEST_SCRATCH}")

add_executable(test_fileio test_fileio.cpp ${CMAKE_SOURCE_DIR}/game/src/FileIO.cpp ${CMAKE_SOURCE_DIR}/game/src/MemIO.cpp)
target_include_directories(test_fileio PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
target_link_libraries(test_fileio PRIVATE zeven_core)
bv2_target_defaults(test_fileio)
add_test(NAME fileio COMMAND test_fileio "${BV2_TEST_SCRATCH}")

add_executable(test_ui_fit test_ui_fit.cpp)
target_include_directories(test_ui_fit PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_ui_fit)
add_test(NAME ui_fit COMMAND test_ui_fit)

add_executable(test_lang test_lang.cpp ${CMAKE_SOURCE_DIR}/game/src/Lang.cpp)
target_include_directories(test_lang PRIVATE ${CMAKE_SOURCE_DIR}/game/src ${CMAKE_SOURCE_DIR}/engine/zeven/include)  # FontCodes.h
bv2_target_defaults(test_lang)
add_test(NAME lang COMMAND test_lang "${BV2_TEST_SCRATCH}")
add_executable(test_paths test_paths.cpp ${CMAKE_SOURCE_DIR}/game/src/Paths.cpp)
target_include_directories(test_paths PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
target_link_libraries(test_paths PRIVATE zeven_core ${BV2_SQLITE_TARGET})
bv2_target_defaults(test_paths)
# Outside runtime/: its main/ would be found as the package before the test's own (exe folder comes before the working directory)
set_target_properties(test_paths PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
  set_target_properties(test_paths PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${cfg} "${CMAKE_CURRENT_BINARY_DIR}")
endforeach()
add_test(NAME paths COMMAND test_paths "${BV2_TEST_SCRATCH}")
add_executable(test_user_folder test_user_folder.cpp ${CMAKE_SOURCE_DIR}/game/src/Paths.cpp)  # ROBO-281
target_include_directories(test_user_folder PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
target_link_libraries(test_user_folder PRIVATE zeven_core ${BV2_SQLITE_TARGET})
bv2_target_defaults(test_user_folder)
add_test(NAME user_folder COMMAND test_user_folder "${BV2_TEST_SCRATCH}")

# ROBO-232: asset ids resolve through the compiled-in base pack manifest; literal ids in game code are all rows of it
add_executable(test_asset_registry test_asset_registry.cpp ${CMAKE_SOURCE_DIR}/game/src/AssetRegistry.cpp
  ${CMAKE_BINARY_DIR}/game/BasePackIds.cpp)
target_include_directories(test_asset_registry PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
target_link_libraries(test_asset_registry PRIVATE zeven_core)
bv2_target_defaults(test_asset_registry)
add_test(NAME asset_registry COMMAND test_asset_registry "${BV2_TEST_SCRATCH}")
add_test(NAME asset_ids COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_asset_ids.py ${CMAKE_SOURCE_DIR})

# ROBO-259: theme id aliases resolve to the four map looks, unknown ids to Wasteland
add_executable(test_map_themes test_map_themes.cpp)
target_include_directories(test_map_themes PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_map_themes)
add_test(NAME map_themes COMMAND test_map_themes)

# ROBO-292, ROBO-293: map piece picks by neighbours and map seed
add_executable(test_map_decor test_map_decor.cpp)
target_include_directories(test_map_decor PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_map_decor)
add_test(NAME map_decor COMMAND test_map_decor)

# ROBO-295: map lighting: glow placement, sun shadow, light pools, readability cap
add_executable(test_map_light test_map_light.cpp)
target_include_directories(test_map_light PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_map_light)
add_test(NAME map_light COMMAND test_map_light)

add_executable(test_map_props test_map_props.cpp)
target_include_directories(test_map_props PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_map_props)
add_test(NAME map_props COMMAND test_map_props)

# ROBO-298: decoration overrides: the .bvm section round trip and the picks they replace
add_executable(test_map_overrides test_map_overrides.cpp)
target_include_directories(test_map_overrides PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_map_overrides)
add_test(NAME map_overrides COMMAND test_map_overrides)

# ROBO-297: wall spray placement (game/src/MapSprays.h)
add_executable(test_map_sprays test_map_sprays.cpp)
target_include_directories(test_map_sprays PRIVATE ${CMAKE_SOURCE_DIR}/game/src ${CMAKE_SOURCE_DIR}/engine/zeven/include)
bv2_target_defaults(test_map_sprays)
add_test(NAME map_sprays COMMAND test_map_sprays)

# ROBO-258: skin names, bot faces, picker order and the team mask recolour
add_executable(test_skins test_skins.cpp)
target_include_directories(test_skins PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_skins)
add_test(NAME skins COMMAND test_skins)

# ROBO-239: tools/gltf-to-dko.py output loads through engine/dko (dko_probe) with the meshes, materials and dummy expected
add_executable(dko_probe dko_probe.cpp)
target_link_libraries(dko_probe PRIVATE dko zeven_console)  # dkt stand-ins: no GL context in tests
bv2_target_defaults(dko_probe)
add_test(NAME gltf_to_dko COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_gltf_to_dko.py ${CMAKE_SOURCE_DIR}
  "${BV2_TEST_SCRATCH}" $<TARGET_FILE:dko_probe>)

if(BV2_BUILD_CLIENT)
  # ROBO-260: the art pack's install checks (no SDL, no network)
  add_executable(test_art_pack test_art_pack.cpp ${CMAKE_SOURCE_DIR}/game/src/ArtPack.cpp)
  target_include_directories(test_art_pack PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
  target_link_libraries(test_art_pack PRIVATE zeven_core credentials)
  bv2_target_defaults(test_art_pack)
  add_test(NAME art_pack COMMAND test_art_pack "${BV2_TEST_SCRATCH}")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
# ROBO-261: RV2_ASSETS fetches (cmake/RV2Assets.cmake) from local fixtures, the install's original-file check, and the
# same check in the package builder
add_test(NAME assets_fetch COMMAND ${CMAKE_COMMAND} -DSOURCE=${CMAKE_SOURCE_DIR} -DSCRATCH=${BV2_TEST_SCRATCH}
  -DPYTHON=${Python3_EXECUTABLE} -P ${CMAKE_CURRENT_SOURCE_DIR}/assets_fetch.cmake)
add_test(NAME package_originals COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_package_originals.py
  "${BV2_TEST_SCRATCH}")
add_test(NAME defaults_cfg COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_defaults_cfg.py)
add_test(NAME app_icon COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_app_icon.py)
add_test(NAME app_name COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_app_name.py)
# The release text reaches the client binary (ADR 0046)
if(TARGET bv2)
  add_test(NAME client_version COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_client_version.py $<TARGET_FILE:bv2> "${ROBOVIOLENCE2_VERSION_TEXT}")
endif()
add_test(NAME discord_release_post COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_discord_release_post.py)
add_test(NAME installer_licence COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_installer_licence.py)
add_test(NAME review_record COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_review_record.py)
add_test(NAME review_diff_rules COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_review_diff_rules.py)
add_test(NAME ci_test_summary COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_ci_test_summary.py)
add_test(NAME ci_build COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_ci_build.py)
add_test(NAME store_symbols COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_store_symbols.py)
# Nightly flake watch: one issue per flaky test (tools/flake-issues.py, ROBO-237)
add_test(NAME flake_issues COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_flake_issues.py)
add_test(NAME merge_risk COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_merge_risk.py)
# docs/protocol.md matches netPacket.h and PacketCheck.cpp (ROBO-371)
add_test(NAME protocol_doc COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/protocol-doc.py --check)
add_test(NAME lint_changed COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_lint_changed.py)
add_test(NAME docs_only COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_docs_only.py)
add_test(NAME backlog_move COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_backlog_move.py)
add_test(NAME dependabot_automerge COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_dependabot_automerge.py)
add_test(NAME vcpkg_ports_diff COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_vcpkg_ports_diff.py)
add_test(NAME token_expiry COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_token_expiry.py)
add_test(NAME workflow_metrics COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_workflow_metrics.py)
add_test(NAME golden_report COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_golden_report.py)
add_test(NAME real_art_pack COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_real_art_pack.py)  # ROBO-315, offline
add_test(NAME claude_guard COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_claude_guard.py)
find_program(BV2_DPKG_SHLIBDEPS dpkg-shlibdeps)  # dpkg-dev (build-essential pulls it in)
if(UNIX AND NOT APPLE AND BV2_DPKG_SHLIBDEPS AND TARGET bv2 AND TARGET bv2dedicated)
  add_test(NAME make_deb COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_make_deb.py "${CMAKE_BINARY_DIR}" "${BV2_TEST_SCRATCH}")
endif()
# Release only: the symbols ROBO-188 splits off (ADR 0051)
if(CMAKE_BUILD_TYPE STREQUAL "Release" AND TARGET bv2 AND TARGET bv2dedicated AND TARGET bv2master)
  add_test(NAME split_symbols COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_split_symbols.py "${BV2_RUNTIME_DIR}" "${BV2_TEST_SCRATCH}")
endif()
add_test(NAME lang_check COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_lang_check.py "${BV2_TEST_SCRATCH}")
add_test(NAME lang_literals COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_lang_literals.py "${BV2_TEST_SCRATCH}")
add_test(NAME lang_kit COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_lang_kit.py "${BV2_TEST_SCRATCH}")
add_test(NAME lang_pseudo COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_lang_pseudo.py "${BV2_TEST_SCRATCH}")
# ROBO-321: the LLM translation pipeline with a fake model; skipped where gettext's msgmerge is missing
add_test(NAME lang_translate COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_lang_translate.py "${BV2_TEST_SCRATCH}")
set_tests_properties(lang_translate PROPERTIES SKIP_RETURN_CODE 77)
add_test(NAME installer_l10n COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_installer_l10n.py "${BV2_TEST_SCRATCH}")
add_test(NAME osv_vcpkg COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_osv_vcpkg.py "${BV2_TEST_SCRATCH}")

# Phase T3: the autotest runner, then the client on autotest scripts (Linux under Xvfb, so only where it is installed;
# macOS natively). Expected exit codes: 0 pass, 1 failed expect, 2 timeout.
add_executable(test_autotest test_autotest.cpp ${CMAKE_SOURCE_DIR}/game/src/Autotest.cpp)
target_include_directories(test_autotest PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_autotest)
add_test(NAME autotest_runner COMMAND test_autotest)
add_executable(test_frame_pacing test_frame_pacing.cpp)
target_include_directories(test_frame_pacing PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_frame_pacing)
add_test(NAME frame_pacing COMMAND test_frame_pacing)
add_executable(test_input_latch test_input_latch.cpp)
target_include_directories(test_input_latch PRIVATE ${CMAKE_SOURCE_DIR}/engine/zeven/src)
bv2_target_defaults(test_input_latch)
add_test(NAME input_latch COMMAND test_input_latch)
add_executable(test_menu_key test_menu_key.cpp)
target_include_directories(test_menu_key PRIVATE ${CMAKE_SOURCE_DIR}/game/src ${CMAKE_SOURCE_DIR}/engine/zeven/include)
bv2_target_defaults(test_menu_key)
add_test(NAME menu_key COMMAND test_menu_key)

add_executable(test_mouse_glyph test_mouse_glyph.cpp)
target_include_directories(test_mouse_glyph PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_mouse_glyph)
add_test(NAME mouse_glyph COMMAND test_mouse_glyph)

add_executable(test_editor_pick test_editor_pick.cpp)
target_include_directories(test_editor_pick PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_editor_pick)
add_test(NAME editor_pick COMMAND test_editor_pick)

add_executable(test_hud_text test_hud_text.cpp)
target_include_directories(test_hud_text PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_hud_text)
add_test(NAME hud_text COMMAND test_hud_text)
add_test(NAME content_maps COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_content_maps.py ${CMAKE_SOURCE_DIR} "${BV2_DATA_DIR}")
find_program(ROBOVIOLENCE2_XVFB Xvfb)
if(TARGET bv2 AND (APPLE OR ROBOVIOLENCE2_XVFB))
  set(ROBOVIOLENCE2_AUTOTEST ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/run_autotest.py $<TARGET_FILE:bv2> "${BV2_TEST_SCRATCH}/autotest")
  add_test(NAME autotest_menu_host COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/menu-host.txt 0 "autotest: PASS")
  add_test(NAME autotest_fail COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/fail.txt 1 "autotest: FAIL line 3: expect-console" --timeout 5)
  add_test(NAME autotest_timeout COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/timeout.txt 2 "autotest: TIMEOUT line 3: wait 600" --timeout 5)
  add_test(NAME autotest_quit COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/quit.txt 1 "autotest: FAIL the client quit at line 4: expect-scene game")
  # An init failure (no OpenGL library) ends the run with a result line, not in a message box (ROBO-104)
  add_test(NAME autotest_init_failure COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/usage.txt 1 "autotest: FAIL the client failed to start")
  add_test(NAME autotest_usage COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/usage.txt 0 "autotest: PASS")
  add_test(NAME autotest_editor_open COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/editor-open.txt 0 "autotest: PASS")
  add_test(NAME autotest_match_menu_hint COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/match-menu-hint.txt 0 "autotest: PASS")
  add_test(NAME autotest_bad_language COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/bad-language.txt 0 "autotest: PASS" --config ${CMAKE_CURRENT_SOURCE_DIR}/autotest/bad-language.cfg)
  # One map per look on the fixture art pack loads all its map pieces (ROBO-302)
  add_test(NAME autotest_art_pack_looks COMMAND ${ROBOVIOLENCE2_AUTOTEST} ${CMAKE_CURRENT_SOURCE_DIR}/autotest/art-pack-looks.txt 0 "autotest: PASS" --art-pack)
  add_test(NAME corrupt_map_preview COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_corrupt_map_preview.py $<TARGET_FILE:bv2> "${BV2_TEST_SCRATCH}/autotest")
  if(NOT APPLE) # needs its own Xvfb, as the goldens
    add_test(NAME editor_gameplay COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_editor_gameplay.py $<TARGET_FILE:bv2> "${BV2_TEST_SCRATCH}/autotest")
    add_test(NAME screenshot_keys COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_screenshot_keys.py $<TARGET_FILE:bv2> "${BV2_TEST_SCRATCH}/autotest")
    set_tests_properties(editor_gameplay screenshot_keys PROPERTIES TIMEOUT 180 RESOURCE_LOCK bv2_server_port)
  endif()
  set_tests_properties(autotest_init_failure PROPERTIES ENVIRONMENT "SDL_OPENGL_LIBRARY=missing")
  set_tests_properties(autotest_menu_host autotest_fail autotest_timeout autotest_quit autotest_init_failure autotest_usage autotest_editor_open autotest_match_menu_hint autotest_bad_language autotest_art_pack_looks corrupt_map_preview PROPERTIES TIMEOUT 180 RESOURCE_LOCK bv2_server_port)
endif()

# Phase T4: server, master and autotest clients together (tests/e2e/e2e.py; Xvfb, so Linux only)
if(TARGET bv2 AND TARGET bv2dedicated AND TARGET bv2master AND ROBOVIOLENCE2_XVFB AND NOT APPLE)
  foreach(scenario join_leave password chat kick ban master_list browser_tab_list ctf_capture ctf_capture_art_pack ctf_capture_theme_pack ctf_flag_animation ghost user_map weapon_choice grenade rocket flamethrower photon_rifle nuke)
    add_test(NAME e2e_${scenario} COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/e2e/e2e.py "${BV2_RUNTIME_DIR}" "${BV2_TEST_SCRATCH}/e2e" ${scenario})
    set_tests_properties(e2e_${scenario} PROPERTIES TIMEOUT 300 RESOURCE_LOCK "bv2_server_port;bv2_master_port")
  endforeach()
endif()

# Phase T7: screenshots against tests/golden/*.png (screenshots.py; Xvfb, so Linux only: goldens are Mesa llvmpipe frames)
if(TARGET bv2 AND ROBOVIOLENCE2_XVFB AND NOT APPLE)
  foreach(shot main-menu welcome options scoreboard appearance desktop options-custom art-pack-menu art-pack-game art-pack-appearance theme-pack pl-main-menu pl-options pl-scoreboard pl-editor qps-options qps-host)
    add_test(NAME screenshot_${shot} COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/screenshots.py $<TARGET_FILE:bv2> "${BV2_TEST_SCRATCH}/screenshots" ${shot})
    set_tests_properties(screenshot_${shot} PROPERTIES TIMEOUT 180 RESOURCE_LOCK bv2_server_port)
  endforeach()
endif()

if(WIN32 AND TARGET bv2 AND TARGET bv2dedicated AND TARGET bv2master)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_test(NAME windows_no_crt_dlls
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_deps.py
      $<TARGET_FILE:bv2> $<TARGET_FILE:bv2dedicated> $<TARGET_FILE:bv2master>)
endif()

# Helpers of the playtest agent (tools/playtest/agent.sh, macOS), the staging deploy agent (tools/staging/deploy.sh) and its health watcher
find_program(BV2_JQ jq)
if(UNIX AND BV2_JQ)
  add_test(NAME playtest_agent COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_playtest_agent.sh "${BV2_TEST_SCRATCH}/playtest-agent")
  add_test(NAME staging_deploy COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_staging_deploy.sh "${BV2_TEST_SCRATCH}/staging-deploy")
elseif(UNIX)
  message(STATUS "jq not found: tests playtest_agent and staging_deploy not added")
endif()
if(UNIX)
  add_test(NAME health_watch COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_health_watch.sh "${BV2_TEST_SCRATCH}/health-watch")
endif()
# Cloud session setup (tools/cloud-setup.sh, ROBO-225)
if(UNIX)
  add_test(NAME cloud_setup COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_cloud_setup.sh "${BV2_TEST_SCRATCH}/cloud-setup")
  # Pack manifest check (tools/check-pack.py, ROBO-231, ADR 0065)
  add_test(NAME check_pack COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_check_pack.sh "${BV2_TEST_SCRATCH}/check-pack")
  # The fixture art pack the art-pack goldens and e2e scenario stack over the base pack passes check-pack --base (ROBO-264)
  add_test(NAME art_pack_fixture COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/art_pack_fixture.py
    ${CMAKE_SOURCE_DIR}/content/base-pack.tsv "${BV2_TEST_SCRATCH}/art-pack-fixture")
  # ARCHITECTURE.md module rows (tools/check-architecture.sh, ROBO-235)
  add_test(NAME check_architecture COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_check_architecture.sh "${BV2_TEST_SCRATCH}/check-architecture")
endif()
# The generated placeholder data root is the base pack: every manifest row has author, licence and a file (ADR 0065), and
# its textures pass the art pack rules too (--base, ROBO-264)
if(TARGET bv2_placeholder_content)
  add_test(NAME base_pack COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/check-pack.py "${BV2_DATA_DIR}" --base ${CMAKE_SOURCE_DIR}/content/base-pack.tsv)
endif()

add_executable(test_audio_levels test_audio_levels.cpp)
target_include_directories(test_audio_levels PRIVATE ${CMAKE_SOURCE_DIR}/game/src)
bv2_target_defaults(test_audio_levels)
add_test(NAME audio_levels COMMAND test_audio_levels)
