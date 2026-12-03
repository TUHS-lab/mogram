# Mogram: on Windows, link tinyasr as a DLL to keep its panic and allocation
# handlers separate from the Rust runtime in tdesktop_rust.

if (WIN32)
    file(REAL_PATH "${CMAKE_SOURCE_DIR}/../ThirdParty/rust" tinyasr_rust)
    find_program(MOGRAM_CARGO cargo PATHS "${tinyasr_rust}/cargo/bin" NO_DEFAULT_PATH)
endif()
find_program(MOGRAM_CARGO cargo)
if (NOT MOGRAM_CARGO)
    message(FATAL_ERROR "cargo is required to build the bundled tinyasr library")
endif()

set(tinyasr_source ${CMAKE_CURRENT_LIST_DIR}/../ThirdParty/tinyasr)
set(tinyasr_build ${CMAKE_CURRENT_BINARY_DIR}/tinyasr)
set(tinyasr_cargo ${MOGRAM_CARGO})
set(tinyasr_mode build)
set(tinyasr_library ${tinyasr_build}/release/libtinyasr.a)
if (WIN32)
    if (build_winarm)
        set(tinyasr_target aarch64-pc-windows-msvc)
    elseif (build_win64)
        set(tinyasr_target x86_64-win7-windows-msvc)
    else()
        set(tinyasr_target i686-win7-windows-msvc)
    endif()
    set(tinyasr_mode rustc --lib --crate-type cdylib --target ${tinyasr_target}
        -Z build-std=core,alloc
        --config "target.${tinyasr_target}.rustflags=['-C','target-feature=+crt-static']")
    set(tinyasr_rust_env RUSTC_BOOTSTRAP=1)
    get_filename_component(tinyasr_cargo_bin "${MOGRAM_CARGO}" DIRECTORY)
    if (tinyasr_cargo_bin STREQUAL "${tinyasr_rust}/cargo/bin")
        # The prepared rustup toolchain includes rust-src for rebuilding core and alloc.
        list(APPEND tinyasr_rust_env
            "RUSTUP_HOME=${tinyasr_rust}/rustup"
            "CARGO_HOME=${tinyasr_rust}/cargo")
    endif()
    set(tinyasr_cargo ${CMAKE_COMMAND} -E env ${tinyasr_rust_env} ${MOGRAM_CARGO})
    set(tinyasr_runtime ${tinyasr_build}/${tinyasr_target}/release/tinyasr.dll)
    set(tinyasr_library ${tinyasr_runtime}.lib)
endif()

add_custom_command(
OUTPUT ${tinyasr_library} ${tinyasr_runtime}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${tinyasr_build}
    COMMAND ${tinyasr_cargo} ${tinyasr_mode} --release --no-default-features --features c-api
        --manifest-path ${tinyasr_source}/Cargo.toml
        --target-dir ${tinyasr_build}
    DEPENDS
        ${tinyasr_source}/Cargo.toml
        ${tinyasr_source}/src/compat.rs
        ${tinyasr_source}/src/fbank.rs
        ${tinyasr_source}/src/ffi.rs
        ${tinyasr_source}/src/file.rs
        ${tinyasr_source}/src/kernels.rs
        ${tinyasr_source}/src/lib.rs
        ${tinyasr_source}/src/model.rs
        ${tinyasr_source}/src/no_std_runtime.rs
        ${tinyasr_source}/src/onnx.rs
        ${tinyasr_source}/src/par.rs
        ${tinyasr_source}/src/session.rs
        ${tinyasr_source}/src/text.rs
        ${tinyasr_source}/src/vad.rs
    VERBATIM
    COMMENT "Building bundled tinyasr"
)

add_custom_target(mogram_tinyasr DEPENDS ${tinyasr_library} ${tinyasr_runtime})

if (WIN32)
    add_library(mogram_tinyasr_lib SHARED IMPORTED GLOBAL)
    set_target_properties(mogram_tinyasr_lib PROPERTIES
        IMPORTED_LOCATION ${tinyasr_runtime}
        IMPORTED_IMPLIB ${tinyasr_library}
    )
    set_property(TARGET Telegram APPEND PROPERTY LINK_DEPENDS ${tinyasr_runtime})
    add_custom_command(TARGET Telegram POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${tinyasr_runtime}
            $<TARGET_FILE_DIR:Telegram>/tinyasr.dll
        VERBATIM
    )
else()
    add_library(mogram_tinyasr_lib STATIC IMPORTED GLOBAL)
    set_target_properties(mogram_tinyasr_lib PROPERTIES
        IMPORTED_LOCATION ${tinyasr_library}
    )
endif()
add_dependencies(mogram_tinyasr_lib mogram_tinyasr)

add_library(mogram::tinyasr INTERFACE IMPORTED GLOBAL)
target_include_directories(mogram::tinyasr INTERFACE ${tinyasr_source}/include)
target_link_libraries(mogram::tinyasr INTERFACE mogram_tinyasr_lib)
if (UNIX AND NOT APPLE)
    target_link_libraries(mogram::tinyasr INTERFACE dl pthread m)
endif()
