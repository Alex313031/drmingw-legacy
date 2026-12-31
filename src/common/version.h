#include <windows.h>
#include <ntverp.h>

#undef VER_COMPANYNAME_STR
#undef VER_PRODUCTNAME_STR
#undef VER_PRODUCTVERSION
#undef VER_PRODUCTVERSION_STR
#undef VER_DEBUG
#undef VER_PRIVATE

#define VER_COMPANYNAME_STR      "Jose Fonseca"
#define VER_LEGALCOPYRIGHT_YEARS "2002-2026"
#define VER_LEGALCOPYRIGHT_STR   "Copyright " VER_LEGALCOPYRIGHT_YEARS " " VER_COMPANYNAME_STR
#define VER_PRODUCTNAME_STR      "Dr. Mingw"

#include "package_version.h"

#define VER_PRODUCTVERSION PACKAGE_VERSION_MAJOR, PACKAGE_VERSION_MINOR, PACKAGE_VERSION_PATCH, 0
#define VER_PRODUCTVERSION_STR PACKAGE_VERSION

// ntverp.h marks all but Microsoft's official builds as private builds
#define VER_PRIVATE 0

// CMake defines NDEBUG for the resource compiler too (see the top-level
// CMakeLists.txt)
#ifdef NDEBUG
#define VER_DEBUG 0
#else
#define VER_DEBUG VS_FF_DEBUG
#endif

#define VER_FILESUBTYPE VFT2_UNKNOWN

#include <common.ver>
