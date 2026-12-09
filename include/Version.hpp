#pragma once
// Version.hpp - declares the NETMUX_VERSION string macro.
//
// The canonical version string lives in VERSION.md (single source of truth, Section 4). CMake reads
// VERSION.md and injects the value as the NETMUX_VERSION compile definition (target_compile_definitions
// on NetMuxLib), so a real build always reports the actual version. This header only supplies a
// fallback for contexts compiled WITHOUT that definition (some IDE / language-server setups), so the
// macro is always declared and `"v" NETMUX_VERSION` always compiles. When CMake defines it, the
// #ifndef below is skipped and the real version wins - the fallback never masks a real build's value.
#ifndef NETMUX_VERSION
#define NETMUX_VERSION "dev"
#endif
