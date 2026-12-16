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
#include "InputMap.h"
#include "InputDialog.h"

struct InputDialogState
{
	CInputDeviceManager* pManager;
	LPCTSTR strSettingsFile;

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
		const DWORD dwOrdinal = pState->pManager->GetProductOrdinal(i);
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

// Get the device that the user selected in the device list.
// The function returns FALSE if the device list has no selection.
static BOOL GetSelectedDevice(HWND hDlg, InputDialogState* pState, DWORD* pdwIndex,
	LPDIRECTINPUTDEVICE8* ppdidDevice, DIDEVICEINSTANCE* pdidi)
{
	HWND hCombo = GetDlgItem(hDlg, IDC_INPUTMAP_DEVICE);
	const LRESULT sel = SendMessage(hCombo, CB_GETCURSEL, 0, 0);
	if (sel < 0)
		return FALSE;
	const DWORD dwIndex = (DWORD)SendMessage(hCombo, CB_GETITEMDATA, sel, 0);

	CInputDeviceManager::DeviceInfo* pDeviceInfos;
	DWORD dwNumDevices;
	if (FAILED(pState->pManager->GetDevices(&pDeviceInfos, &dwNumDevices)) || dwIndex >= dwNumDevices)
		return FALSE;

	ZeroMemory(pdidi, sizeof(*pdidi));
	pdidi->dwSize = sizeof(*pdidi);
	if (FAILED(pDeviceInfos[dwIndex].pdidDevice->GetDeviceInfo(pdidi)))
		return FALSE;

	*pdwIndex = dwIndex;
	*ppdidDevice = pDeviceInfos[dwIndex].pdidDevice;
	return TRUE;
}

static void FillActionList(HWND hDlg, InputDialogState* pState)
{
	HWND hList = GetDlgItem(hDlg, IDC_INPUTMAP_ACTIONS);
	ListView_DeleteAllItems(hList);

	DWORD dwIndex;
	LPDIRECTINPUTDEVICE8 pdidDevice;
	DIDEVICEINSTANCE didi;
	const BOOL bDevice = GetSelectedDevice(hDlg, pState, &dwIndex, &pdidDevice, &didi);
	EnableWindow(GetDlgItem(hDlg, IDC_INPUTMAP_RESET), bDevice);
	if (!bDevice)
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

// Remove the user mappings of the selected device from the settings file.
// Then apply the default mappings to the device.
static void ResetDevice(HWND hDlg, InputDialogState* pState)
{
	DWORD dwIndex;
	LPDIRECTINPUTDEVICE8 pdidDevice;
	DIDEVICEINSTANCE didi;
	if (!GetSelectedDevice(hDlg, pState, &dwIndex, &pdidDevice, &didi))
		return;

	TCHAR strMessage[MAX_PATH + 64];
	_sntprintf_s(strMessage, MAX_PATH + 64, _TRUNCATE,
		TEXT("Reset all controls for %s to the defaults?"), didi.tszInstanceName);
	if (MessageBox(hDlg, strMessage, TEXT("Configure Input"), MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	TCHAR strSection[80];
	InputMap_GetSection(&didi, pState->pManager->GetProductOrdinal(dwIndex), strSection, 80);
	WritePrivateProfileString(strSection, NULL, NULL, pState->strSettingsFile);

	// Build the action maps again and set them on the devices.
	// The devices stay in the device list, so the device list in the dialog stays correct.
	pState->pManager->SetActionFormat(pState->pManager->GetActionFormat(), FALSE);

	FillActionList(hDlg, pState);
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

		case IDC_INPUTMAP_RESET:
			if (pState)
				ResetDevice(hDlg, pState);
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

void InputDialog_Show(HWND hWndParent, CInputDeviceManager* pManager, LPCTSTR strSettingsFile)
{
	if (!pManager || !strSettingsFile)
		return;

	INITCOMMONCONTROLSEX icc;
	icc.dwSize = sizeof(icc);
	icc.dwICC = ICC_LISTVIEW_CLASSES;
	InitCommonControlsEx(&icc);

	InputDialogState state;
	state.pManager = pManager;
	state.strSettingsFile = strSettingsFile;
	state.diaf = pManager->GetActionFormat();
	state.rgAction = new DIACTION[state.diaf.dwNumActions];
	state.diaf.rgoAction = state.rgAction;

	DialogBoxParam(GetModuleHandle(NULL), MAKEINTRESOURCE(IDD_INPUTMAP), hWndParent, InputDialogProc, (LPARAM)&state);

	delete[] state.rgAction;
}
