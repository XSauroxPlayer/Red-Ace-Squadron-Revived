#pragma once
#include <windows.h>
/* registry.c: the game's Software\SmallRockets keys kept in registry.ini in the game folder */
void registry_init(HMODULE game, const char *dir);
