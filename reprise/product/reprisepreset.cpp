// SPDX-License-Identifier: GPL-3.0-only

#include "reprisepreset.h"

#include <algorithm>
#include <array>
#include <string_view>

#include "log.h"
#include "notation/inotationconfiguration.h"
#include "notationscene/notationcommands.h"
#include "shortcuts_v2/icommandshortcutsregister.h"
#include "ui/iuiconfiguration.h"

namespace reprise {
namespace {
using namespace muse::shortcuts;

int scoreScopePriority(std::string_view scope)
{
    if (scope == "NOTATION_PAGE") {
        return 3;
    }
    if (scope == "NOTATION") {
        return 4;
    }
    if (scope == "NOTATION_TAB") {
        return 5;
    }
    if (scope == "NOTATION_SELECTION") {
        return 6;
    }
    if (scope == "NOTATION_SINGLE_SELECTION" || scope == "NOTATION_RANGE_SELECTION") {
        return 7;
    }
    return scope == "NOTATION_NOTE_INPUT" ? 8 : 0;
}

bool applyShortcutPreset(ICommandShortcutsRegister& registry)
{
    using namespace mu::notation;
    struct Binding {
        const muse::rcommand::Command& command;
        const muse::rcommand::Command& previousCommand;
        const char* sequence;
    };
    const muse::rcommand::Command longa("command://notation/set-duration/longa");
    const std::array<Binding, 2> bindings {{
        { ADD_TRIPLET_COMMAND, longa, "Num+9" },
        { TOGGLE_TIE_COMMAND, ADD_ACCIACCATURA_COMMAND, "Num+/" },
    }};
    ShortcutList desired = registry.shortcuts();
    for (const Binding& binding : bindings) {
        const auto target = std::find_if(desired.begin(), desired.end(), [&binding](const Shortcut& entry) {
            return entry.command == binding.command;
        });
        if (target == desired.end()) {
            LOGE() << "Missing Reprise shortcut target: " << binding.command;
            return false;
        }
        for (Shortcut& entry : desired) {
            const bool conflicts = entry.command == binding.previousCommand
                                   || scoreScopePriority(entry.scope) >= scoreScopePriority(target->scope);
            if (entry.command != binding.command && conflicts) {
                if (std::erase(entry.sequences, binding.sequence)) {
                    LOGI() << "Reprise preset reassigns " << binding.sequence << " from " << entry.command << " to " << binding.command;
                }
            }
        }
        if (std::find(target->sequences.begin(), target->sequences.end(), binding.sequence) == target->sequences.end()) {
            target->sequences.emplace_back(binding.sequence);
        }
    }

    ShortcutList changes;
    ShortcutList previous;
    const ShortcutList& current = registry.shortcuts();
    for (size_t index = 0; index < desired.size(); ++index) {
        if (desired[index] != current[index]) {
            changes.push_back(desired[index]);
            previous.push_back(current[index]);
        }
    }

    if (changes.empty() || registry.updateShortcuts(changes)) {
        return true;
    }

    // The native registry mutates the in-memory list before writing it.
    registry.updateShortcuts(previous);
    return false;
}
}

bool applyPreset()
{
    constexpr auto module = "reprise_product";
    auto shortcuts = muse::modularity::globalIoc()->resolve<muse::shortcuts::ICommandShortcutsRegister>(module);
    auto ui = muse::modularity::globalIoc()->resolve<muse::ui::IUiConfiguration>(module);
    auto notation = muse::modularity::globalIoc()->resolve<mu::notation::INotationConfiguration>(module);
    if (!shortcuts || !ui || !notation || !applyShortcutPreset(*shortcuts)) {
        return false;
    }

    ui->setFollowSystemTheme(false);
    ui->setCurrentTheme(muse::ui::DARK_THEME_CODE);
    ui->setCurrentThemeStyleValue(muse::ui::ThemeStyleKey::ACCENT_COLOR, muse::Val("#CA6100"));
    notation->setAddAccidentalDotsArticulationsToNextNoteEntered(false);
    return true;
}
}
