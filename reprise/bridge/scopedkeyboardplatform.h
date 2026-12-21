// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <optional>

namespace reprise {
// Call only while dispatching an eligible synchronous scoped key event.
std::optional<bool> currentEventCapsLock();
// Fail closed when the platform cannot disambiguate AltGr from Ctrl+Alt.
bool currentEventLeftAltWithoutRightAlt();
// Some Windows Qt events do not include KeypadModifier for control chords.
std::optional<int> windowsKeypadDigit(unsigned int virtualKey);
// Numeric keypad divide remains distinct when Qt omits its modifier.
bool windowsKeypadDivide(unsigned int virtualKey);
// Numeric keypad add remains distinct from the main-row plus key.
bool windowsKeypadAdd(unsigned int virtualKey);
// The keypad decimal key can produce a period or comma, depending on locale.
bool windowsKeypadDecimal(unsigned int virtualKey);
// Return the row digit that types a symbol with Shift alone in the current layout.
std::optional<int> currentLayoutShiftedRowDigit(wchar_t symbol);
}
