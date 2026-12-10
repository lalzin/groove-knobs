#pragma once

#include <juce_core/juce_core.h>

namespace gkc::demo
{
/** A fake catalog for the demo mode and the screenshot (no network). */
juce::String catalogJson (bool french);
/** The suite's plug-ins without versions: the list shown offline when no
    catalog was ever downloaded. */
juce::String builtinCatalogJson();
} // namespace gkc::demo
