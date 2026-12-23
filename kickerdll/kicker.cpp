
#pragma warning(disable:4996)

#define DLLEXPORT __declspec(dllexport)
#include "KickerAPI.h"
#include "CursorRestore.h"

#include <stdio.h>
#include <windows.h>
#include <set>
#include "resource.h"
#include "common.h"

HINSTANCE _hInstance = 0;

#pragma data_seg("jp_soramimi_kicker_shared_data")

HWND s_transparent_hwnd = 0;
CursorRestore s_cursor = {};
int s_hidden_point_x = 0;
int s_hidden_point_y = 0;
bool s_capslock = false;
bool s_capture_scan_code = false;

#pragma data_seg()
static HHOOK s_hMyMouseHook = 0;
static HHOOK s_hMyKeyboardHookLL = 0;

// WH_KEYBOARD_LL runs on the installing thread. Keep its mappings local.
static KeyInput::State s_keys;

#include <sys/stat.h>

void debug_print(char const *ptr)
{
	HDC hdc = GetWindowDC(0);
	TextOutA(hdc, 0, 0, ptr, (int)strlen(ptr));
	ReleaseDC(0, hdc);
}

void debug_counter()
{
	static unsigned int _ = 0;
	char tmp[100];
	sprintf(tmp, "[%u] ", ++_);
	debug_print(tmp);
}

static void reportHookError(const char *operation)
{
	DWORD error = GetLastError();
	char message[128];
	snprintf(message, sizeof(message), "Kicker: %s failed (%lu)\n", operation, error);
	OutputDebugStringA(message);
}

void show_cursor()
{
	if (!s_cursor.restore(SetCursorPos)) {
		reportHookError("SetCursorPos(restore)");
	}
}

void hide_cursor()
{
	if (!s_cursor.pending && !GetCapture()) {
		SendMessage(s_transparent_hwnd, WM_KICKER_LAYOUT, 0, 0);

		POINT pt;
		if (!GetCursorPos(&pt)) return;
		s_cursor.x = pt.x;
		s_cursor.y = pt.y;

		RECT rc;
		if (!GetWindowRect(s_transparent_hwnd, &rc)) return;
		s_hidden_point_x = rc.left;
		s_hidden_point_y = rc.top;

		s_cursor.pending = SetCursorPos(s_hidden_point_x, s_hidden_point_y) != FALSE;
	}
}

static void InputVK(DWORD vk, bool press)
{
#if 1
	INPUT in[1];
	memset(&in, 0, sizeof(in));
	in[0].type = INPUT_KEYBOARD;
	in[0].ki.wVk = (WORD)vk;
	in[0].ki.wScan = 0;
	in[0].ki.dwFlags = 0;
	in[0].ki.time = 0;
	in[0].ki.dwExtraInfo = KICKER_INPUT_TAG;
	if (!press) {
		in[0].ki.dwFlags |= KEYEVENTF_KEYUP;
	}
	SendInput(1, in, sizeof(INPUT));
#else
	DWORD flags = 0;
	if (!press) flags |= KEYEVENTF_KEYUP;
	keybd_event((BYTE)vk, 0, flags, KICKER_INPUT_TAG);
#endif
}

static unsigned short GetTargetThreadLanguageId()
{
	DWORD tid = GetWindowThreadProcessId(GetForegroundWindow(), 0);
	HKL hkl = GetKeyboardLayout(tid);
	return LOWORD(reinterpret_cast<ULONG_PTR>(hkl));
}

static bool isJP()
{
	return PRIMARYLANGID(GetTargetThreadLanguageId()) == LANG_JAPANESE;
}

static bool isEN()
{
	return PRIMARYLANGID(GetTargetThreadLanguageId()) == LANG_ENGLISH;
}

static inline bool isPressed(int vk)
{
	return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool isCapsLock(int vk)
{
	return vk == 0xf0;
}

bool isVirtualF11(int vk)
{
	return vk == VK_OEM_MINUS;
}

bool isVirtualF12(int vk)
{
	if (vk == VK_OEM_7) {
		if (isJP()) return true;
	} else if (vk == VK_OEM_PLUS) {
		if (isEN()) return true;
	}
	return false;
}

bool isVirtualColon(int vk)
{
	if (vk == VK_OEM_PLUS) {
		if (isJP()) return true;
	} else if (vk == VK_OEM_1) {
		if (isEN()) return true;
	}
	return false;
}

HWND GetInputTargetWindow()
{
	DWORD ap = 0;
	DWORD at = GetWindowThreadProcessId(GetForegroundWindow(), &ap);
	if (AttachThreadInput(GetCurrentThreadId(), at, TRUE)) {
		HWND hw = GetFocus();
		AttachThreadInput(GetCurrentThreadId(), at, FALSE);
		return hw;
	} else {
		return 0;
	}
}

HCURSOR CreateTransparentCursor()
{
	// 1x1の透明なビットマップを作成
	HBITMAP hBitmap = CreateBitmap(1, 1, 1, 1, NULL);

	// ICONINFO構造体の準備
	ICONINFO iconInfo = {};
	iconInfo.fIcon = FALSE;  // カーソル用
	iconInfo.xHotspot = 0;
	iconInfo.yHotspot = 0;
	iconInfo.hbmMask = hBitmap;
	iconInfo.hbmColor = hBitmap;

	// HCURSORを作成
	HCURSOR hCursor = CreateIconIndirect(&iconInfo);

	// ビットマップのクリーンアップ
	DeleteObject(hBitmap);

	return hCursor;
}

bool isHideCursorEnabled()
{
	HWND hwnd = GetForegroundWindow();
	DWORD processID = 0;
	if (!hwnd || !GetWindowThreadProcessId(hwnd, &processID) || !processID) return false;

	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processID);
	if (!process) return false;

	wchar_t processName[MAX_PATH];
	DWORD length = MAX_PATH;
	BOOL ok = QueryFullProcessImageNameW(process, 0, processName, &length);
	CloseHandle(process);
	if (!ok || !length || length >= MAX_PATH || hwnd != GetForegroundWindow()) return false;

	return SendMessage(s_transparent_hwnd, WM_KICKER_HIDE_CURSOR_ENABLED, 0, (LPARAM)processName) != 0;
}

static KeyInput::Mapping conversionFor(DWORD vk)
{
	using KeyInput::Route;
	if (isVirtualColon(vk)) return {Route::Translate, VK_OEM_1};
	if ((vk >= 'A' && vk <= 'Z') || vk == VK_OEM_COMMA || vk == VK_OEM_PERIOD ||
		vk == VK_SPACE || vk == VK_RETURN || vk == VK_TAB || vk == VK_ESCAPE || vk == VK_BACK) {
		switch (vk) {
		case VK_RETURN: // execution dialog
		case 'F': // IME toggle
		case 'C': // IME non-convert
		case 'V': // IME convert
		case 'W': case 'O': case VK_SPACE: case VK_TAB: case VK_ESCAPE: case VK_BACK:
			return {Route::TranslateOnce, vk};
		default:
			return {Route::Translate, vk};
		}
	}
	if (vk >= '1' && vk <= '9') return {Route::Function, VK_F1 + vk - '1'};
	if (vk == '0') return {Route::Function, VK_F10};
	if (isVirtualF11(vk)) return {Route::Function, VK_F11};
	if (isVirtualF12(vk)) return {Route::Function, VK_F12};
	return {Route::Pass, 0};
}

static bool isModifier(DWORD vk)
{
	switch (vk) {
	case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
	case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
	case VK_MENU: case VK_LMENU: case VK_RMENU:
		return true;
	default:
		return false;
	}
}

LRESULT CALLBACK MyKeyboardHookLL(int code, WPARAM wParam, LPARAM lParam)
{
	if (s_transparent_hwnd && code == HC_ACTION && lParam) {
		const auto *data = reinterpret_cast<const KBDLLHOOKSTRUCT *>(lParam);
		const bool pressed = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
		const bool released = wParam == WM_KEYUP || wParam == WM_SYSKEYUP;
		const bool injected = (data->flags & LLKHF_INJECTED) != 0;
		if (!pressed && !released)
			return CallNextHookEx(s_hMyKeyboardHookLL, code, wParam, lParam);

		const DWORD vk = data->vkCode;
		const bool arrow = vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN;

		// WH_KEYBOARD_LL is called before the current event updates the
		// asynchronous key state. For non-modifier downs this gives the
		// Shift/Ctrl/Alt state at the source event, not at message dispatch.
		const bool shift_pressed = isPressed(VK_SHIFT);
		const bool ctrl_pressed = isPressed(VK_CONTROL);
		const bool alt_pressed = isPressed(VK_MENU);

		if (s_capture_scan_code) {
			SendMessage(s_transparent_hwnd, WM_KICKER_SCANCODE, pressed ? 1 : 0, data->scanCode);
		}

		if (injected && data->dwExtraInfo == KICKER_INPUT_TAG) {
			// Preserve cursor hiding for generated navigation keys, but
			// never feed our own virtual keys back into the mapper.
			if (arrow && isHideCursorEnabled()) hide_cursor();
			return CallNextHookEx(s_hMyKeyboardHookLL, code, wParam, lParam);
		}
		using KeyInput::Route;
		const auto conversion = conversionFor(vk);
		const bool shortcut = ctrl_pressed && alt_pressed;
		const KeyInput::Event event = {
			KeyInput::keyId(vk, data->scanCode, (data->flags & LLKHF_EXTENDED) != 0, injected),
			pressed, shift_pressed,
			isCapsLock(vk) && !shift_pressed && !ctrl_pressed && !alt_pressed,
			conversion.route == Route::Pass && !arrow && !isModifier(vk),
			shortcut, shortcut && vk == VK_OEM_2, conversion
		};
		const auto decision = s_keys.process(event, [vk]() {
			return SendMessage(s_transparent_hwnd, WM_KICKER_SHORTCUT, vk, 0) == SHORTCUT_HANDLED;
		});
		switch (decision.route) {
		case Route::Translate:
			PostMessage(s_transparent_hwnd, WM_KICKER_INPUTKEY, decision.vk, decision.flags);
			return 1;
		case Route::Function:
			InputVK(decision.vk, decision.down);
			return 1;
		case Route::Suppress:
			return 1;
		case Route::Pass:
			if (arrow && isHideCursorEnabled()) hide_cursor();
			break;
		default:
			break;
		}
	}
	return CallNextHookEx(s_hMyKeyboardHookLL, code, wParam, lParam);
}

LRESULT CALLBACK MyMouseHook(int code, WPARAM wParam, LPARAM lParam)
{
	MOUSEHOOKSTRUCT *m = (MOUSEHOOKSTRUCT *)lParam;
	if (code >= 0) {
		if (s_hidden_point_x != m->pt.x || s_hidden_point_y != m->pt.y) {
			show_cursor();
		}
	}

	return CallNextHookEx(s_hMyMouseHook, code, wParam, lParam);
}

void WINAPI kicker_setup(HWND hwnd)
{
	s_transparent_hwnd = hwnd;
}

static void removeHook(HHOOK &hook, const char *operation)
{
	if (!hook) return;
	if (UnhookWindowsHookEx(hook)) {
		hook = nullptr;
	} else {
		reportHookError(operation);
	}
}

static bool stopHooks()
{
	removeHook(s_hMyKeyboardHookLL, "UnhookWindowsHookEx(WH_KEYBOARD_LL)");
	removeHook(s_hMyMouseHook, "UnhookWindowsHookEx(WH_MOUSE)");
	// Retry a failed shutdown restore once, even if no further mouse events arrive.
	show_cursor();
	s_keys.reset([](unsigned vk) { InputVK(vk, false); });
	return !s_hMyMouseHook && !s_hMyKeyboardHookLL;
}

// Keep the original void callbacks for clients of GetKickerAPI1.
extern "C" DLLEXPORT bool WINAPI KickerSetHooks(bool enable)
{
	if (!enable) return stopHooks();
	if (!s_hMyMouseHook) {
		s_hMyMouseHook = SetWindowsHookEx(WH_MOUSE, MyMouseHook, _hInstance, 0);
		if (!s_hMyMouseHook) {
			reportHookError("SetWindowsHookEx(WH_MOUSE)");
			stopHooks();
			return false;
		}
	}
	if (!s_hMyKeyboardHookLL) {
		s_hMyKeyboardHookLL = SetWindowsHookEx(WH_KEYBOARD_LL, MyKeyboardHookLL, _hInstance, 0);
		if (!s_hMyKeyboardHookLL) {
			reportHookError("SetWindowsHookEx(WH_KEYBOARD_LL)");
			stopHooks();
			return false;
		}
	}
	return true;
}

void WINAPI kicker_enable()
{
	KickerSetHooks(true);
}

void WINAPI kicker_disable()
{
	KickerSetHooks(false);
}

void WINAPI kicker_show()
{
	show_cursor();
}

void WINAPI kicker_hide()
{
	hide_cursor();
}

void WINAPI kicker_enable_capture_scan_code(bool f)
{
	s_capture_scan_code = f;
}

extern "C" DLLEXPORT bool WINAPI GetKickerAPI1(KICKER_API_1 *api, int size)
{
	if (!api || size != sizeof(KICKER_API_1)) {
		return false;
	}
	api->setup = kicker_setup;
	api->enable = kicker_enable;
	api->disable = kicker_disable;
	api->show = kicker_show;
	api->hide = kicker_hide;
	api->enable_capture_scan_code = kicker_enable_capture_scan_code;
	return true;
}

BOOL APIENTRY DllMain(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
	_hInstance = (HINSTANCE)hModule;

	switch (ul_reason_for_call) {
	case DLL_PROCESS_ATTACH:
		break;
	case DLL_THREAD_ATTACH:
	case DLL_THREAD_DETACH:
	case DLL_PROCESS_DETACH:
		break;
	}
    return TRUE;
}

