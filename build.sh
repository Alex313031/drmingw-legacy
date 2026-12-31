#!/bin/bash

# Copyright (c) 2026 Alex313031

# Abort on errors, unset variables, and failed pipes so a broken build can
# never silently fall through to zipping and exit 0.
set -euo pipefail

YEL='\033[1;33m' # Yellow
CYA='\033[1;96m' # Cyan
RED='\033[1;31m' # Red
GRE='\033[1;32m' # Green
c0='\033[0;00m'  # Reset Text
bold='\033[1;37m' # Bold Text
underline='\033[4m' # Underline Text

# Error handling
yell() { echo -e "$0: $*" >&2; }
die()  { yell "${RED}$* ${c0}"; exit 1; }
try() { "$@" || die "${RED}Failed $*"; }

SCRIPTNAME=$(basename "$0")
SCRIPTVER="1.0.0"

export HERE=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

# Intermediate CMake build trees, one per arch and build type
BUILDDIR=${HERE}/build
# Final binaries and zips
OUTDIR=${HERE}/out

JOB_COUNT=$(getconf _NPROCESSORS_ONLN)

WANT_ARCH=""
WANT_DEBUG=0
WANT_PACKAGE=0
VFLAG=()

show_help() {
  cat <<EOF
Usage:
  $SCRIPTNAME [options] <x86|x64>

A script to build Dr. Mingw on Linux for Windows XP and later, using MinGW.

Arguments:
  x86             Make a 32 bit build (Windows XP and later)
  x64             Make a 64 bit build (Windows XP x64/Server 2003 and later)

Options:
  -h, --help      Show this help
  --version       Show script version
  -c, --clean     Remove the build trees and out/
  -d, --debug     Make a debug build
  -p, --package   Zip up the build into out/
  -v, --verbose   Verbose build output

The build is installed into out/drmingw_<arch>[_debug]/, and with --package
zipped into out/drmingw_<arch>[_debug].zip

EOF

  exit 0
}

show_version() {
  printf "\n ${bold} %s Version %s \n\n" "$SCRIPTNAME" "$SCRIPTVER"
  exit 0
}

clean_out() {
  printf "${YEL}Cleaning build artifacts...${c0}\n"
  rm -rf "${VFLAG[@]}" "${BUILDDIR}/x86" "${BUILDDIR}/x86_debug" \
         "${BUILDDIR}/x64" "${BUILDDIR}/x64_debug" \
         "${OUTDIR}"
}

build_drmingw() {
  local cross="" processor=""
  if [ "$WANT_ARCH" == "x86" ]; then
    cross="i686-w64-mingw32"
    processor="x86"
  else
    cross="x86_64-w64-mingw32"
    processor="AMD64"
  fi

  local tool
  for tool in gcc g++ windres objdump; do
    command -v "$cross-$tool" >/dev/null || \
      die "$cross-$tool not found. Add your MinGW toolchain's bin/ to PATH"
  done
  for tool in cmake ninja python3; do
    command -v "$tool" >/dev/null || die "$tool not found"
  done

  [ -f "${HERE}/thirdparty/libdwarf/CMakeLists.txt" ] || \
    die "Submodules missing. Run: git submodule update --init --recursive"

  local name="drmingw_${WANT_ARCH}" build_type="Release" label=""
  if [ "$WANT_DEBUG" == "1" ]; then
    name+="_debug"
    build_type="Debug"
    label=" (Debug)"
  fi
  local builddir="${BUILDDIR}/${WANT_ARCH}"
  if [ "$WANT_DEBUG" == "1" ]; then builddir+="_debug"; fi
  local instdir="${OUTDIR}/${name}"

  printf "${GRE}Building Dr. Mingw for Windows ${WANT_ARCH} using MinGW${label}...${c0}\n"
  printf "${CYA}Configuring...${c0}\n"
  try cmake -S "${HERE}" -B "${builddir}" -G Ninja \
      -DCMAKE_SYSTEM_NAME=Windows \
      -DCMAKE_SYSTEM_PROCESSOR="${processor}" \
      -DCMAKE_C_COMPILER="$(command -v "$cross-gcc")" \
      -DCMAKE_CXX_COMPILER="$(command -v "$cross-g++")" \
      -DCMAKE_RC_COMPILER="$(command -v "$cross-windres")" \
      -DCMAKE_BUILD_TYPE="${build_type}" \
      -DCMAKE_INSTALL_PREFIX="${instdir}"

  printf "${CYA}Compiling...${c0}\n"
  try cmake --build "${builddir}" -j "$JOB_COUNT" "${VFLAG[@]}"

  # Start from an empty directory so a rebuild can't leave stale files
  # behind. Release builds are stripped; debug builds keep their symbols.
  printf "${CYA}Installing into ${instdir}...${c0}\n"
  rm -rf "${instdir}"
  if [ "$WANT_DEBUG" == "1" ]; then
    try cmake --install "${builddir}" "${VFLAG[@]}"
  else
    try cmake --install "${builddir}" --strip "${VFLAG[@]}"
  fi

  if [ "$WANT_PACKAGE" == "1" ]; then
    command -v zip >/dev/null || die "zip not found"
    printf "${GRE}Zipping up ${name}...${c0}\n"
    # cd into OUTDIR so the archive stores paths relative to it. Drop any
    # stale archive first so a rebuild can't leave old entries behind.
    rm -f "${OUTDIR}/${name}.zip"
    ( cd "${OUTDIR}" && zip -q -r "${name}.zip" "${name}" ) \
        || die "Failed to zip ${name}"
    printf "${GRE}Done! Zip at ${CYA}${OUTDIR}/${name}.zip ${c0}\n"
  else
    printf "${GRE}Done! Build at ${CYA}${instdir} ${c0}\n"
  fi
}

WANT_CLEAN=0

while [ $# -gt 0 ]; do
  case $1 in
    -h|--help)
        show_help
        ;;
    --version)
        show_version
        ;;
    -c|--clean)
        WANT_CLEAN=1
        ;;
    -v|--verbose)
        VFLAG=(-v)
        ;;
    -d|--debug)
        WANT_DEBUG=1
        ;;
    -p|--package)
        WANT_PACKAGE=1
        ;;
    x86|x64)
        [ -n "$WANT_ARCH" ] && [ "$WANT_ARCH" != "$1" ] && die "Cannot specify both x86 and x64"
        WANT_ARCH="$1"
        ;;
    -?*)
        die "Unknown option '$1'"
        ;;
    *)
        die "Unknown argument '$1' (use x86 or x64)"
  esac
  shift
done

if [ "$WANT_CLEAN" == "1" ]; then
  clean_out
  exit 0
fi

if [ -z "$WANT_ARCH" ]; then
  yell "${YEL}No architecture specified (use x86 or x64).${c0}\n"
  show_help
fi

build_drmingw

exit 0
