//-----------------------------------------------------------------------------
// File: DIUtil.h
//
// Desc: DirectInput support using action mapping
//-----------------------------------------------------------------------------
#ifndef DIUTIL_H
#define DIUTIL_H
#include <dinput.h>




//-----------------------------------------------------------------------------
// Name: class CInputDeviceManager
// Desc: Input device manager using DX8 action mapping
//-----------------------------------------------------------------------------
class CInputDeviceManager
{
public:
	struct DeviceInfo
	{
		LPDIRECTINPUTDEVICE8 pdidDevice;
		LPVOID               pParam;
	};

	typedef HRESULT(CALLBACK *LPDIMANAGERCALLBACK)(CInputDeviceManager::DeviceInfo* pDeviceInfo, const DIDEVICEINSTANCE* pdidi, LPVOID);
	typedef void(CALLBACK *LPDIMAPCALLBACK)(LPDIRECTINPUTDEVICE8 pdidDevice, DWORD dwOrdinal, DIACTIONFORMAT* pdiaf, LPVOID);

private:
	BOOL                    m_bCleanupCOM;
	HWND                    m_hWnd;
	TCHAR*                  m_strUserName;

	LPDIRECTINPUT8          m_pDI;
	DeviceInfo*             m_pDevices;
	DWORD                   m_dwMaxDevices;
	DWORD                   m_dwNumDevices;
	DIACTIONFORMAT          m_diaf;

	LPDIMANAGERCALLBACK  m_AddDeviceCallback;
	LPVOID               m_AddDeviceCallbackParam;
	LPDIMAPCALLBACK      m_MapCallback;
	LPVOID               m_MapCallbackParam;

	HRESULT BuildAndSetActionMap(DWORD dwIndex);

public:
	// Device control
	HRESULT AddDevice(const DIDEVICEINSTANCE* pdidi, LPDIRECTINPUTDEVICE8 pdidDevice);
	HRESULT GetDevices(DeviceInfo** ppDeviceInfo, DWORD* pdwNumDevices);
	const DIACTIONFORMAT& GetActionFormat() const { return m_diaf; }
	LPDIRECTINPUT8 GetDirectInput() const { return m_pDI; }
	HRESULT BuildActionMap(DWORD dwIndex, DIACTIONFORMAT* pdiaf);
	DWORD GetProductOrdinal(DWORD dwIndex);
	HRESULT ConfigureDevices(HWND hWnd, IUnknown* pSurface, VOID* pCallback, DWORD dwFlags, LPVOID pvCBParam);
	VOID UnacquireDevices();
	VOID SetFocus(HWND hWnd);

	// Construction
	HRESULT SetActionFormat(const DIACTIONFORMAT& diaf, BOOL bReenumerate);
	HRESULT Create(HWND hWnd, TCHAR* strUserName, DIACTIONFORMAT& diaf, LPDIMANAGERCALLBACK AddDeviceCallback, LPVOID pCallbackParam,
		LPDIMAPCALLBACK MapCallback = NULL, LPVOID pMapCallbackParam = NULL);

	CInputDeviceManager();
	~CInputDeviceManager();
};

#endif


