#
# Copyright (c) 2015 Pavlo Lavrenenko
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
#

cmake_minimum_required(VERSION 3.9)
project (SVDLL)

set (SVDLL_LIBRARY server)
set (SVDLL_WASM_LIBRARY server_wasm)

if(NOT MSVC)
	add_compile_options(-fno-exceptions) # GCC/Clang flag
	add_compile_options(-fno-rtti) # GCC/Clang flag
	add_compile_options(-Wno-invalid-offsetof) # GCC/Clang flag
	add_compile_options(-fvisibility=hidden) # GCC/Clang flag
	add_definitions(-D_LINUX) # It seems enough for all non-Win32 systems
	add_definitions(-Dstricmp=strcasecmp -Dstrnicmp=strncasecmp -D_snprintf=snprintf -D_vsnprintf=vsnprintf )
	if(CMAKE_BUILD_TYPE MATCHES "Release"
		OR (CMAKE_BUILD_TYPE MATCHES "RelWithDebInfo"
		AND CMAKE_SYSTEM_NAME STREQUAL "Android"))
		add_compile_options(-fno-unwind-tables -fno-asynchronous-unwind-tables) # GCC/Clang flag
		add_compile_options(-fomit-frame-pointer) # GCC/Clang flag
		add_compile_options(-ftree-vectorize) # GCC/Clang flag
		add_compile_options(-funsafe-math-optimizations) # GCC/Clang flag
	endif()
else()
	add_definitions(-D_CRT_SECURE_NO_WARNINGS -D_CRT_NONSTDC_NO_DEPRECATE)
endif()

set (SVDLL_SOURCES
	agrunt.cpp
	airtank.cpp
	aflock.cpp
	animating.cpp
	animation.cpp
	apache.cpp
	barnacle.cpp
	barney.cpp
	bigmomma.cpp
	bloater.cpp
	bmodels.cpp
	bullsquid.cpp
	buttons.cpp
	cbase.cpp
	client.cpp
	combat.cpp
	controller.cpp
	crossbow.cpp
	crowbar.cpp
	defaultai.cpp
	doors.cpp
	effects.cpp
	egon.cpp
	explode.cpp
	flyingmonster.cpp
	func_break.cpp
	func_tank.cpp
	game.cpp
	gamerules.cpp
	gargantua.cpp
	gauss.cpp
	genericmonster.cpp
	ggrenade.cpp
	globals.cpp
	glock.cpp
	gman.cpp
	h_ai.cpp
	h_battery.cpp
	h_cine.cpp
	h_cycler.cpp
	h_export.cpp
	handgrenade.cpp
	hassassin.cpp
	headcrab.cpp
	healthkit.cpp
	hgrunt.cpp
	hornet.cpp
	hornetgun.cpp
	houndeye.cpp
	ichthyosaur.cpp
	islave.cpp
	items.cpp
	leech.cpp
	lights.cpp
	maprules.cpp
	monstermaker.cpp
	monsters.cpp
	monsterstate.cpp
	mortar.cpp
	mp5.cpp
	multiplay_gamerules.cpp
	nihilanth.cpp
	nodes.cpp
	observer.cpp
	osprey.cpp
	pathcorner.cpp
	plane.cpp
	plats.cpp
	player.cpp
	playermonster.cpp
	python.cpp
	rat.cpp
	roach.cpp
	rpg.cpp
	satchel.cpp
	schedule.cpp
	scientist.cpp
	scripted.cpp
	shotgun.cpp
	singleplay_gamerules.cpp
	skill.cpp
	sound.cpp
	soundent.cpp
	spectator.cpp
	squadmonster.cpp
	squeakgrenade.cpp
	subs.cpp
	talkmonster.cpp
	teamplay_gamerules.cpp
	tempmonster.cpp
	tentacle.cpp
	triggers.cpp
	tripmine.cpp
	turret.cpp
	util.cpp
	vehicle.cpp
	weapons.cpp
	world.cpp
	xen.cpp
	zombie.cpp
	../pm_shared/pm_debug.c
	../pm_shared/pm_math.c
	../pm_shared/pm_shared.c
	../public/safe_snprintf.c
)

if (EMSCRIPTEN)
set (SVDLL_SOURCES
	${SVDLL_SOURCES}
	wasm_thunk.cpp
)
endif()

if (HAVE_STRLCPY)
	add_definitions(-DHAVE_STRLCPY)
else()
	list(APPEND SVDLL_SOURCES
		../external/openbsd/strlcpy.c)
endif()

if (HAVE_STRLCAT)
	add_definitions(-DHAVE_STRLCAT)
else()
	list(APPEND SVDLL_SOURCES
		../external/openbsd/strlcat.c)
endif()

include_directories (. wpn_shared ../common ../engine ../pm_shared ../game_shared ../public)

if(MSVC)
	set(SVDLL_SOURCES
		${SVDLL_SOURCES}
		hl.def)
endif()

if(USE_VOICEMGR)
	set(SVDLL_SOURCES
		${SVDLL_SOURCES}
		../game_shared/voice_gamemgr.cpp)
else()
	add_definitions(-DNO_VOICEGAMEMGR)
endif()



if(EMSCRIPTEN)
	# Emscripten: object lib + thunks
	set(THUNKS_CPP ${CMAKE_BINARY_DIR}/generated_thunks.cpp)

add_compile_options(-gsource-map -g)
add_link_options(-gsource-map -g)

    add_library(${SVDLL_LIBRARY} OBJECT ${SVDLL_SOURCES})

	add_custom_command(
	  OUTPUT "${THUNKS_CPP}"
	  COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/genExportList.py
	          $<TARGET_OBJECTS:${SVDLL_LIBRARY}>    # list of .o files
	          --out "${THUNKS_CPP}"
	  BYPRODUCTS "${THUNKS_CPP}"
	  COMMAND_EXPAND_LISTS
	  VERBATIM
	)
	add_custom_target(gen_thunks DEPENDS "${THUNKS_CPP}")
	add_dependencies(gen_thunks ${SVDLL_LIBRARY})

    add_executable(${SVDLL_WASM_LIBRARY}  $<TARGET_OBJECTS:${SVDLL_LIBRARY}> ${THUNKS_CPP})
	target_link_libraries(${SVDLL_WASM_LIBRARY} vcs_info)


  # Link as a side module (a real .wasm "shared lib")
  target_link_options(${SVDLL_LIBRARY} PRIVATE
  -sSTANDALONE_WASM=1        # driver flag -> emcc
  -sALLOW_TABLE_GROWTH       # driver flag -> emcc
  -sERROR_ON_UNDEFINED_SYMBOLS=0
  -sNO_FILESYSTEM=1
  -Wl,--no-entry             # real linker flag -> wasm-ld
  -Wl,--export=__wasm_call_ctors
  )
  target_link_options(${SVDLL_WASM_LIBRARY} PRIVATE
  -sSTANDALONE_WASM=1        # driver flag -> emcc
  -sALLOW_TABLE_GROWTH       # driver flag -> emcc
  -sERROR_ON_UNDEFINED_SYMBOLS=0
  -sNO_FILESYSTEM=1
  -Wl,--no-entry             # real linker flag -> wasm-ld
  -Wl,--export=__wasm_call_ctors
  )

  # Make sure it ends with .wasm
  set_target_properties(${SVDLL_WASM_LIBRARY} PROPERTIES
    OUTPUT_NAME "server"
    SUFFIX ".wasm"
  )

  set(SVDLL_NAME "${SERVER_LIBRARY_NAME}")
  set_target_postfix_with_name(${SVDLL_LIBRARY} ${SVDLL_NAME})


else()
	# Regular shared lib

    add_library(${SVDLL_LIBRARY} SHARED ${SVDLL_SOURCES})

	target_link_libraries(${SVDLL_LIBRARY} vcs_info)

	set_target_properties (${SVDLL_LIBRARY} PROPERTIES POSITION_INDEPENDENT_CODE 1)

	if(APPLE AND NOT "${SERVER_LIBRARY_NAME_OSX}" STREQUAL "")
		# on Apple platforms we always use gamedll_osx liblist/gameinfo key, if it's set
		set(SVDLL_NAME "${SERVER_LIBRARY_NAME_OSX}")
	elseif(NOT WIN32 AND NOT "${SERVER_LIBRARY_NAME_LINUX}" STREQUAL "")
		# on non-Windows platforms we use gamedll_linux liblist/gameinfo key, if it's set
		set(SVDLL_NAME "${SERVER_LIBRARY_NAME_LINUX}")
	else()
		# on Windows or if no gamedll_osx or gamedll_linux is set, use default gamedll key
		set(SVDLL_NAME "${SERVER_LIBRARY_NAME}")
	endif()

	set_target_postfix_with_name(${SVDLL_LIBRARY} ${SVDLL_NAME})

	set_property(TARGET ${SVDLL_LIBRARY} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

	if(HAVE_LTO)
		set_property(TARGET ${SVDLL_LIBRARY} PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
	endif()

	install(TARGETS ${SVDLL_LIBRARY}
		RUNTIME DESTINATION "${GAMEDIR}/${SERVER_INSTALL_DIR}/"
		LIBRARY DESTINATION "${GAMEDIR}/${SERVER_INSTALL_DIR}/"
		PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
			GROUP_READ GROUP_EXECUTE
			WORLD_READ WORLD_EXECUTE)

	if(CMAKE_BUILD_TYPE MATCHES "Release" AND NOT WIN32)
		add_custom_command(TARGET ${SVDLL_LIBRARY}
				POST_BUILD DEPENDS ${SVDLL_LIBRARY}
				COMMAND ${CMAKE_STRIP} -s $<TARGET_FILE:${SVDLL_LIBRARY}>)
	endif()


endif()
