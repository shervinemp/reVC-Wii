#ifndef WII_TEST_TEXT_STUB_H
#define WII_TEST_TEXT_STUB_H

/* Minimal Text.h surface for the PCSave host-test section. */
class CText
{
public:
	wchar *Get(const char *key);
};

extern CText TheText;

#endif
