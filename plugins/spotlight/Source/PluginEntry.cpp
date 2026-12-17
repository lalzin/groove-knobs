#include "SpotlightProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new sp::SpotlightProcessor();
}
