#ifndef WII_TEST_MESSAGES_STUB_H
#define WII_TEST_MESSAGES_STUB_H

/* Minimal Messages.h surface for the PCSave host-test section. */
class CMessages
{
public:
	static void InsertNumberInString(wchar *src, int32 n1, int32 n2,
	                                 int32 n3, int32 n4, int32 n5,
	                                 int32 n6, wchar *dst);
};

#endif
