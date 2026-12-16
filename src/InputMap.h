//-----------------------------------------------------------------------------
// File: InputMap.h
//
// Desc: Read the user input mappings from the settings file
//-----------------------------------------------------------------------------
#ifndef INPUTMAP_H
#define INPUTMAP_H
#include <windows.h>
#include <tchar.h>
#include <dinput.h>

// Return TRUE if a control can give the input for an action.
// dwSemantic is the semantic of the action. dwType is the type of the control.
BOOL InputMap_ControlFitsAction(DWORD dwSemantic, DWORD dwType);

// Get the settings file section for a device.
// dwOrdinal is the number of the device among the devices of the same product.
// The first device is number 1.
void InputMap_GetSection(const DIDEVICEINSTANCE* pdidi, DWORD dwOrdinal, TCHAR* strSection, DWORD cch);

// Copy the user mappings for one device from the settings file into the action map.
// pParam is the path of the settings file.
void CALLBACK InputMap_Apply(LPDIRECTINPUTDEVICE8 pdidDevice, DWORD dwOrdinal, DIACTIONFORMAT* pdiaf, LPVOID pParam);

#endif
