// SPDX-License-Identifier: GPL-3.0-only
import Muse.UiComponents as MuseControls

// The caller commits the new state. In particular, never replace a binding to
// persisted preferences with a local assignment before compareAndSet succeeds.
MuseControls.CheckBox {}
