#pragma once

#include "JuceIncludes.h"

/**
    Réglages sauvegardés automatiquement dans %APPDATA%\VoixLab\VoixLab.settings
    (périphériques, curseurs de chaque effet, raccourcis, sons…).
*/
class Settings
{
public:
    Settings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "VoixLab";
        o.filenameSuffix      = ".settings";
        o.folderName          = "VoixLab";
        o.osxLibrarySubFolder = "Application Support";
        o.millisecondsBeforeSaving = 1500;
        props = std::make_unique<juce::PropertiesFile> (o);
    }

    ~Settings() { props->saveIfNeeded(); }

    juce::String getString (const juce::String& k, const juce::String& def = {}) const { return props->getValue (k, def); }
    float  getFloat (const juce::String& k, float def) const   { return props->containsKey (k) ? (float) props->getDoubleValue (k) : def; }
    int    getInt   (const juce::String& k, int def) const     { return props->getIntValue (k, def); }
    bool   getBool  (const juce::String& k, bool def) const    { return props->getBoolValue (k, def); }
    bool   has (const juce::String& k) const                   { return props->containsKey (k); }

    void set (const juce::String& k, const juce::var& v)       { props->setValue (k, v); }
    void remove (const juce::String& k)                        { props->removeValue (k); }

    juce::StringArray keysStartingWith (const juce::String& prefix) const
    {
        juce::StringArray out;
        for (auto& k : props->getAllProperties().getAllKeys())
            if (k.startsWith (prefix))
                out.add (k);
        return out;
    }

    void saveNow() { props->saveIfNeeded(); }

private:
    std::unique_ptr<juce::PropertiesFile> props;
};
