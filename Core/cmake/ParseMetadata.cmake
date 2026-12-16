# ParseMetadata.cmake - Parses PrismEngine's meta/metadata.json
# Supports a "general" section and per-platform configuration under "platforms.<platform>".

# Helper macro to read a JSON string field with fallback
macro(_prism_json_get OUT_VAR JSON_STR)
    string(JSON _TMP_VAL ERROR_VARIABLE _TMP_ERR GET "${JSON_STR}" ${ARGN})
    if(NOT _TMP_ERR AND NOT "${_TMP_VAL}" STREQUAL "")
        set(${OUT_VAR} "${_TMP_VAL}")
    endif()
endmacro()

# Defaults
set(PRISM_META_NAME "${PRISM_GAME_NAME}")
set(PRISM_META_VERSION "1.0.0")
set(PRISM_META_DESC "${PRISM_GAME_NAME}")
set(PRISM_META_SHORT_DESC "${PRISM_GAME_NAME}")
set(PRISM_META_LONG_DESC "${PRISM_GAME_NAME}")
set(PRISM_META_PUBLISHER "")
set(PRISM_META_WEBSITE "")
set(PRISM_META_LICENSE "")
set(PRISM_META_ID "com.prismengine.${PRISM_GAME_NAME}")
set(PRISM_3DS_BANNER "")
set(PRISM_3DS_BANNER_AUDIO "")
set(PRISM_3DS_UNIQUE_ID "")
set(PRISM_3DS_PRODUCT_CODE "")
set(PRISM_3DS_ICON "")

if(EXISTS "${PRISM_METADATA_FILE}")
    file(READ "${PRISM_METADATA_FILE}" _META_JSON)

    # --- General Metadata (supports "general" object, with top-level fallback) ---
    _prism_json_get(PRISM_META_NAME "${_META_JSON}" "name")
    _prism_json_get(PRISM_META_NAME "${_META_JSON}" "general" "name")

    _prism_json_get(PRISM_GAME_AUTHOR "${_META_JSON}" "author")
    _prism_json_get(PRISM_GAME_AUTHOR "${_META_JSON}" "general" "author")

    _prism_json_get(PRISM_META_VERSION "${_META_JSON}" "version")
    _prism_json_get(PRISM_META_VERSION "${_META_JSON}" "general" "version")

    _prism_json_get(PRISM_META_DESC "${_META_JSON}" "description")
    _prism_json_get(PRISM_META_DESC "${_META_JSON}" "general" "description")
    set(PRISM_META_SHORT_DESC "${PRISM_META_DESC}")
    set(PRISM_META_LONG_DESC "${PRISM_META_DESC}")

    _prism_json_get(PRISM_META_SHORT_DESC "${_META_JSON}" "general" "short_description")
    _prism_json_get(PRISM_META_LONG_DESC "${_META_JSON}" "general" "long_description")

    _prism_json_get(PRISM_META_PUBLISHER "${_META_JSON}" "general" "publisher")
    _prism_json_get(PRISM_META_WEBSITE "${_META_JSON}" "general" "website")
    _prism_json_get(PRISM_META_LICENSE "${_META_JSON}" "general" "license")
    _prism_json_get(PRISM_META_ID "${_META_JSON}" "general" "id")

    # --- Active Platform Overrides ---
    string(TOLOWER "${ENGINE_PLATFORM}" _PLAT_KEY)

    _prism_json_get(PRISM_META_NAME "${_META_JSON}" "platforms" "${_PLAT_KEY}" "name")
    _prism_json_get(PRISM_META_VERSION "${_META_JSON}" "platforms" "${_PLAT_KEY}" "version")
    _prism_json_get(PRISM_META_DESC "${_META_JSON}" "platforms" "${_PLAT_KEY}" "description")
    _prism_json_get(PRISM_META_SHORT_DESC "${_META_JSON}" "platforms" "${_PLAT_KEY}" "short_description")
    _prism_json_get(PRISM_META_LONG_DESC "${_META_JSON}" "platforms" "${_PLAT_KEY}" "long_description")
    _prism_json_get(PRISM_META_ID "${_META_JSON}" "platforms" "${_PLAT_KEY}" "id")

    # --- Per-Platform Icons (multiple sizes) ---
    # Collects all keys under "platforms.<platform>.icons" into PRISM_PLATFORM_ICON_<SIZE>
    string(JSON _ICONS_TYPE ERROR_VARIABLE _ICONS_ERR TYPE "${_META_JSON}" "platforms" "${_PLAT_KEY}" "icons")
    if(NOT _ICONS_ERR AND _ICONS_TYPE STREQUAL "OBJECT")
        string(JSON _ICONS_LEN LENGTH "${_META_JSON}" "platforms" "${_PLAT_KEY}" "icons")
        if(_ICONS_LEN GREATER 0)
            math(EXPR _ICONS_MAX "${_ICONS_LEN} - 1")
            foreach(_IDX RANGE 0 ${_ICONS_MAX})
                string(JSON _SIZE_KEY MEMBER "${_META_JSON}" "platforms" "${_PLAT_KEY}" "icons" ${_IDX})
                string(JSON _ICON_REL ERROR_VARIABLE _ICON_VAL_ERR GET "${_META_JSON}" "platforms" "${_PLAT_KEY}" "icons" "${_SIZE_KEY}")
                if(NOT _ICON_VAL_ERR AND NOT "${_ICON_REL}" STREQUAL "")
                    string(TOUPPER "${_SIZE_KEY}" _SIZE_UPPER)
                    string(REPLACE "-" "_" _SIZE_UPPER "${_SIZE_UPPER}")
                    set(PRISM_PLATFORM_ICON_${_SIZE_UPPER} "${CMAKE_SOURCE_DIR}/${_ICON_REL}")
                endif()
            endforeach()
        endif()
    endif()

    # --- Legacy & Convenience Platform Icon Variables ---
    # Wii (128x48 HBC icon.png)
    _prism_json_get(_WII_ICON "${_META_JSON}" "wii" "icon")
    _prism_json_get(_WII_ICON "${_META_JSON}" "platforms" "wii" "icon")
    _prism_json_get(_WII_ICON "${_META_JSON}" "platforms" "wii" "icons" "default")
    _prism_json_get(_WII_ICON "${_META_JSON}" "platforms" "wii" "icons" "128x48")
    if(DEFINED _WII_ICON AND NOT "${_WII_ICON}" STREQUAL "")
        set(PRISM_WII_ICON "${CMAKE_SOURCE_DIR}/${_WII_ICON}")
    endif()

    # 3DS (48x48 / 24x24 SMDH icon)
    _prism_json_get(_3DS_ICON "${_META_JSON}" "3ds" "icon")
    _prism_json_get(_3DS_ICON "${_META_JSON}" "platforms" "3ds" "icon")
    _prism_json_get(_3DS_ICON "${_META_JSON}" "platforms" "3ds" "icons" "default")
    _prism_json_get(_3DS_ICON "${_META_JSON}" "platforms" "3ds" "icons" "48x48")
    if(DEFINED _3DS_ICON AND NOT "${_3DS_ICON}" STREQUAL "")
        set(PRISM_3DS_ICON "${CMAKE_SOURCE_DIR}/${_3DS_ICON}")
    endif()

    _prism_json_get(_3DS_BANNER "${_META_JSON}" "platforms" "3ds" "banner")
    _prism_json_get(_3DS_BANNER_AUDIO "${_META_JSON}" "platforms" "3ds" "banner_audio")
    _prism_json_get(PRISM_3DS_UNIQUE_ID "${_META_JSON}" "platforms" "3ds" "unique_id")
    _prism_json_get(PRISM_3DS_PRODUCT_CODE "${_META_JSON}" "platforms" "3ds" "product_code")

    if(NOT "${_3DS_BANNER}" STREQUAL "")
        set(PRISM_3DS_BANNER "${CMAKE_SOURCE_DIR}/${_3DS_BANNER}")
    endif()
    if(NOT "${_3DS_BANNER_AUDIO}" STREQUAL "")
        set(PRISM_3DS_BANNER_AUDIO "${CMAKE_SOURCE_DIR}/${_3DS_BANNER_AUDIO}")
    endif()

endif()
