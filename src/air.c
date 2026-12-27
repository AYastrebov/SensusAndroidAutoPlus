/* air.c - see air.h: the memory that the app and its service share. */
#include "air.h"

air_share *g_air;
void air_open(void)
{
  HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, 0, 4 /* PAGE_READWRITE */, 0, sizeof(air_share), L"AAProdigy_air");
  air_share *a = h ? MapViewOfFile(h, 6 /* read and write */, 0, 0, sizeof(air_share)) : 0;
  if (!a) { LOGE("[air] no memory to share, error %u", GetLastError()); return; }
  if (a->made && a->made != AIR_MADE) { LOGE("[air] the other program is of another version"); return; }
  a->made = AIR_MADE;                                  /* all else is 0 in new memory */
  g_air = a;
}
int air_service(void) { return g_air && g_air->service_at && (int)(GetTickCount() - g_air->service_at) < 6000; }
