#define WITHWINDOWS
#include "common.h"
#include "crossplatform.h"

#include "FileMgr.h"
#include "Font.h"
#ifdef MORE_LANGUAGES
#include "Game.h"
#endif
#include "GenericGameStorage.h"
#include "Messages.h"
#include "PCSave.h"
#include "Text.h"

#include "WiiTrace.h"

const char* _psGetUserFilesFolder();

C_PcSave PcSaveHelper;

void
C_PcSave::SetSaveDirectory(const char *path)
{
#if defined ANDROID
	sprintf(DefaultPCSaveFileName, "%s/%s", path, "GTAVCsf");
    debug("SetSaveDirectory: %s", DefaultPCSaveFileName);
#elif defined NINTENDO_WII
	// The same separator CFileMgr already builds its own paths with on this
	// platform, and the one the device prefix in front of it needs: the path
	// starts sd:/ or usb:/, and mixing the two halves reads badly in a log even
	// where the filesystem would have accepted it.
	sprintf(DefaultPCSaveFileName, "%s/%s", path, "GTAVCsf");
	WiiTraceReport("[SAVEDEBUG] SetSaveDirectory path=%s\n", path);
#else
    sprintf(DefaultPCSaveFileName, "%s\\%s", path, "GTAVCsf");
#endif
}

static bool
DeleteSaveFile(const char *name)
{
#ifdef _WIN32
	return DeleteFile(name) != 0;
#else
	return DeleteFile(name) == 0;
#endif
}

bool
C_PcSave::DeleteSlot(int32 slot)
{
#ifdef FIX_BUGS
	char FileName[MAX_PATH];
#else
	char FileName[200];
#endif

	PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
	sprintf(FileName, "%s%i.b", DefaultPCSaveFileName, slot + 1);
	if (!DeleteSaveFile(FileName)) {
		PcSaveHelper.nErrorCode = SAVESTATUS_DELETEFAILED8;
		return false;
	}
	SlotSaveDate[slot][0] = '\0';
	return true;
}

int8
C_PcSave::SaveSlot(int32 slot)
{
	MakeValidSaveName(slot);
	PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
	_psGetUserFilesFolder();
	int file = CFileMgr::OpenFile(ValidSaveName, "wb");
	WiiTraceReport("[SAVEDEBUG] SaveSlot slot=%d name=%s handle=%d errno=%d\n", slot, ValidSaveName, file, errno);
	if (file != 0) {
#ifdef MISSION_REPLAY
		if (!IsQuickSave)
#endif
			DoGameSpecificStuffBeforeSave();
		bool saved = GenericSave(file);
		int closeResult = CFileMgr::CloseFile(file);
		if (!saved)
			return 2;
		if (closeResult != 0) {
			nErrorCode = SAVESTATUS_ERR_SAVE_CLOSE;
			return 2;
		}
		return 0;
	}
	PcSaveHelper.nErrorCode = SAVESTATUS_ERR_SAVE_CREATE;
	return 2;
}

bool
C_PcSave::PcClassSaveRoutine(int32 file, uint8 *data, uint32 size)
{
	uint32 paddedSize = align4bytes(size);
	if (CFileMgr::Write(file, (const char*)&size, sizeof(size)) != sizeof(size) ||
	    CFileMgr::GetErrorReadWrite(file)) {
		nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
		strncpy(SaveFileNameJustSaved, ValidSaveName, sizeof(ValidSaveName) - 1);
		return false;
	}

	size_t dataWritten = CFileMgr::Write(file, (const char*)data, paddedSize);
	CheckSum += (uint8) size;
	CheckSum += (uint8) (size >> 8);
	CheckSum += (uint8) (size >> 16);
	CheckSum += (uint8) (size >> 24);
	for (uint32 i = 0; i < paddedSize; i++) {
		CheckSum += *data++;
	}
	if (dataWritten != paddedSize || CFileMgr::GetErrorReadWrite(file)) {
		nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
		strncpy(SaveFileNameJustSaved, ValidSaveName, sizeof(ValidSaveName) - 1);
		return false;
	}

	return true;
}

void
C_PcSave::PopulateSlotInfo()
{
	for (int i = 0; i < SAVE_SLOT_COUNT; i++) {
		Slots[i] = SLOT_EMPTY;
		SlotFileName[i][0] = '\0';
		SlotSaveDate[i][0] = '\0';
	}
	for (int i = 0; i < SAVE_SLOT_COUNT; i++) {
#ifdef FIX_BUGS
		char savename[MAX_PATH];
#else
		char savename[52];
#endif
		struct {
			int size;
			wchar FileName[24];
			SYSTEMTIME SaveDateTime;
		} header;
		sprintf(savename, "%s%i%s", DefaultPCSaveFileName, i + 1, ".b");
		int file = CFileMgr::OpenFile(savename, "rb");
#if CREATE_LOG >= 2
		WiiTraceReport("[SAVEDEBUG] Probe slot=%d name=%s handle=%d errno=%d\n", i, savename, file, errno);
#endif
		if (file != 0) {
			memset(&header, 0, sizeof(header));
			size_t headerRead = CFileMgr::Read(file, (char*)&header, sizeof(header));
			if (headerRead != sizeof(header) || CFileMgr::GetErrorReadWrite(file)) {
				Slots[i] = SLOT_CORRUPTED;
			} else if (strncmp((char*)&header, TopLineEmptyFile, sizeof(TopLineEmptyFile)-1) != 0) {
				if (header.SaveDateTime.wMonth < 1 || header.SaveDateTime.wMonth > 12) {
					Slots[i] = SLOT_CORRUPTED;
				} else {
					Slots[i] = SLOT_OK;
					memcpy(SlotFileName[i], &header.FileName, sizeof(header.FileName));

					SlotFileName[i][24] = '\0';
				}
			}
			CFileMgr::CloseFile(file);
		}
		if (Slots[i] == SLOT_OK) {
			if (CheckDataNotCorrupt(i, savename)) {
#ifdef FIX_INCOMPATIBLE_SAVES
				if (!FixSave(i, GetSaveType(savename))) {
					CMessages::InsertNumberInString(TheText.Get("FEC_SLC"), i + 1, -1, -1, -1, -1, -1, SlotFileName[i]);
					Slots[i] = SLOT_CORRUPTED;
					continue;
				}
#endif
				SYSTEMTIME st;
				memcpy(&st, &header.SaveDateTime, sizeof(SYSTEMTIME));
				const char *month;
				switch (st.wMonth)
				{
				case 1: month = "JAN"; break;
				case 2: month = "FEB"; break;
				case 3: month = "MAR"; break;
				case 4: month = "APR"; break;
				case 5: month = "MAY"; break;
				case 6: month = "JUN"; break;
				case 7: month = "JUL"; break;
				case 8: month = "AUG"; break;
				case 9: month = "SEP"; break;
				case 10: month = "OCT"; break;
				case 11: month = "NOV"; break;
				case 12: month = "DEC"; break;
				default:
					Slots[i] = SLOT_CORRUPTED;
					continue;
				}
				char date[70];
#ifdef MORE_LANGUAGES
				if (CGame::japaneseGame)
					sprintf(date, "%02d %02d %04d %02d:%02d:%02d", st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute, st.wSecond);
				else
#endif // MORE_LANGUAGES
					sprintf(date, "%02d %s %04d %02d:%02d:%02d", st.wDay, UnicodeToAsciiForSaveLoad(TheText.Get(month)), st.wYear, st.wHour, st.wMinute, st.wSecond);
				AsciiToUnicode(date, SlotSaveDate[i]);

			} else {
				CMessages::InsertNumberInString(TheText.Get("FEC_SLC"), i + 1, -1, -1, -1, -1, -1, SlotFileName[i]);
				Slots[i] = SLOT_CORRUPTED;
			}
		}
	}
}
