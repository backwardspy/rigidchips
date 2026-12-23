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
#include <stdlib.h>
#include <commctrl.h>
#include "resource.h"
#include "diutil.h"
#include "InputMap.h"
#include "InputDialog.h"

// The capture dialog reads the device at this interval, in milliseconds.
#define CAPTURE_TIMER_ID 1
#define CAPTURE_INTERVAL 15

// A relative axis must move this distance before the capture accepts it.
// One notch of a mouse wheel is 120.
#define CAPTURE_RELATIVE_DISTANCE 100

// An absolute axis must move this part of its range before the capture accepts it.
#define CAPTURE_ABSOLUTE_DIVISOR 4

// These bits identify a control on a device: the instance and the type.
// The bits above them are flags, for example DIDFT_FFACTUATOR.
#define CONTROL_ID_MASK 0x00FFFFFF

struct InputDialogState
{
	CInputDeviceManager* pManager;
	LPCTSTR strSettingsFile;

	// The dialog builds the action maps in this copy of the action format.
	// The copy has its own actions, so the devices do not change.
	DIACTIONFORMAT diaf;
	DIACTION* rgAction;
};

// The capture uses its own instance of the device, with its own data format.
// The data format has one DWORD for each control that fits the action.
struct CaptureState
{
	LPDIRECTINPUTDEVICE8 pdidDevice;
	BOOL bKeyboard;
	BOOL bRelative;
	TCHAR strPrompt[MAX_PATH + 160];

	DWORD dwNumControls;
	DWORD* rgdwType;
	LONG* rglRange;
	DWORD* rgdwData;
	DWORD* rgdwPrevious;

	// For an absolute axis, this is the first value.
	// For a relative axis, this is the total distance that the axis moved.
	LONG* rglReference;

	BOOL bStarted;
	BOOL bCaptured;
	DWORD dwCaptured;
};

struct EnumControlsState
{
	DWORD dwSemantic;
	DWORD dwCount;
	DWORD dwMax;
	DWORD* rgdwType;
};

static BOOL IsSameControl(DWORD dwTypeA, DWORD dwTypeB)
{
	return (dwTypeA & CONTROL_ID_MASK) == (dwTypeB & CONTROL_ID_MASK);
}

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

// Get the index of the action that the user selected in the action list.
// The function returns -1 if the action list has no selection.
static int GetSelectedAction(HWND hDlg)
{
	return ListView_GetNextItem(GetDlgItem(hDlg, IDC_INPUTMAP_ACTIONS), -1, LVNI_SELECTED);
}

static void UpdateButtons(HWND hDlg, InputDialogState* pState)
{
	DWORD dwIndex;
	LPDIRECTINPUTDEVICE8 pdidDevice;
	DIDEVICEINSTANCE didi;
	const BOOL bDevice = GetSelectedDevice(hDlg, pState, &dwIndex, &pdidDevice, &didi);
	const BOOL bAction = bDevice && GetSelectedAction(hDlg) >= 0;

	EnableWindow(GetDlgItem(hDlg, IDC_INPUTMAP_CHANGE), bAction);
	EnableWindow(GetDlgItem(hDlg, IDC_INPUTMAP_CLEAR), bAction);
	EnableWindow(GetDlgItem(hDlg, IDC_INPUTMAP_RESET), bDevice);
}

static void FillActionList(HWND hDlg, InputDialogState* pState)
{
	HWND hList = GetDlgItem(hDlg, IDC_INPUTMAP_ACTIONS);

	// Keep the selected action when the list fills again.
	const int iSelected = GetSelectedAction(hDlg);
	ListView_DeleteAllItems(hList);

	DWORD dwIndex;
	LPDIRECTINPUTDEVICE8 pdidDevice;
	DIDEVICEINSTANCE didi;
	if (!GetSelectedDevice(hDlg, pState, &dwIndex, &pdidDevice, &didi)) {
		UpdateButtons(hDlg, pState);
		return;
	}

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

	if (iSelected >= 0) {
		ListView_SetItemState(hList, iSelected, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		ListView_EnsureVisible(hList, iSelected, FALSE);
	}
	UpdateButtons(hDlg, pState);
}

// Build the action maps again and set them on the devices.
// The devices stay in the device list, so the device list in the dialog stays correct.
static void ApplyMappings(HWND hDlg, InputDialogState* pState)
{
	pState->pManager->SetActionFormat(pState->pManager->GetActionFormat(), FALSE);
	FillActionList(hDlg, pState);
}

// Write a control for an action of the selected device to the settings file, then apply it.
// If pdwType is NULL, the action gets no control.
static void SaveMapping(HWND hDlg, InputDialogState* pState, DWORD dwAction, const DWORD* pdwType)
{
	DWORD dwIndex;
	LPDIRECTINPUTDEVICE8 pdidDevice;
	DIDEVICEINSTANCE didi;
	if (!GetSelectedDevice(hDlg, pState, &dwIndex, &pdidDevice, &didi) || dwAction >= pState->diaf.dwNumActions)
		return;

	TCHAR strSection[80];
	InputMap_GetSection(&didi, pState->pManager->GetProductOrdinal(dwIndex), strSection, 80);

	TCHAR strValue[32];
	BOOL bWritten = TRUE;
	if (pdwType) {
		// Give each control to one action only.
		// Write "none" for the other actions that use this control now.
		// If the other actions keep their old values, the order of the actions decides the control.
		for (DWORD i = 0; i < pState->diaf.dwNumActions; i++) {
			const DIACTION* pOther = &pState->rgAction[i];
			if (i != dwAction && pOther->dwHow != DIAH_UNMAPPED &&
				IsEqualGUID(pOther->guidInstance, didi.guidInstance) && IsSameControl(pOther->dwObjID, *pdwType))
				bWritten &= WritePrivateProfileString(strSection, pOther->lptszActionName, TEXT("none"), pState->strSettingsFile);
		}
		_sntprintf_s(strValue, 32, _TRUNCATE, TEXT("0x%08lX"), *pdwType);
	}
	else
		_sntprintf_s(strValue, 32, _TRUNCATE, TEXT("none"));

	bWritten &= WritePrivateProfileString(strSection, pState->rgAction[dwAction].lptszActionName, strValue, pState->strSettingsFile);
	if (!bWritten) {
		TCHAR strMessage[MAX_PATH + 64];
		_sntprintf_s(strMessage, MAX_PATH + 64, _TRUNCATE,
			TEXT("Could not save the change to %s."), pState->strSettingsFile);
		MessageBox(hDlg, strMessage, TEXT("Configure Input"), MB_OK | MB_ICONWARNING);
	}

	ApplyMappings(hDlg, pState);
}

// Find a menu command that the key starts with no modifier key.
// The menu accelerators also operate when an action uses the key.
// The function returns FALSE if no accelerator uses the key.
static BOOL FindAccelerator(DWORD dwType, WORD* pwCommand)
{
	// DirectInput identifies the keys by scan code. The accelerators use virtual keys.
	// Scan codes from 0x80 have the extended prefix 0xE0.
	const UINT uScan = DIDFT_GETINSTANCE(dwType);
	const UINT uVirtualKey = MapVirtualKey(uScan >= 0x80 ? (0xE000 | (uScan & 0x7F)) : uScan, MAPVK_VSC_TO_VK_EX);
	if (uVirtualKey == 0)
		return FALSE;

	HACCEL hAccel = LoadAccelerators(GetModuleHandle(NULL), MAKEINTRESOURCE(IDR_MAIN_ACCEL));
	const int nAccel = hAccel ? CopyAcceleratorTable(hAccel, NULL, 0) : 0;
	if (nAccel <= 0)
		return FALSE;

	ACCEL* rgAccel = new ACCEL[nAccel];
	const int nCopied = CopyAcceleratorTable(hAccel, rgAccel, nAccel);
	BOOL bFound = FALSE;
	for (int i = 0; i < nCopied && !bFound; i++) {
		if ((rgAccel[i].fVirt & FVIRTKEY) && !(rgAccel[i].fVirt & (FSHIFT | FCONTROL | FALT)) &&
			rgAccel[i].key == uVirtualKey) {
			*pwCommand = rgAccel[i].cmd;
			bFound = TRUE;
		}
	}
	delete[] rgAccel;
	return bFound;
}

// Tell the user that the key also starts a menu command.
// The function returns TRUE if the user wants to use the key.
static BOOL ConfirmAccelerator(HWND hDlg, LPDIRECTINPUTDEVICE8 pdidDevice, DWORD dwType, LPCTSTR strAction)
{
	WORD wCommand;
	if (!FindAccelerator(dwType, &wCommand))
		return TRUE;

	DIDEVICEOBJECTINSTANCE didoi;
	ZeroMemory(&didoi, sizeof(didoi));
	didoi.dwSize = sizeof(didoi);
	if (FAILED(pdidDevice->GetObjectInfo(&didoi, dwType & CONTROL_ID_MASK, DIPH_BYID)))
		_sntprintf_s(didoi.tszName, MAX_PATH, _TRUNCATE, TEXT("This key"));

	// The menu text has "&" before the access key, and a tab before the shortcut key.
	// Remove them.
	TCHAR strMenu[MAX_PATH];
	TCHAR strCommand[MAX_PATH];
	DWORD dwLength = 0;
	HMENU hMenu = GetMenu(GetWindow(hDlg, GW_OWNER));
	if (hMenu && GetMenuString(hMenu, wCommand, strMenu, MAX_PATH, MF_BYCOMMAND) > 0) {
		for (const TCHAR* pch = strMenu; *pch && *pch != TEXT('\t') && dwLength < MAX_PATH - 1; pch++) {
			if (*pch != TEXT('&'))
				strCommand[dwLength++] = *pch;
		}
	}
	strCommand[dwLength] = 0;

	TCHAR strMessage[3 * MAX_PATH + 200];
	if (dwLength > 0)
		_sntprintf_s(strMessage, 3 * MAX_PATH + 200, _TRUNCATE,
			TEXT("%s is also the shortcut for \"%s\" in the menu, so pressing it will do both.\n\nUse it for \"%s\" anyway?"),
			didoi.tszName, strCommand, strAction);
	else
		_sntprintf_s(strMessage, 3 * MAX_PATH + 200, _TRUNCATE,
			TEXT("%s is also a menu shortcut, so pressing it will do both.\n\nUse it for \"%s\" anyway?"),
			didoi.tszName, strAction);
	return MessageBox(hDlg, strMessage, TEXT("Configure Input"), MB_YESNO | MB_ICONWARNING) == IDYES;
}

static BOOL CALLBACK EnumControlsCB(LPCDIDEVICEOBJECTINSTANCE pdidoi, LPVOID pvRef)
{
	EnumControlsState* pEnum = (EnumControlsState*)pvRef;
	if (!InputMap_ControlFitsAction(pEnum->dwSemantic, pdidoi->dwType))
		return DIENUM_CONTINUE;

	if (pEnum->dwCount < pEnum->dwMax)
		pEnum->rgdwType[pEnum->dwCount] = pdidoi->dwType;
	pEnum->dwCount++;
	return DIENUM_CONTINUE;
}

static void FreeCapture(CaptureState* pCapture)
{
	if (pCapture->pdidDevice) {
		pCapture->pdidDevice->Unacquire();
		pCapture->pdidDevice->Release();
		pCapture->pdidDevice = NULL;
	}
	delete[] pCapture->rgdwType;
	delete[] pCapture->rglRange;
	delete[] pCapture->rgdwData;
	delete[] pCapture->rgdwPrevious;
	delete[] pCapture->rglReference;
	pCapture->rgdwType = NULL;
	pCapture->rglRange = NULL;
	pCapture->rgdwData = NULL;
	pCapture->rgdwPrevious = NULL;
	pCapture->rglReference = NULL;
}

// Make an instance of the device that reads all the controls that fit the action.
// The function returns FALSE if the device has no control that fits the action.
static BOOL CreateCapture(InputDialogState* pState, const DIDEVICEINSTANCE* pdidi, DWORD dwSemantic, CaptureState* pCapture)
{
	ZeroMemory(pCapture, sizeof(*pCapture));
	pCapture->bKeyboard = GET_DIDEVICE_TYPE(pdidi->dwDevType) == DI8DEVTYPE_KEYBOARD;

	// The game reads the mouse axes as relative axes, so the capture also does.
	pCapture->bRelative = GET_DIDEVICE_TYPE(pdidi->dwDevType) == DI8DEVTYPE_MOUSE;

	LPDIRECTINPUT8 pDI = pState->pManager->GetDirectInput();
	if (!pDI || FAILED(pDI->CreateDevice(pdidi->guidInstance, &pCapture->pdidDevice, NULL))) {
		pCapture->pdidDevice = NULL;
		return FALSE;
	}

	// Count the controls first, then get them.
	EnumControlsState enumState;
	ZeroMemory(&enumState, sizeof(enumState));
	enumState.dwSemantic = dwSemantic;
	const DWORD dwFlags = DIDFT_AXIS | DIDFT_BUTTON | DIDFT_POV;
	pCapture->pdidDevice->EnumObjects(EnumControlsCB, &enumState, dwFlags);
	if (enumState.dwCount == 0) {
		FreeCapture(pCapture);
		return FALSE;
	}

	const DWORD dwNum = enumState.dwCount;
	pCapture->rgdwType = new DWORD[dwNum];
	enumState.dwCount = 0;
	enumState.dwMax = dwNum;
	enumState.rgdwType = pCapture->rgdwType;
	pCapture->pdidDevice->EnumObjects(EnumControlsCB, &enumState, dwFlags);
	pCapture->dwNumControls = enumState.dwCount < dwNum ? enumState.dwCount : dwNum;

	pCapture->rglRange = new LONG[dwNum];
	pCapture->rgdwData = new DWORD[dwNum];
	pCapture->rgdwPrevious = new DWORD[dwNum];
	pCapture->rglReference = new LONG[dwNum];

	DIOBJECTDATAFORMAT* rgodf = new DIOBJECTDATAFORMAT[dwNum];
	for (DWORD i = 0; i < pCapture->dwNumControls; i++) {
		rgodf[i].pguid = NULL;
		rgodf[i].dwOfs = i * sizeof(DWORD);
		rgodf[i].dwType = pCapture->rgdwType[i] & CONTROL_ID_MASK;
		rgodf[i].dwFlags = 0;
	}

	DIDATAFORMAT df;
	df.dwSize = sizeof(df);
	df.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
	df.dwFlags = pCapture->bRelative ? DIDF_RELAXIS : DIDF_ABSAXIS;
	df.dwDataSize = pCapture->dwNumControls * sizeof(DWORD);
	df.dwNumObjs = pCapture->dwNumControls;
	df.rgodf = rgodf;
	const HRESULT hr = pCapture->pdidDevice->SetDataFormat(&df);
	delete[] rgodf;
	if (FAILED(hr)) {
		FreeCapture(pCapture);
		return FALSE;
	}

	// Get the range of each absolute axis after SetDataFormat.
	for (DWORD i = 0; i < pCapture->dwNumControls; i++) {
		DIPROPRANGE dipr;
		dipr.diph.dwSize = sizeof(dipr);
		dipr.diph.dwHeaderSize = sizeof(dipr.diph);
		dipr.diph.dwObj = pCapture->rgdwType[i] & CONTROL_ID_MASK;
		dipr.diph.dwHow = DIPH_BYID;
		pCapture->rglRange[i] = 0xFFFF;
		if ((pCapture->rgdwType[i] & DIDFT_AXIS) && !pCapture->bRelative &&
			SUCCEEDED(pCapture->pdidDevice->GetProperty(DIPROP_RANGE, &dipr.diph)) && dipr.lMax > dipr.lMin)
			pCapture->rglRange[i] = dipr.lMax - dipr.lMin;
	}
	return TRUE;
}

// Read the device. Find the first control that the user operates.
// The function returns TRUE when the capture is complete.
static BOOL PollCapture(CaptureState* pCapture)
{
	LPDIRECTINPUTDEVICE8 pdid = pCapture->pdidDevice;
	pdid->Poll();
	HRESULT hr = pdid->GetDeviceState(pCapture->dwNumControls * sizeof(DWORD), pCapture->rgdwData);
	if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED) {
		pdid->Acquire();
		return FALSE;
	}
	if (FAILED(hr))
		return FALSE;

	// The first read gives the start values.
	// If the user holds a control at the start, the user must release it before the capture accepts it.
	if (!pCapture->bStarted) {
		for (DWORD i = 0; i < pCapture->dwNumControls; i++)
			pCapture->rglReference[i] = pCapture->bRelative ? 0 : (LONG)pCapture->rgdwData[i];
		CopyMemory(pCapture->rgdwPrevious, pCapture->rgdwData, pCapture->dwNumControls * sizeof(DWORD));
		pCapture->bStarted = TRUE;
		return FALSE;
	}

	// Keep the capture dialog open until the user releases the control.
	// If the dialog closes before this, the key goes to the main dialog.
	// For example, Enter closes the main dialog.
	if (pCapture->bCaptured) {
		for (DWORD i = 0; i < pCapture->dwNumControls; i++) {
			if (pCapture->rgdwType[i] != pCapture->dwCaptured)
				continue;
			if (pCapture->rgdwType[i] & DIDFT_BUTTON)
				return (pCapture->rgdwData[i] & 0x80) == 0;
			if (pCapture->rgdwType[i] & DIDFT_POV)
				return LOWORD(pCapture->rgdwData[i]) == 0xFFFF;
		}
		return TRUE;
	}

	for (DWORD i = 0; i < pCapture->dwNumControls && !pCapture->bCaptured; i++) {
		const DWORD dwType = pCapture->rgdwType[i];
		const DWORD dwData = pCapture->rgdwData[i];
		const DWORD dwPrevious = pCapture->rgdwPrevious[i];
		BOOL bOperated = FALSE;

		if (dwType & DIDFT_BUTTON) {
			// Esc cancels the capture, so it cannot be a control.
			if (pCapture->bKeyboard && DIDFT_GETINSTANCE(dwType) == DIK_ESCAPE)
				continue;
			bOperated = (dwData & 0x80) && !(dwPrevious & 0x80);
		}
		else if (dwType & DIDFT_POV)
			bOperated = LOWORD(dwData) != 0xFFFF && LOWORD(dwPrevious) == 0xFFFF;
		else if (dwType & DIDFT_AXIS) {
			if (pCapture->bRelative) {
				pCapture->rglReference[i] += (LONG)dwData;
				bOperated = labs(pCapture->rglReference[i]) >= CAPTURE_RELATIVE_DISTANCE;
			}
			else
				bOperated = labs((LONG)dwData - pCapture->rglReference[i]) > pCapture->rglRange[i] / CAPTURE_ABSOLUTE_DIVISOR;
		}

		if (bOperated) {
			pCapture->bCaptured = TRUE;
			pCapture->dwCaptured = dwType;
		}
	}
	CopyMemory(pCapture->rgdwPrevious, pCapture->rgdwData, pCapture->dwNumControls * sizeof(DWORD));

	// An axis has no release, so the capture is complete now.
	return pCapture->bCaptured && (pCapture->dwCaptured & DIDFT_AXIS);
}

static INT_PTR CALLBACK CaptureDialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	CaptureState* pCapture = (CaptureState*)GetWindowLongPtr(hDlg, DWLP_USER);

	switch (msg) {
	case WM_INITDIALOG:
		pCapture = (CaptureState*)lParam;
		SetWindowLongPtr(hDlg, DWLP_USER, (LONG_PTR)pCapture);
		SetDlgItemText(hDlg, IDC_INPUTCAPTURE_TEXT, pCapture->strPrompt);
		if (FAILED(pCapture->pdidDevice->SetCooperativeLevel(hDlg, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND))) {
			EndDialog(hDlg, IDCANCEL);
			return TRUE;
		}
		SetTimer(hDlg, CAPTURE_TIMER_ID, CAPTURE_INTERVAL, NULL);
		return TRUE;

	case WM_TIMER:
		if (wParam == CAPTURE_TIMER_ID && pCapture && PollCapture(pCapture)) {
			KillTimer(hDlg, CAPTURE_TIMER_ID);
			EndDialog(hDlg, IDOK);
		}
		return TRUE;

	case WM_COMMAND:
		// Enter also sends IDOK. The capture reads Enter as a control, so ignore IDOK here.
		if (LOWORD(wParam) == IDCANCEL) {
			KillTimer(hDlg, CAPTURE_TIMER_ID);
			EndDialog(hDlg, IDCANCEL);
		}
		return TRUE;
	}
	return FALSE;
}

// Get a control from the selected device for the selected action, then save it.
static void ChangeControl(HWND hDlg, InputDialogState* pState)
{
	DWORD dwIndex;
	LPDIRECTINPUTDEVICE8 pdidDevice;
	DIDEVICEINSTANCE didi;
	const int iAction = GetSelectedAction(hDlg);
	if (iAction < 0 || (DWORD)iAction >= pState->diaf.dwNumActions ||
		!GetSelectedDevice(hDlg, pState, &dwIndex, &pdidDevice, &didi))
		return;

	const DIACTION* pAction = &pState->rgAction[iAction];
	CaptureState capture;
	if (!CreateCapture(pState, &didi, pAction->dwSemantic, &capture)) {
		TCHAR strMessage[MAX_PATH + 160];
		_sntprintf_s(strMessage, MAX_PATH + 160, _TRUNCATE,
			TEXT("%s has no control that can do \"%s\"."), didi.tszInstanceName, pAction->lptszActionName);
		MessageBox(hDlg, strMessage, TEXT("Configure Input"), MB_OK | MB_ICONINFORMATION);
		return;
	}

	LPCTSTR strOperation = TEXT("Press a key or button");
	if (InputMap_ControlFitsAction(pAction->dwSemantic, DIDFT_AXIS))
		strOperation = TEXT("Move an axis");
	else if (InputMap_ControlFitsAction(pAction->dwSemantic, DIDFT_POV))
		strOperation = TEXT("Push the hat switch");
	_sntprintf_s(capture.strPrompt, MAX_PATH + 160, _TRUNCATE,
		TEXT("%s on %s for \"%s\".\n\nPress Esc to cancel."),
		strOperation, didi.tszInstanceName, pAction->lptszActionName);

	const INT_PTR result = DialogBoxParamW(GetModuleHandle(NULL), MAKEINTRESOURCEW(IDD_INPUTCAPTURE), hDlg,
		CaptureDialogProc, (LPARAM)&capture);
	const BOOL bCaptured = result == IDOK && capture.bCaptured;
	const BOOL bKeyboard = capture.bKeyboard;
	const DWORD dwType = capture.dwCaptured;
	FreeCapture(&capture);

	if (bCaptured && (!bKeyboard || ConfirmAccelerator(hDlg, pdidDevice, dwType, pAction->lptszActionName)))
		SaveMapping(hDlg, pState, (DWORD)iAction, &dwType);
}

// Remove the control from the selected action.
static void ClearControl(HWND hDlg, InputDialogState* pState)
{
	const int iAction = GetSelectedAction(hDlg);
	if (iAction >= 0)
		SaveMapping(hDlg, pState, (DWORD)iAction, NULL);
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

	ApplyMappings(hDlg, pState);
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

	case WM_NOTIFY:
	{
		const NMHDR* pnmh = (const NMHDR*)lParam;
		if (!pState || pnmh->idFrom != IDC_INPUTMAP_ACTIONS)
			break;
		if (pnmh->code == LVN_ITEMCHANGED)
			UpdateButtons(hDlg, pState);
		else if (pnmh->code == NM_DBLCLK && ((const NMITEMACTIVATE*)lParam)->iItem >= 0)
			ChangeControl(hDlg, pState);
		break;
	}

	case WM_COMMAND:
		switch (LOWORD(wParam)) {
		case IDC_INPUTMAP_DEVICE:
			if (HIWORD(wParam) == CBN_SELCHANGE && pState)
				FillActionList(hDlg, pState);
			return TRUE;

		case IDC_INPUTMAP_CHANGE:
			if (pState)
				ChangeControl(hDlg, pState);
			return TRUE;

		case IDC_INPUTMAP_CLEAR:
			if (pState)
				ClearControl(hDlg, pState);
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

	DialogBoxParamW(GetModuleHandle(NULL), MAKEINTRESOURCEW(IDD_INPUTMAP), hWndParent, InputDialogProc, (LPARAM)&state);

	delete[] state.rgAction;
}
