//-----------------------------------------------------------------------------
// File: InputDialog.cpp
//
// Desc: The dialog that changes the input mappings
//
// DirectInput had a dialog for this, but Windows Vista and later versions
// do not have it. This dialog replaces it.
//-----------------------------------------------------------------------------
#define STRICT
#include <windows.h>
#include <tchar.h>
#include <commctrl.h>
#include "resource.h"
#include "InputDialog.h"

static void InitActionList(HWND hDlg)
{
	HWND hList = GetDlgItem(hDlg, IDC_INPUTMAP_ACTIONS);
	ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT);

	RECT rc;
	GetClientRect(hList, &rc);
	const int cxAction = (rc.right - rc.left) / 2;

	LVCOLUMN col;
	ZeroMemory(&col, sizeof(col));
	col.mask = LVCF_TEXT | LVCF_WIDTH;
	col.pszText = (LPTSTR)TEXT("Action");
	col.cx = cxAction;
	ListView_InsertColumn(hList, 0, &col);

	// The second column uses the remaining width, so that no horizontal scroll bar shows.
	col.pszText = (LPTSTR)TEXT("Control");
	col.cx = (rc.right - rc.left) - cxAction - GetSystemMetrics(SM_CXVSCROLL);
	ListView_InsertColumn(hList, 1, &col);
}

static INT_PTR CALLBACK InputDialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	case WM_INITDIALOG:
		InitActionList(hDlg);
		return TRUE;

	case WM_COMMAND:
		switch (LOWORD(wParam)) {
		case IDOK:
		case IDCANCEL:
			EndDialog(hDlg, LOWORD(wParam));
			return TRUE;
		}
		break;
	}
	return FALSE;
}

void InputDialog_Show(HWND hWndParent)
{
	INITCOMMONCONTROLSEX icc;
	icc.dwSize = sizeof(icc);
	icc.dwICC = ICC_LISTVIEW_CLASSES;
	InitCommonControlsEx(&icc);

	DialogBoxParam(GetModuleHandle(NULL), MAKEINTRESOURCE(IDD_INPUTMAP), hWndParent, InputDialogProc, 0);
}
