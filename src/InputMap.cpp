//-----------------------------------------------------------------------------
// File: InputMap.cpp
//
// Desc: Read the user input mappings from the settings file
//
// Each device has a section. Each key in the section is an action name.
// The value of each key is the object ID of the control (dwType), or "none".
//
//   [Input.Keyboard]
//   Button 0=0x00004804
//
// DirectInput cannot save the user mappings on Windows Vista and later versions.
// For this reason, the app keeps the user mappings in the settings file.
//-----------------------------------------------------------------------------
#define STRICT
#define DIRECTINPUT_VERSION 0x0800
#include <stdio.h>
#include <stdlib.h>
#include "InputMap.h"

// These constants are the semantic type bits of DIACTION.dwSemantic.
// The DX9 dinput.h does not define these bits.
#define SEMANTIC_TYPE_MASK   0x00000600
#define SEMANTIC_TYPE_AXIS   0x00000200
#define SEMANTIC_TYPE_BUTTON 0x00000400
#define SEMANTIC_TYPE_POV    0x00000600

BOOL InputMap_ControlFitsAction(DWORD dwSemantic, DWORD dwType)
{
	switch (dwSemantic & SEMANTIC_TYPE_MASK) {
	// SetActionMap refuses a relative axis, for example a mouse axis, for the axis actions of a genre.
	case SEMANTIC_TYPE_AXIS: return (dwType & DIDFT_ABSAXIS) != 0;
	case SEMANTIC_TYPE_BUTTON: return (dwType & DIDFT_BUTTON) != 0;
	case SEMANTIC_TYPE_POV: return (dwType & DIDFT_POV) != 0;
	default: return FALSE;
	}
}

static void UnmapAction(DIACTION* pAction)
{
	pAction->guidInstance = GUID_NULL;
	pAction->dwObjID = 0;
	pAction->dwHow = DIAH_UNMAPPED;
}

void InputMap_GetSection(const DIDEVICEINSTANCE* pdidi, DWORD dwOrdinal, TCHAR* strSection, DWORD cch)
{
	switch (GET_DIDEVICE_TYPE(pdidi->dwDevType)) {
	case DI8DEVTYPE_KEYBOARD:
		_sntprintf_s(strSection, cch, _TRUNCATE, TEXT("Input.Keyboard"));
		break;
	case DI8DEVTYPE_MOUSE:
		_sntprintf_s(strSection, cch, _TRUNCATE, TEXT("Input.Mouse"));
		break;
	default:
	{
		// The product GUID stays the same when the device moves to a different port.
		// If two devices have the same product, the ordinal identifies each device.
		const GUID& g = pdidi->guidProduct;
		_sntprintf_s(strSection, cch, _TRUNCATE,
			TEXT("Input.{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}.%lu"),
			g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
			g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7], dwOrdinal);
		break;
	}
	}
}

void CALLBACK InputMap_Apply(LPDIRECTINPUTDEVICE8 pdidDevice, DWORD dwOrdinal, DIACTIONFORMAT* pdiaf, LPVOID pParam)
{
	LPCTSTR strSettingsFile = (LPCTSTR)pParam;
	if (!strSettingsFile || !strSettingsFile[0])
		return;

	DIDEVICEINSTANCE didi;
	ZeroMemory(&didi, sizeof(didi));
	didi.dwSize = sizeof(didi);
	if (FAILED(pdidDevice->GetDeviceInfo(&didi)))
		return;

	TCHAR strSection[80];
	InputMap_GetSection(&didi, dwOrdinal, strSection, 80);

	for (DWORD i = 0; i < pdiaf->dwNumActions; i++) {
		DIACTION* pAction = &pdiaf->rgoAction[i];
		TCHAR strValue[32];
		GetPrivateProfileString(strSection, pAction->lptszActionName, TEXT(""), strValue, 32, strSettingsFile);
		if (!strValue[0])
			continue;

		if (lstrcmpi(strValue, TEXT("none")) == 0) {
			if (IsEqualGUID(pAction->guidInstance, didi.guidInstance))
				UnmapAction(pAction);
			continue;
		}

		TCHAR* end;
		DWORD dwObjID = _tcstoul(strValue, &end, 0);
		DIDEVICEOBJECTINSTANCE didoi;
		ZeroMemory(&didoi, sizeof(didoi));
		didoi.dwSize = sizeof(didoi);
		if (*end || FAILED(pdidDevice->GetObjectInfo(&didoi, dwObjID, DIPH_BYID)) ||
			!InputMap_ControlFitsAction(pAction->dwSemantic, didoi.dwType)) {
			TCHAR msg[256];
			_sntprintf_s(msg, 256, _TRUNCATE, TEXT("InputMap: [%s] %s=%s is not a correct control, the game ignores it\n"),
				strSection, pAction->lptszActionName, strValue);
			OutputDebugString(msg);
			continue;
		}

		// Give each control to one action only.
		// Remove this control from the other actions.
		for (DWORD j = 0; j < pdiaf->dwNumActions; j++) {
			DIACTION* pOther = &pdiaf->rgoAction[j];
			if (j != i && pOther->dwObjID == didoi.dwType &&
				IsEqualGUID(pOther->guidInstance, didi.guidInstance))
				UnmapAction(pOther);
		}

		pAction->guidInstance = didi.guidInstance;
		pAction->dwObjID = didoi.dwType;
		pAction->dwHow = DIAH_USERCONFIG;
	}
}
