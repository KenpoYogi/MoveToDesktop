/**
* MoveToDesktop
*
* Copyright (C) 2015-2016 by Tobias Salzmann
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 2 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include <objbase.h>
#include <ObjectArray.h>
#include <new>

// The virtual desktop interfaces below (except IVirtualDesktopManager) are undocumented.
// Microsoft changes their IIDs and method order between Windows releases, so the hook
// asks the shell for each known version at runtime instead of trusting the build number.

const CLSID CLSID_ImmersiveShell = {
	0xC2F03A33, 0x21F5, 0x47FA, 0xB4, 0xBB, 0x15, 0x63, 0x62, 0xA2, 0xF2, 0x39 };

// Service ID of the internal virtual desktop manager (CLSID_VirtualDesktopManagerInternal)
const CLSID CLSID_VirtualDesktopAPI_Unknown = {
	0xC5E0CDCA, 0x7B6E, 0x41B2, 0x9F, 0xC4, 0xD9, 0x39, 0x75, 0xCC, 0x46, 0x7B };

// IApplicationView from the Windows Runtime (only passed through, never called)
struct IApplicationView : public IUnknown
{
public:

};

// IVirtualDesktop
// IsViewVisible and GetID sit at the same vtable slots on Windows 10 and Windows 11;
// only the IID differs. Use the IID that InitCom() selects, not __uuidof.
const IID IID_IVirtualDesktop_Win10 = {
	0xFF72FFDD, 0xBE7E, 0x43FC, 0x9C, 0x03, 0xAD, 0x81, 0x68, 0x1E, 0x88, 0xE4 };
// Windows 11 23H2 and later (verified on 26300)
const IID IID_IVirtualDesktop_Win11 = {
	0x3F07F4BE, 0xB107, 0x441A, 0xAF, 0x0F, 0x39, 0xD8, 0x25, 0x29, 0x07, 0x2C };

class IVirtualDesktop : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE IsViewVisible(
		IApplicationView *pView,
		int *pfVisible) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetID(
		GUID *pGuid) = 0;
};

enum AdjacentDesktop
{
	// Desktop to the left of the reference desktop
	LeftDirection = 3,
	// Desktop to the right of the reference desktop
	RightDirection = 4
};

// IVirtualDesktopManagerInternal IIDs
const IID UUID_IVirtualDesktopManagerInternal_10130 {
	0xEF9F1A6C, 0xD3CC, 0x4358, 0xB7, 0x12, 0xF8, 0x4B, 0x63, 0x5B, 0xEB, 0xE7
};
const IID UUID_IVirtualDesktopManagerInternal_10240 {
	0xAF8DA486, 0x95BB, 0x4460, 0xB3, 0xB7, 0x6E, 0x7A, 0x6B, 0x29, 0x62, 0xB5
};
// Windows 10 1607 (14393) through 22H2
const IID UUID_IVirtualDesktopManagerInternal_14393 {
	0xf31574d6, 0xb682, 0x4cdc, 0xbd, 0x56, 0x18, 0x27, 0x86, 0x0a, 0xbe, 0xc6
};
// Windows 11 24H2 (26100) and later (verified on 26300)
const IID UUID_IVirtualDesktopManagerInternal_26100 {
	0x53F5CA0B, 0x158F, 0x4124, 0x90, 0x0C, 0x05, 0x71, 0x58, 0x06, 0x0B, 0x27
};

// Windows 10 layout (10130, 10240, 14393+)
class IVirtualDesktopManagerInternal : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE GetCount(
		UINT *pCount) = 0;

	virtual HRESULT STDMETHODCALLTYPE MoveViewToDesktop(
		IApplicationView *pView,
		IVirtualDesktop *pDesktop) = 0;

	// 10240
	virtual HRESULT STDMETHODCALLTYPE CanViewMoveDesktops(
		IApplicationView *pView,
		int *pfCanViewMoveDesktops) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetCurrentDesktop(
		IVirtualDesktop** desktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetDesktops(
		IObjectArray **ppDesktops) = 0;

	// Get the desktop next to the reference desktop in the given direction
	virtual HRESULT STDMETHODCALLTYPE GetAdjacentDesktop(
		IVirtualDesktop *pDesktopReference,
		AdjacentDesktop uDirection,
		IVirtualDesktop **ppAdjacentDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE SwitchDesktop(
		IVirtualDesktop *pDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE CreateDesktopW(
		IVirtualDesktop **ppNewDesktop) = 0;

	// pFallbackDesktop - desktop that receives the windows of the removed desktop
	virtual HRESULT STDMETHODCALLTYPE RemoveDesktop(
		IVirtualDesktop *pRemove,
		IVirtualDesktop *pFallbackDesktop) = 0;

	// 10240
	virtual HRESULT STDMETHODCALLTYPE FindDesktop(
		GUID *desktopId,
		IVirtualDesktop **ppDesktop) = 0;
};

// Windows 11 24H2 layout (26100+). Compared with Windows 10 it adds
// SwitchDesktopAndMoveForegroundView and MoveDesktop, which shifts CreateDesktop
// and RemoveDesktop. Methods after FindDesktop are not used and not declared.
class IVirtualDesktopManagerInternal24H2 : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE GetCount(
		UINT *pCount) = 0;

	virtual HRESULT STDMETHODCALLTYPE MoveViewToDesktop(
		IApplicationView *pView,
		IVirtualDesktop *pDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE CanViewMoveDesktops(
		IApplicationView *pView,
		int *pfCanViewMoveDesktops) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetCurrentDesktop(
		IVirtualDesktop** desktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetDesktops(
		IObjectArray **ppDesktops) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetAdjacentDesktop(
		IVirtualDesktop *pDesktopReference,
		AdjacentDesktop uDirection,
		IVirtualDesktop **ppAdjacentDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE SwitchDesktop(
		IVirtualDesktop *pDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE SwitchDesktopAndMoveForegroundView(
		IVirtualDesktop *pDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE CreateDesktopW(
		IVirtualDesktop **ppNewDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE MoveDesktop(
		IVirtualDesktop *pDesktop,
		int nIndex) = 0;

	virtual HRESULT STDMETHODCALLTYPE RemoveDesktop(
		IVirtualDesktop *pRemove,
		IVirtualDesktop *pFallbackDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE FindDesktop(
		GUID *desktopId,
		IVirtualDesktop **ppDesktop) = 0;
};

// Version-independent wrapper around the IVirtualDesktopManagerInternal variants,
// exposing only the methods the hook uses. Release() also frees the wrapper.
class VirtualDesktopManagerInternal
{
public:
	virtual HRESULT GetCurrentDesktop(IVirtualDesktop **ppDesktop) = 0;
	virtual HRESULT GetDesktops(IObjectArray **ppDesktops) = 0;
	virtual HRESULT SwitchDesktop(IVirtualDesktop *pDesktop) = 0;
	virtual HRESULT CreateDesktopW(IVirtualDesktop **ppNewDesktop) = 0;
	virtual HRESULT RemoveDesktop(IVirtualDesktop *pRemove, IVirtualDesktop *pFallbackDesktop) = 0;
	virtual void Release() = 0;

protected:
	virtual ~VirtualDesktopManagerInternal() {}
};

template <class T>
class VirtualDesktopManagerInternalImpl : public VirtualDesktopManagerInternal
{
public:
	explicit VirtualDesktopManagerInternalImpl(T *pInner) : m_pInner(pInner) {}

	HRESULT GetCurrentDesktop(IVirtualDesktop **ppDesktop) override { return m_pInner->GetCurrentDesktop(ppDesktop); }
	HRESULT GetDesktops(IObjectArray **ppDesktops) override { return m_pInner->GetDesktops(ppDesktops); }
	HRESULT SwitchDesktop(IVirtualDesktop *pDesktop) override { return m_pInner->SwitchDesktop(pDesktop); }
	HRESULT CreateDesktopW(IVirtualDesktop **ppNewDesktop) override { return m_pInner->CreateDesktopW(ppNewDesktop); }
	HRESULT RemoveDesktop(IVirtualDesktop *pRemove, IVirtualDesktop *pFallbackDesktop) override { return m_pInner->RemoveDesktop(pRemove, pFallbackDesktop); }
	void Release() override { m_pInner->Release(); delete this; }

private:
	T *m_pInner;
};

// Asks the shell for each known IVirtualDesktopManagerInternal version, newest first.
// On success returns the wrapper and sets iidVirtualDesktop to the matching IVirtualDesktop IID.
inline VirtualDesktopManagerInternal* QueryVirtualDesktopManagerInternal(IServiceProvider *pServiceProvider, IID *iidVirtualDesktop)
{
	IVirtualDesktopManagerInternal24H2 *p24H2 = nullptr;
	if (SUCCEEDED(pServiceProvider->QueryService(CLSID_VirtualDesktopAPI_Unknown, UUID_IVirtualDesktopManagerInternal_26100, (void**)&p24H2)))
	{
		VirtualDesktopManagerInternal *pWrapper = new (std::nothrow) VirtualDesktopManagerInternalImpl<IVirtualDesktopManagerInternal24H2>(p24H2);
		if (pWrapper == nullptr)
		{
			p24H2->Release();
			return nullptr;
		}
		*iidVirtualDesktop = IID_IVirtualDesktop_Win11;
		return pWrapper;
	}

	const IID *win10Versions[] = {
		&UUID_IVirtualDesktopManagerInternal_14393,
		&UUID_IVirtualDesktopManagerInternal_10240,
		&UUID_IVirtualDesktopManagerInternal_10130,
	};
	for (size_t i = 0; i < _countof(win10Versions); i++)
	{
		IVirtualDesktopManagerInternal *pWin10 = nullptr;
		if (SUCCEEDED(pServiceProvider->QueryService(CLSID_VirtualDesktopAPI_Unknown, *win10Versions[i], (void**)&pWin10)))
		{
			VirtualDesktopManagerInternal *pWrapper = new (std::nothrow) VirtualDesktopManagerInternalImpl<IVirtualDesktopManagerInternal>(pWin10);
			if (pWrapper == nullptr)
			{
				pWin10->Release();
				return nullptr;
			}
			*iidVirtualDesktop = IID_IVirtualDesktop_Win10;
			return pWrapper;
		}
	}

	return nullptr;
}

EXTERN_C const IID IID_IVirtualDesktopManager;

MIDL_INTERFACE("a5cd92ff-29be-454c-8d04-d82879fb3f1b")
IVirtualDesktopManager : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE IsWindowOnCurrentVirtualDesktop(
		/* [in] */ __RPC__in HWND topLevelWindow,
		/* [out] */ __RPC__out BOOL *onCurrentDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetWindowDesktopId(
		/* [in] */ __RPC__in HWND topLevelWindow,
		/* [out] */ __RPC__out GUID *desktopId) = 0;

	virtual HRESULT STDMETHODCALLTYPE MoveWindowToDesktop(
		/* [in] */ __RPC__in HWND topLevelWindow,
		/* [in] */ __RPC__in REFGUID desktopId) = 0;
};

EXTERN_C const IID IID_IVirtualDesktopNotification;

MIDL_INTERFACE("C179334C-4295-40D3-BEA1-C654D965605A")
IVirtualDesktopNotification : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE VirtualDesktopCreated(
		IVirtualDesktop *pDesktop) = 0;

	virtual HRESULT STDMETHODCALLTYPE VirtualDesktopDestroyBegin(
		IVirtualDesktop *pDesktopDestroyed,
		IVirtualDesktop *pDesktopFallback) = 0;

	virtual HRESULT STDMETHODCALLTYPE VirtualDesktopDestroyFailed(
		IVirtualDesktop *pDesktopDestroyed,
		IVirtualDesktop *pDesktopFallback) = 0;

	virtual HRESULT STDMETHODCALLTYPE VirtualDesktopDestroyed(
		IVirtualDesktop *pDesktopDestroyed,
		IVirtualDesktop *pDesktopFallback) = 0;

	virtual HRESULT STDMETHODCALLTYPE ViewVirtualDesktopChanged(
		IApplicationView *pView) = 0;

	virtual HRESULT STDMETHODCALLTYPE CurrentVirtualDesktopChanged(
		IVirtualDesktop *pDesktopOld,
		IVirtualDesktop *pDesktopNew) = 0;

};

EXTERN_C const IID IID_IVirtualDesktopNotificationService;

MIDL_INTERFACE("0CD45E71-D927-4F15-8B0A-8FEF525337BF")
IVirtualDesktopNotificationService : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE Register(
		IVirtualDesktopNotification *pNotification,
		DWORD *pdwCookie) = 0;

	virtual HRESULT STDMETHODCALLTYPE Unregister(
		DWORD dwCookie) = 0;
};
