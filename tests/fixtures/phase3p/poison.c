/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
__declspec(dllexport) int WINAPI PoisonMarker(void) { return 1; }
