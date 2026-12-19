project(
    'libsignaletic',
    'c',
    default_options: ['c_std=c99']
)
project_description = 'A very portable music signal processing library.'

headers = include_directories('include', 'vendor'/'tlsf')

source_files = [
    'vendor'/'tlsf'/'tlsf.c',
    'src'/'libsignaletic.c'
]

test_files = [
    'tests'/'util'/'buffer-test-utils.c',
    'tests'/'util'/'oversampling-test-utils.c',
    'tests'/'test-libsignaletic.c'
]

# libsignaletic
libsig_library = static_library(
    meson.project_name(),
    source_files,
    include_directories: headers,
    link_args: '-lm'
)

libsignaletic_dep = declare_dependency(
    include_directories: headers,
    link_with: libsig_library
)

# Meson only seems to produce .wasm and .js files for executables
if host_machine.system() == 'emscripten'
    # Compile as C++ when using WebIDL.
    add_languages('cpp')

    executable(
        'libsignaletic',
        [
            'wasm'/'bindings'/'src'/'libsignaletic-web-wrapper.cpp'
        ],
        dependencies: [libsignaletic_dep],
        link_args: [
            '--no-entry',
            '--post-js', '..'/'bindings'/'libsignaletic-web-bindings.js'
        ]
    )

    executable(
        'libsignaletic-worklet',
        [
            'wasm'/'bindings'/'src'/'libsignaletic-web-wrapper.cpp'
        ],
        dependencies: [libsignaletic_dep],
        link_args: [
            '--no-entry',
            '-s', 'ENVIRONMENT=shell',
            '-s', 'WASM_ASYNC_COMPILATION=0',
            '--post-js', '..'/'bindings'/'libsignaletic-web-bindings.js'
        ]
    )

    executable(
        'wasm-oscillator-example',
        [
            'wasm'/'bindings'/'src'/'libsignaletic-web-wrapper.cpp'
        ],
        dependencies: [libsignaletic_dep],
        link_args: [
            '--no-entry',
            '-s', 'ENVIRONMENT=shell',
            '-s', 'WASM_ASYNC_COMPILATION=0',
            '--post-js', '..'/'bindings'/'libsignaletic-web-bindings.js',
            '--post-js', '..'/'..'/'..'/'hosts'/'web'/'examples'/'oscillator'/'signaletic-oscillator-worklet.js'
        ]
    )
endif

# Examples
executable(
    'libsignaletic-console-example',
    'examples'/'console'/'src'/'print-sine.c',
    dependencies: [libsignaletic_dep],
    link_args: '-lm'
)

# Tests
unity_dir = 'tests'/'vendor'/'unity'

unity_dep = declare_dependency(
    include_directories: include_directories(
        unity_dir/'src'
    ),
    link_with: static_library(
        'unity',
        sources: files(unity_dir/'src'/'unity.c')
    )
)

test('all_tests',
    executable(
        'run_tests',
        files(test_files),
        include_directories: 'tests'/'util'/'include',
        dependencies: [libsignaletic_dep, unity_dep],
        install: false,
        link_args: '-lm'
    )
)

# The oversampling table generator, tests, and the native runner for the
# on-device tests.
#
# Excluded on Windows because:
# 1. the generator tests use C99 complex arithmetic not supported by MSVC
# 2. the generator tests compare tables exactly, which depends on the
# platform's math library.
# 3. the runner times blocks with clock(), which has 1 ms resolution on Windows.
if not ['emscripten', 'windows'].contains(host_machine.system())
    oversampling_design_dep = declare_dependency(
        include_directories: include_directories('tools'/'include'),
        link_with: static_library(
            'oversampling-design',
            'tools'/'src'/'oversampling-design.c',
            include_directories: 'tools'/'include',
            dependencies: [libsignaletic_dep]
        ),
        dependencies: [libsignaletic_dep]
    )

    executable(
        'generate-oversampling-tables',
        'tools'/'src'/'generate-oversampling-tables.c',
        dependencies: [oversampling_design_dep],
        link_args: '-lm'
    )

    # Compile Unity Unity with double support.
    unity_double_dep = declare_dependency(
        compile_args: '-DUNITY_INCLUDE_DOUBLE',
        include_directories: include_directories(
            unity_dir/'src'
        ),
        link_with: static_library(
            'unity-double',
            sources: files(unity_dir/'src'/'unity.c'),
            c_args: '-DUNITY_INCLUDE_DOUBLE'
        )
    )

    test('oversampling_design_tests',
        executable(
            'run_oversampling_design_tests',
            'tests'/'test-oversampling-design.c',
            dependencies: [oversampling_design_dep, unity_double_dep],
            install: false,
            link_args: '-lm'
        )
    )

    test('on_device_oversampling_tests',
        executable(
            'run_on_device_oversampling_tests',
            [
                'tests'/'util'/'oversampling-test-utils.c',
                'tests'/'on-device'/'test-oversampling-on-device.c',
                'tests'/'on-device'/'native'/'main.c'
            ],
            include_directories: [
                'tests'/'util'/'include',
                'tests'/'on-device'/'include'
            ],
            dependencies: [libsignaletic_dep, unity_dep],
            install: false,
            link_args: '-lm'
        )
    )
endif
