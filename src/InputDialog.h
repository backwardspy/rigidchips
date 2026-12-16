//-----------------------------------------------------------------------------
// File: InputDialog.h
//
// Desc: The dialog that changes the input mappings
//-----------------------------------------------------------------------------
#ifndef INPUTDIALOG_H
#define INPUTDIALOG_H
#include <windows.h>

class CInputDeviceManager;

// Show the input mapping dialog. The function returns when the user closes the dialog.
// strSettingsFile is the path of the settings file that keeps the user mappings.
void InputDialog_Show(HWND hWndParent, CInputDeviceManager* pManager, LPCTSTR strSettingsFile);

#endif
