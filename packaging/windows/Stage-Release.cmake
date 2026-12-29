# Stage the locally compiled application and its Windows runtime.
cmake_minimum_required(VERSION 3.24)
get_filename_component(src "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
get_filename_component(root "${src}/.." ABSOLUTE)
set(deps "${root}/.build")
set(bin "${root}/b/bin")
set(out "${root}/Luma Native")
if(LUMA_DEPS)
    set(deps "${LUMA_DEPS}")
endif()
if(LUMA_BIN)
    set(bin "${LUMA_BIN}")
endif()
if(LUMA_STAGE)
    set(out "${deps}/Release-next")
endif()
if(LUMA_RELEASE_DIR)
    set(out "${LUMA_RELEASE_DIR}")
endif()
set(qt "${deps}/qt")
set(licenses "${out}/licenses")
file(MAKE_DIRECTORY "${out}" "${licenses}")
file(COPY "${bin}/Luma Chat.exe" "${bin}/support" DESTINATION "${out}")
if(EXISTS "${bin}/sqldrivers")
  file(COPY "${bin}/sqldrivers" DESTINATION "${out}")
endif()
file(GLOB runtime "${deps}/openssl/Library/bin/libssl*.dll"
    "${deps}/openssl/Library/bin/libcrypto*.dll"
    "${deps}/vpx/bin/*.dll" "${deps}/aom/Library/bin/aom.dll")
file(COPY ${runtime} DESTINATION "${out}")
set(ENV{PATH} "${qt}/bin;${out};$ENV{PATH}")
execute_process(
    COMMAND "${qt}/bin/windeployqt.exe" --release --no-compiler-runtime
            --no-translations --no-opengl-sw --force-openssl
            --dir "${out}" "${out}/Luma Chat.exe"
    WORKING_DIRECTORY "${out}"
    COMMAND_ERROR_IS_FATAL ANY)
foreach(plugin IN ITEMS platforms/qwindows imageformats/qwebp imageformats/qjpeg
        imageformats/qico imageformats/qgif imageformats/qsvg iconengines/qsvgicon
        tls/qopensslbackend tls/qschannelbackend sqldrivers/qsqlite)
    get_filename_component(folder "${plugin}" DIRECTORY)
    file(COPY "${qt}/plugins/${plugin}.dll" DESTINATION "${out}/${folder}")
endforeach()
file(COPY "${qt}/bin/Qt6Svg.dll" DESTINATION "${out}")
file(COPY "${src}/LICENSE" DESTINATION "${out}")
file(COPY "${bin}/licenses/" DESTINATION "${licenses}")
file(COPY "${src}/resources/licenses/" DESTINATION "${licenses}"
     PATTERN "ffmpeg-*" EXCLUDE)
file(COPY "${deps}/aom/info/licenses/" DESTINATION "${licenses}/aom")
file(COPY "${deps}/avif-src/LICENSE" DESTINATION "${licenses}/libavif")
file(COPY "${deps}/vpx/share/licenses/libwinpthread" DESTINATION "${licenses}")
file(COPY "${deps}/vpx/LICENSE.txt" "${deps}/vpx/PATENTS.txt" DESTINATION "${licenses}/vpx")
file(COPY "${deps}/webview2/LICENSE.txt" DESTINATION "${licenses}/webview2")
file(COPY "${deps}/webp/COPYING" DESTINATION "${licenses}/webp")
file(COPY "${deps}/yuv/LICENSE" DESTINATION "${licenses}/yuv")
file(COPY "${deps}/webm/LICENSE.TXT" DESTINATION "${licenses}/webm")
file(COPY "${src}/packaging/windows/About Luma.txt" DESTINATION "${out}")
message(STATUS "Staged ${out}/Luma Chat.exe")
