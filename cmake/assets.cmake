# cicada_assets(<out_dir>): embeds fonts, the world mask, shaders and icons as C arrays <symbol>[] / <symbol>_size
# (NUL-terminated, size excludes the NUL) and sets CICADA_ASSET_SOURCES in the caller's scope.
set(CICADA_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)

function(cicada_embed out symbol file)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${file})
  file(READ ${file} hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
  file(WRITE ${out}.tmp "const unsigned char ${symbol}[] = {${bytes}0x00};\nconst int ${symbol}_size = sizeof(${symbol}) - 1;\n")
  configure_file(${out}.tmp ${out} COPYONLY)
endfunction()

function(cicada_assets gen)
  set(A ${CICADA_ROOT}/assets)
  set(srcs "")
  foreach(pair "a_inter_regular|Inter-Regular.ttf" "a_inter_semibold|Inter-SemiBold.ttf"
               "a_mono_light|JetBrainsMono-Light.ttf" "a_worldmask|worldmask.bin"
               "a_sh_aurora|shaders/aurora.fs" "a_sh_dial|shaders/dial.fs" "a_sh_ring|shaders/ring.fs"
               "a_sh_map|shaders/map.fs")
    string(REPLACE "|" ";" kv "${pair}")
    list(GET kv 0 sym)
    list(GET kv 1 path)
    cicada_embed(${gen}/${sym}.c ${sym} ${A}/${path})
    list(APPEND srcs ${gen}/${sym}.c)
  endforeach()
  foreach(name clock earth hourglass timer bell plus x play pause rotate-ccw flag trash-2 check minus chevron-left
               chevron-right sun moon alarm-clock settings external-link)
    string(MAKE_C_IDENTIFIER ${name} id)
    cicada_embed(${gen}/a_icon_${id}.c a_icon_${id} ${A}/icons/${name}.svg)
    list(APPEND srcs ${gen}/a_icon_${id}.c)
  endforeach()
  set(CICADA_ASSET_SOURCES ${srcs} PARENT_SCOPE)
endfunction()
