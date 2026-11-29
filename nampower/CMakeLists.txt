set(DLL_NAME nampower)

include_directories(${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR})

set(SOURCE_FILES
        types.h
        logging.hpp
        logging.cpp
        cdatastore.hpp
        cdatastore.cpp
        castqueue.h
        cooldown.hpp
        game.hpp
        game.cpp
        main.hpp
        main.cpp
        custom_events.hpp
        custom_events.cpp
        settings.hpp
        settings.cpp
        registration.hpp
        registration.cpp
        chat.hpp
        chat.cpp
        offsets.hpp
        helper.cpp
        helper.hpp
        spellcast.hpp
        spellcast.cpp
        spellchannel.cpp
        spellevents.hpp
        spellevents.cpp
        misc_scripts.hpp
        misc_scripts.cpp
        file_scripts.cpp
        spell_scripts.cpp
        cooldown_scripts.cpp
        item_scripts.cpp
        items.hpp
        items.cpp
        dbc_fields.hpp
        dbc_fields.cpp
        unit_fields.hpp
        unit_fields.cpp
        party_member_fields.hpp
        party_member_fields.cpp
        auras.hpp
        auras.cpp
        lua_refs.hpp
        lua_refs.cpp
        autoattack.hpp
        autoattack.cpp
        player_scripts.hpp
        player_scripts.cpp
        unit_scripts.cpp
        pet.hpp
        pet.cpp
        unit.hpp
        unit.cpp
        tooltip.hpp
        tooltip.cpp
        quest.cpp
        embedded_addon.cpp
)

add_library(${DLL_NAME} SHARED ${SOURCE_FILES})

# The NampowerSettings addon (embed/NampowerSettings) goes into the DLL as an RCDATA resource,
# which embedded_addon.cpp serves to the client in place of any copy in Interface\AddOns.
include("${CMAKE_SOURCE_DIR}/cmake/embed_addon.cmake")
embed_addon(
        TARGET ${DLL_NAME}
        ADDON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/embed/NampowerSettings"
        RESOURCE_ID 101
        OUT_DIR "${CMAKE_BINARY_DIR}/generated")

# The version comes from the release tag CI builds (-DNAMPOWER_TAG=vX.Y.Z). Any other build reports 9999.99.99,
# newer than every release, so addons that check GetNampowerVersion() for a feature accept it.
set(NAMPOWER_TAG "" CACHE STRING "Release tag to build as (vX.Y.Z); empty for a development build")
if (NAMPOWER_TAG MATCHES "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
    set(NAMPOWER_VERSION ${CMAKE_MATCH_1} ${CMAKE_MATCH_2} ${CMAKE_MATCH_3} 0)
elseif (NAMPOWER_TAG STREQUAL "")
    set(NAMPOWER_VERSION 9999 99 99 1)
else ()
    message(FATAL_ERROR "NAMPOWER_TAG '${NAMPOWER_TAG}' is not vMAJOR.MINOR.PATCH")
endif ()
list(GET NAMPOWER_VERSION 0 NAMPOWER_VERSION_MAJOR)
list(GET NAMPOWER_VERSION 1 NAMPOWER_VERSION_MINOR)
list(GET NAMPOWER_VERSION 2 NAMPOWER_VERSION_PATCH)
list(GET NAMPOWER_VERSION 3 NAMPOWER_DEVELOPMENT_BUILD)
message(STATUS "nampower version ${NAMPOWER_VERSION_MAJOR}.${NAMPOWER_VERSION_MINOR}.${NAMPOWER_VERSION_PATCH}")
target_compile_definitions(${DLL_NAME} PRIVATE
        NAMPOWER_VERSION_MAJOR=${NAMPOWER_VERSION_MAJOR}
        NAMPOWER_VERSION_MINOR=${NAMPOWER_VERSION_MINOR}
        NAMPOWER_VERSION_PATCH=${NAMPOWER_VERSION_PATCH}
        NAMPOWER_DEVELOPMENT_BUILD=${NAMPOWER_DEVELOPMENT_BUILD})
target_link_libraries(${DLL_NAME} minhook)

# Compile every source file as its own parallel job (MSBuild's MultiToolTask); without it MSBuild
# compiles a project's files one after another.
set_target_properties(${DLL_NAME} PROPERTIES VS_GLOBAL_UseMultiToolTask true)

# Generate MAP file for debugging crashes
target_link_options(${DLL_NAME} PRIVATE /MAP)

# Emit full debug symbols (PDB) even in Release so shipped crashes can be
# symbolicated. /Zi produces the debug info; /DEBUG writes the PDB and stamps its
# GUID into the DLL. /DEBUG defaults to /OPT:NOREF,NOICF, so re-enable
# /OPT:REF,ICF to keep the same dead-code elimination and COMDAT folding as a
# plain Release build (i.e. the symbols are added without bloating the binary).
target_compile_options(${DLL_NAME} PRIVATE /Zi)
target_link_options(${DLL_NAME} PRIVATE /DEBUG /OPT:REF /OPT:ICF)

install(TARGETS ${DLL_NAME} RUNTIME DESTINATION "${CMAKE_INSTALL_PREFIX}")
install(FILES $<TARGET_PDB_FILE:${DLL_NAME}> DESTINATION "${CMAKE_INSTALL_PREFIX}")
