#include "MoonTuneARA.h"
#include "AraLog.h"

#if JucePlugin_Enable_ARA
const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    moontune::AraLog::write (juce::String ("host asked for the ARA factory (MoonTune " MOONTUNE_VERSION_STRING ", ")
                             + juce::PluginHostType().getHostDescription() + juce::String (")"));
    return juce::ARADocumentControllerSpecialisation::createARAFactory<moontune::MoonTuneDocumentController>();
}
#endif
