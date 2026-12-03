#include "HandsUpProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new hu::HandsUpProcessor();
}
