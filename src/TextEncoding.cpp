//-----------------------------------------------------------------------------
// File: TextEncoding.cpp
//
// Desc: Convert text between Shift-JIS and the code page of the process
//-----------------------------------------------------------------------------
#define STRICT
#include <vector>
#include "TextEncoding.h"

#define CP_SHIFTJIS 932

static std::vector<WCHAR> ToWide(UINT codePage, const char* strSource)
{
	const int cch = strSource ? MultiByteToWideChar(codePage, 0, strSource, -1, NULL, 0) : 0;
	std::vector<WCHAR> wide(cch > 0 ? cch : 1, L'\0');
	if (cch > 0) MultiByteToWideChar(codePage, 0, strSource, -1, wide.data(), cch);
	return wide;
}

static void FromWide(UINT codePage, const WCHAR* wstrSource, char* strDest, int cbDest)
{
	int cch = lstrlenW(wstrSource);
	int cb = 0;
	while (cch > 0) {
		cb = WideCharToMultiByte(codePage, 0, wstrSource, cch, NULL, 0, NULL, NULL);
		if (cb < cbDest) break;
		// Do not keep half of a surrogate pair.
		cch--;
		if (cch > 0 && IS_HIGH_SURROGATE(wstrSource[cch - 1])) cch--;
	}
	if (cch > 0) cb = WideCharToMultiByte(codePage, 0, wstrSource, cch, strDest, cbDest, NULL, NULL);
	else cb = 0;
	strDest[cb] = '\0';
}

void TextEncoding_ShiftJISToWide(const char* strSource, WCHAR* wstrDest, int cchDest)
{
	lstrcpynW(wstrDest, ToWide(CP_SHIFTJIS, strSource).data(), cchDest);
}

void TextEncoding_WideToShiftJIS(const WCHAR* wstrSource, char* strDest, int cbDest)
{
	FromWide(CP_SHIFTJIS, wstrSource, strDest, cbDest);
}

void TextEncoding_ShiftJISToSystem(const char* strSource, char* strDest, int cbDest)
{
	FromWide(CP_ACP, ToWide(CP_SHIFTJIS, strSource).data(), strDest, cbDest);
}

void TextEncoding_SystemToShiftJIS(const char* strSource, char* strDest, int cbDest)
{
	FromWide(CP_SHIFTJIS, ToWide(CP_ACP, strSource).data(), strDest, cbDest);
}

void TextEncoding_SetDlgItemText(HWND hDlg, int nControl, const char* strText)
{
	SetDlgItemTextW(hDlg, nControl, ToWide(CP_SHIFTJIS, strText).data());
}

void TextEncoding_GetDlgItemText(HWND hDlg, int nControl, char* strText, int cbText)
{
	std::vector<WCHAR> wide(cbText, L'\0');
	GetDlgItemTextW(hDlg, nControl, wide.data(), cbText);
	FromWide(CP_SHIFTJIS, wide.data(), strText, cbText);
}
