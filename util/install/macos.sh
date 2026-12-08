#!/usr/bin/env bash

_qmk_install_prepare() {
    echo "Checking Homebrew installation"

    if ! brew --version >/dev/null 2>&1; then
        echo "Error! Homebrew is broken or not installed."
        echo "Please run \`brew doctor\` or follow the installation instructions at https://brew.sh/, then re-run this script."
        return 1
    fi

    # Conflicts with arm-none-eabi toolchain from osx-cross
    brew uninstall --ignore-dependencies --cask gcc-arm-embedded >/dev/null 2>&1
    brew uninstall --ignore-dependencies homebrew/core/arm-none-eabi-gcc >/dev/null 2>&1
    brew uninstall --ignore-dependencies homebrew/core/arm-none-eabi-binutils >/dev/null 2>&1
    brew uninstall --ignore-dependencies osx-cross/arm/arm-gcc-bin@8 >/dev/null 2>&1

    brew update && brew upgrade --formulae
}

_qmk_install() {
    echo "Installing dependencies"

    # All macOS & Python dependencies are managed in the Homebrew package:
    #   https://github.com/qmk/homebrew-qmk
    # (it still depends on the GCC 8 toolchains, which stay installed but unlinked)
    brew install qmk/qmk/qmk

    if [ "$(uname -m)" = "arm64" ]; then
        # GCC 15 toolchains: Arm GNU Toolchain 15.2.rel1 (prebuilt, Apple Silicon only,
        # includes its own binutils) and avr-gcc 15.x
        brew install osx-cross/arm/arm-gcc-bin@15 osx-cross/avr/avr-gcc@15

        # Keg-only, so need to be manually linked; unlink the GCC 8 ones first
        brew unlink avr-gcc@8 arm-none-eabi-gcc@8 arm-none-eabi-binutils >/dev/null 2>&1
        brew link --force avr-gcc@15
        brew link --force arm-gcc-bin@15
    else
        # Intel Macs: no prebuilt Arm GCC 15 in osx-cross, keep the GCC 8 toolchains
        brew link --force avr-gcc@8
        brew link --force arm-none-eabi-binutils
        brew link --force arm-none-eabi-gcc@8
    fi
}
