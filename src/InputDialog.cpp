//-----------------------------------------------------------------------------
// File: InputDialog.cpp
//
// Desc: The dialog that changes the input mappings
//
// DirectInput had a dialog for this, but Windows Vista and later versions
// do not have it. This dialog replaces it.
//-----------------------------------------------------------------------------
#define STRICT
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <tchar.h>
#include <stdio.h>
#include <commctrl.h>
#include "resource.h"
#include "diutil.h"
#include "InputDialog.h"

struct InputDialogState
{
	CInputDeviceManager* pManager;

	// The dialog builds the action maps in this copy of the action format.
	// The copy has its own actions, so the devices do not change.
	DIACTIONFORMAT diaf;
	DIACTION* rgAction;
};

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

static void FillDeviceList(HWND hDlg, InputDialogState* pState)
{
	HWND hCombo = GetDlgItem(hDlg, IDC_INPUTMAP_DEVICE);

	CInputDeviceManager::DeviceInfo* pDeviceInfos;
	DWORD dwNumDevices;
	if (FAILED(pState->pManager->GetDevices(&pDeviceInfos, &dwNumDevices)))
		return;

	for (DWORD i = 0; i < dwNumDevices; i++) {
		DIDEVICEINSTANCE didi;
		ZeroMemory(&didi, sizeof(didi));
		didi.dwSize = sizeof(didi);
		if (FAILED(pDeviceInfos[i].pdidDevice->GetDeviceInfo(&didi)))
			continue;

		// Two devices of the same product have the same name.
		// Add a number to the name of the second device and the devices after it.
		DWORD dwOrdinal = 1;
		for (DWORD j = 0; j < i; j++) {
			DIDEVICEINSTANCE other;
			ZeroMemory(&other, sizeof(other));
			other.dwSize = sizeof(other);
			if (SUCCEEDED(pDeviceInfos[j].pdidDevice->GetDeviceInfo(&other)) &&
				IsEqualGUID(other.guidProduct, didi.guidProduct))
				dwOrdinal++;
		}

		TCHAR strName[MAX_PATH + 16];
		if (dwOrdinal > 1)
			_sntprintf_s(strName, MAX_PATH + 16, _TRUNCATE, TEXT("%s (%lu)"), didi.tszInstanceName, dwOrdinal);
		else
			_sntprintf_s(strName, MAX_PATH + 16, _TRUNCATE, TEXT("%s"), didi.tszInstanceName);

		const LRESULT item = SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)strName);
		if (item >= 0)
			SendMessage(hCombo, CB_SETITEMDATA, item, (LPARAM)i);
	}

	SendMessage(hCombo, CB_SETCURSEL, 0, 0);
}

static void FillActionList(HWND hDlg, InputDialogState* pState)
{
	HWND hList = GetDlgItem(hDlg, IDC_INPUTMAP_ACTIONS);
	ListView_DeleteAllItems(hList);

	HWND hCombo = GetDlgItem(hDlg, IDC_INPUTMAP_DEVICE);
	const LRESULT sel = SendMessage(hCombo, CB_GETCURSEL, 0, 0);
	if (sel < 0)
		return;
	const DWORD dwIndex = (DWORD)SendMessage(hCombo, CB_GETITEMDATA, sel, 0);

	CInputDeviceManager::DeviceInfo* pDeviceInfos;
	DWORD dwNumDevices;
	if (FAILED(pState->pManager->GetDevices(&pDeviceInfos, &dwNumDevices)) || dwIndex >= dwNumDevices)
		return;
	LPDIRECTINPUTDEVICE8 pdidDevice = pDeviceInfos[dwIndex].pdidDevice;

	DIDEVICEINSTANCE didi;
	ZeroMemory(&didi, sizeof(didi));
	didi.dwSize = sizeof(didi);
	if (FAILED(pdidDevice->GetDeviceInfo(&didi)))
		return;

	// Start from the action format that the game uses.
	// Then build the action map in the same way as the game.
	const DIACTIONFORMAT& diafGame = pState->pManager->GetActionFormat();
	CopyMemory(pState->rgAction, diafGame.rgoAction, diafGame.dwNumActions * sizeof(DIACTION));
	const BOOL bBuilt = SUCCEEDED(pState->pManager->BuildActionMap(dwIndex, &pState->diaf));

	for (DWORD i = 0; i < pState->diaf.dwNumActions; i++) {
		const DIACTION* pAction = &pState->rgAction[i];

		LVITEM item;
		ZeroMemory(&item, sizeof(item));
		item.mask = LVIF_TEXT;
		item.iItem = (int)i;
		item.pszText = (LPTSTR)pAction->lptszActionName;
		const int iItem = ListView_InsertItem(hList, &item);
		if (iItem < 0)
			continue;

		if (!bBuilt || pAction->dwHow == DIAH_UNMAPPED ||
			!IsEqualGUID(pAction->guidInstance, didi.guidInstance))
			continue;

		DIDEVICEOBJECTINSTANCE didoi;
		ZeroMemory(&didoi, sizeof(didoi));
		didoi.dwSize = sizeof(didoi);
		if (SUCCEEDED(pdidDevice->GetObjectInfo(&didoi, pAction->dwObjID, DIPH_BYID)))
			ListView_SetItemText(hList, iItem, 1, didoi.tszName);
	}
}

static INT_PTR CALLBACK InputDialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	InputDialogState* pState = (InputDialogState*)GetWindowLongPtr(hDlg, DWLP_USER);

	switch (msg) {
	case WM_INITDIALOG:
		pState = (InputDialogState*)lParam;
		SetWindowLongPtr(hDlg, DWLP_USER, (LONG_PTR)pState);
		InitActionList(hDlg);
		FillDeviceList(hDlg, pState);
		FillActionList(hDlg, pState);
		return TRUE;

	case WM_COMMAND:
		switch (LOWORD(wParam)) {
		case IDC_INPUTMAP_DEVICE:
			if (HIWORD(wParam) == CBN_SELCHANGE && pState)
				FillActionList(hDlg, pState);
			return TRUE;

		case IDOK:
		case IDCANCEL:
			EndDialog(hDlg, LOWORD(wParam));
			return TRUE;
		}
		break;
	}
	return FALSE;
}

void InputDialog_Show(HWND hWndParent, CInputDeviceManager* pManager)
{
	if (!pManager)
		return;

	INITCOMMONCONTROLSEX icc;
	icc.dwSize = sizeof(icc);
	icc.dwICC = ICC_LISTVIEW_CLASSES;
	InitCommonControlsEx(&icc);

	InputDialogState state;
	state.pManager = pManager;
	state.diaf = pManager->GetActionFormat();
	state.rgAction = new DIACTION[state.diaf.dwNumActions];
	state.diaf.rgoAction = state.rgAction;

	DialogBoxParam(GetModuleHandle(NULL), MAKEINTRESOURCE(IDD_INPUTMAP), hWndParent, InputDialogProc, (LPARAM)&state);

	delete[] state.rgAction;
}
