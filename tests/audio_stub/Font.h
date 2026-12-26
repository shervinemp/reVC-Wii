#ifndef WII_TEST_FONT_STUB_H
#define WII_TEST_FONT_STUB_H

/* Minimal Font.h surface for the PCSave host-test section. */
void AsciiToUnicode(const char *src, wchar *dst);
char *UnicodeToAsciiForSaveLoad(wchar *src);

#endif
