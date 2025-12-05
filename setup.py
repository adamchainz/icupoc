import subprocess

from setuptools import Extension, setup


def get_icu_config():
    """Get ICU compilation flags using icu-config."""
    # Try to find icu-config in various locations
    icu_config_paths = [
        "icu-config",  # In PATH
        "/opt/homebrew/opt/icu4c/bin/icu-config",  # Homebrew Intel
        "/opt/homebrew/opt/icu4c@78/bin/icu-config",  # Homebrew ARM versioned
        "/opt/homebrew/opt/icu4c@76/bin/icu-config",
        "/opt/homebrew/opt/icu4c@74/bin/icu-config",
        "/usr/local/opt/icu4c/bin/icu-config",  # Older Homebrew
    ]

    # Find ICU using pkg-config as fallback
    def try_pkg_config():
        try:
            cflags = (
                subprocess.check_output(["pkg-config", "--cflags", "icu-i18n"])
                .decode()
                .strip()
                .split()
            )
            ldflags = (
                subprocess.check_output(["pkg-config", "--libs", "icu-i18n"])
                .decode()
                .strip()
                .split()
            )
            return cflags, ldflags
        except (subprocess.CalledProcessError, FileNotFoundError):
            return None, None

    # Try icu-config first
    for icu_config in icu_config_paths:
        try:
            cflags = (
                subprocess.check_output([icu_config, "--cppflags"])
                .decode()
                .strip()
                .split()
            )
            ldflags = (
                subprocess.check_output([icu_config, "--ldflags"])
                .decode()
                .strip()
                .split()
            )
            print(f"Found ICU using {icu_config}")
            return cflags, ldflags
        except (subprocess.CalledProcessError, FileNotFoundError):
            continue

    # Try pkg-config
    cflags, ldflags = try_pkg_config()
    if cflags and ldflags:
        print("Found ICU using pkg-config")
        return cflags, ldflags

    # Last resort: common system paths
    print("Warning: Could not find icu-config or pkg-config, using default paths")
    return ["-I/usr/local/include"], [
        "-L/usr/local/lib",
        "-licui18n",
        "-licuuc",
        "-licudata",
    ]


cflags, ldflags = get_icu_config()

# Separate include dirs and other flags
include_dirs = [flag[2:] for flag in cflags if flag.startswith("-I")]
extra_compile_args = [flag for flag in cflags if not flag.startswith("-I")]

# Separate library dirs, libraries, and other flags
library_dirs = [flag[2:] for flag in ldflags if flag.startswith("-L")]
libraries = [flag[2:] for flag in ldflags if flag.startswith("-l")]
extra_link_args = [
    flag for flag in ldflags if not flag.startswith("-L") and not flag.startswith("-l")
]
# Add C++17 standard (required for ICU C++ API)
extra_compile_args.append("-std=c++17")

_icu_extension = Extension(
    "icupoc._icupoc",
    sources=["src/icupoc/_icupoc.cpp"],
    include_dirs=include_dirs,
    library_dirs=library_dirs,
    libraries=libraries,
    extra_compile_args=extra_compile_args,
    extra_link_args=extra_link_args,
    language="c++",
)

setup(
    ext_modules=[_icu_extension],
)
