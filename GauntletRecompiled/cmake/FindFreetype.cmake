# Prebuilt FreeType from the Zelda64Recomp checkout (used by RmlUi for font rendering).
set(FREETYPE_FOUND TRUE)
set(FREETYPE_INCLUDE_DIRS ${EXT_LIB}/freetype-windows-binaries/include)
set(FREETYPE_LIBRARIES "${EXT_LIB}/freetype-windows-binaries/release static/vs2015-2022/win64/freetype.lib")
if (NOT TARGET Freetype::Freetype)
    add_library(Freetype::Freetype STATIC IMPORTED)
    set_target_properties(Freetype::Freetype PROPERTIES IMPORTED_LOCATION ${FREETYPE_LIBRARIES})
    target_include_directories(Freetype::Freetype INTERFACE ${FREETYPE_INCLUDE_DIRS})
endif()
