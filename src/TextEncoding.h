//-----------------------------------------------------------------------------
// File: TextEncoding.h
//
// Desc: Convert text between Shift-JIS and the code page of the process
//
// Model data, scripts, replay logs and network messages contain Shift-JIS text.
// Paths and settings use the code page of the process. Rigid.manifest sets this
// code page to UTF-8. Old Windows versions use the system code page.
//
// The output size includes the null character. If the output buffer is too
// small, the functions remove characters from the end of the text.
//-----------------------------------------------------------------------------
#ifndef TEXTENCODING_H
#define TEXTENCODING_H
#include <windows.h>

void TextEncoding_ShiftJISToWide(const char* strSource, WCHAR* wstrDest, int cchDest);
void TextEncoding_WideToShiftJIS(const WCHAR* wstrSource, char* strDest, int cbDest);
void TextEncoding_ShiftJISToSystem(const char* strSource, char* strDest, int cbDest);
void TextEncoding_SystemToShiftJIS(const char* strSource, char* strDest, int cbDest);

// Show Shift-JIS text in a dialog control.
void TextEncoding_SetDlgItemText(HWND hDlg, int nControl, const char* strText);

// Get the text of a dialog control as Shift-JIS.
void TextEncoding_GetDlgItemText(HWND hDlg, int nControl, char* strText, int cbText);

#endif
