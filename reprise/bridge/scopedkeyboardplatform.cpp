// SPDX-License-Identifier: GPL-3.0-only
#include "scopedkeyboardplatform.h"
#ifdef _WIN32
#include <qt_windows.h>
#endif

std::optional<bool> reprise::currentEventCapsLock()
{
#ifdef _WIN32
    return (GetKeyState(VK_CAPITAL) & 1) != 0;
#else
    return {};
#endif
}


std::optional<int> reprise::windowsKeypadDigit(unsigned int virtualKey)
{
#ifdef _WIN32
    if (virtualKey >= VK_NUMPAD0 && virtualKey <= VK_NUMPAD9) {
        return int(virtualKey - VK_NUMPAD0) + '0';
    }
#else
    (void)virtualKey;
#endif
    return {};
}

bool reprise::windowsKeypadDivide(unsigned int virtualKey)
{
#ifdef _WIN32
    return virtualKey == VK_DIVIDE;
#else
    (void)virtualKey;
    return false;
#endif
}

bool reprise::windowsKeypadAdd(unsigned int virtualKey)
{
#ifdef _WIN32
    return virtualKey == VK_ADD;
#else
    (void)virtualKey;
    return false;
#endif
}

bool reprise::windowsKeypadDecimal(unsigned int virtualKey)
{
#ifdef _WIN32
    return virtualKey == VK_DECIMAL;
#else
    (void)virtualKey;
    return false;
#endif
}

std::optional<int> reprise::currentLayoutShiftedRowDigit(wchar_t symbol)
{
#ifdef _WIN32
    const SHORT key = VkKeyScanExW(symbol, GetKeyboardLayout(0));
    const int digit = LOBYTE(key);
    if (key != -1 && HIBYTE(key) == 1 && digit >= '0' && digit <= '9') return digit;
#else
    (void)symbol;
#endif
    return {};
}

bool reprise::currentEventLeftAltWithoutRightAlt()
{
#ifdef _WIN32
    return (GetKeyState(VK_LMENU) & 0x8000) != 0 && (GetKeyState(VK_RMENU) & 0x8000) == 0;
#else
    return false;
#endif
}
